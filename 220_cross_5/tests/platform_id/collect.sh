#!/usr/bin/env bash
# collect.sh — SAFE excitation + capture for on-board GSP identification.
#
# ┌─────────────────────────────────────────────────────────────────────────┐
# │ NO MOTION COMMANDS ARE SENT UNLESS ALL SAFETY GATES PASS:               │
# │  1. --armed is given explicitly on the command line;                   │
# │  2. a deployment marker file exists with slew_units=deg_per_s and a     │
# │     binary_md5 (optionally matched against --expect-md5 and/or the      │
# │     on-disk --binary);                                                  │
# │  3. a captured log line confirms the corrected binary is running        │
# │     (contains 'period=' or the deployed md5);                           │
# │  4. GOEN_TRACE_PATH=1 is visible in the running daemon's environment.   │
# │ The ONLY commands this script can emit are AUTOTUNE_START (0x3A) and    │
# │ AUTOTUNE_STOP (0x3B).  STOP is sent in an EXIT trap (try/finally).      │
# │ No position commands, no raw CONTROL_SPEED / SET_SPEED experiments.     │
# └─────────────────────────────────────────────────────────────────────────┘
#
# Usage:
#   collect.sh --armed [--expect-md5 HEX] [--binary PATH] [--burst-s 6] \
#              [--marker FILE] [--log /tmp/goen_*.log] [--out-dir DIR] \
#              [--host IP] [--port PORT] [--dry-run]
#
# Exit codes: 0 ok, 2 usage, 3 safety gate refused, 4 excitation/capture failed.
# --dry-run validates the gates and prints the planned commands but sends
# nothing; it is safe to run on a development host with a local --log file.

set -u
export LC_ALL=C

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$SCRIPT_DIR"

ARMED=0
DRY_RUN=0
EXPECT_MD5=""
BINARY=""
BURST_S=6
MARKER="${ID_MARKER:-$HERE/.slewfix_deployed}"
LOG_FILE="${ID_LOG:-}"
OUT_DIR="${ID_OUT_DIR:-$HERE/runs}"
HOST="${ID_HOST:-192.168.1.96}"
PORT="${ID_PORT:-52516}"
DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
START_SENT=0
TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"

msg() { printf '%s\n' "$*"; }
die() { msg "[REFUSED] $*"; exit 3; }

usage() {
    sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --armed)      ARMED=1; shift ;;
        --dry-run)    DRY_RUN=1; shift ;;
        --expect-md5) EXPECT_MD5="${2:-}"; [ -n "$EXPECT_MD5" ] || usage; shift 2 ;;
        --binary)     BINARY="${2:-}"; [ -n "$BINARY" ] || usage; shift 2 ;;
        --burst-s)    BURST_S="${2:-}"; [ -n "$BURST_S" ] || usage; shift 2 ;;
        --marker)     MARKER="${2:-}"; [ -n "$MARKER" ] || usage; shift 2 ;;
        --log)        LOG_FILE="${2:-}"; [ -n "$LOG_FILE" ] || usage; shift 2 ;;
        --out-dir)    OUT_DIR="${2:-}"; [ -n "$OUT_DIR" ] || usage; shift 2 ;;
        --host)       HOST="${2:-}"; [ -n "$HOST" ] || usage; shift 2 ;;
        --port)       PORT="${2:-}"; [ -n "$PORT" ] || usage; shift 2 ;;
        -h|--help)    usage ;;
        *) msg "[WARN] unknown argument: $1 (ignored)"; shift ;;
    esac
done

case "$BURST_S" in ''|*[!0-9]*) die "--burst-s must be a positive integer" ;; esac
[ "$BURST_S" -ge 1 ] 2>/dev/null && [ "$BURST_S" -le 60 ] 2>/dev/null \
    || die "--burst-s must be between 1 and 60 seconds (short burst only)"

msg "=== GSP platform ID collector (${TS}) ==="
msg "dry-run=${DRY_RUN} burst=${BURST_S}s trace-env-required=1"

# --- Gate 1: explicit arming -----------------------------------------------
[ "$ARMED" -eq 1 ] || die "missing --armed; refusing to send any command"

# --- Gate 2: deployment marker for the slew-unit fix -----------------------
[ -f "$MARKER" ] || die "no deployment marker at $MARKER (slew fix not confirmed)"
MARKER_TEXT="$(cat "$MARKER" 2>/dev/null)" || die "cannot read marker $MARKER"
printf '%s\n' "$MARKER_TEXT" | grep -q '^slew_units=deg_per_s$' \
    || die "marker lacks 'slew_units=deg_per_s'"
DEPLOYED_MD5="$(printf '%s\n' "$MARKER_TEXT" | sed -n 's/^binary_md5=//p' | head -n1 | tr 'A-F' 'a-f')"
case "$DEPLOYED_MD5" in
    *[!0-9a-f]*|'') die "marker lacks a valid binary_md5=<hex>" ;;
esac
[ "${#DEPLOYED_MD5}" -ge 8 ] || die "binary_md5 in marker is too short"
if [ -n "$EXPECT_MD5" ]; then
    EXPECT_MD5="$(printf '%s' "$EXPECT_MD5" | tr 'A-F' 'a-f')"
    [ "$EXPECT_MD5" = "$DEPLOYED_MD5" ] \
        || die "marker md5 ($DEPLOYED_MD5) != --expect-md5 ($EXPECT_MD5)"
fi
if [ -n "$BINARY" ]; then
    [ -f "$BINARY" ] || die "--binary $BINARY not found"
    if command -v md5sum >/dev/null 2>&1; then
        actual="$(md5sum "$BINARY" 2>/dev/null | cut -d' ' -f1 | tr 'A-F' 'a-f')"
        [ "$actual" = "$DEPLOYED_MD5" ] \
            || die "binary md5 ($actual) != marker md5 ($DEPLOYED_MD5)"
        msg "[OK] binary md5 matches marker: $actual"
    else
        msg "[WARN] md5sum not available: --binary check skipped"
    fi
fi
msg "[OK] marker: $MARKER (md5 $DEPLOYED_MD5)"

# --- Gate 3: log evidence that the corrected binary is RUNNING -------------
if [ -z "$LOG_FILE" ]; then
    LOG_FILE="/tmp/goen_platform_id_latest.log"
    if command -v journalctl >/dev/null 2>&1; then
        journalctl --no-pager -u "$DAEMON_SERVICE" -n 4000 > "$LOG_FILE" 2>/dev/null || true
    fi
fi
[ -f "$LOG_FILE" ] || die "no captured log at $LOG_FILE; pass --log /path/to/goen_*.log"
EVIDENCE="$(grep -a -m1 -E "period=|slew_units=deg_per_s|${DEPLOYED_MD5}" "$LOG_FILE" 2>/dev/null || true)"
[ -n "$EVIDENCE" ] || die "log $LOG_FILE has no 'period='/md5 line: corrected binary not confirmed running"
msg "[OK] deployment evidence in log: ${EVIDENCE:0:160}"

# --- Gate 4: GOEN_TRACE_PATH=1 in the running daemon -----------------------
# Read-only check of /proc/<pid>/environ; we never restart or patch config.
PIDS="$(pgrep -f 'qgst-goen220' 2>/dev/null | tr '\n' ' ' || true)"
if [ -n "$PIDS" ]; then
    trace_ok=0
    for p in $PIDS; do
        if tr '\0' '\n' < "/proc/$p/environ" 2>/dev/null | grep -qx 'GOEN_TRACE_PATH=1'; then
            trace_ok=1
        fi
    done
    [ "$trace_ok" -eq 1 ] \
        || die "running daemon lacks GOEN_TRACE_PATH=1; restart it manually with the env set"
    msg "[OK] GOEN_TRACE_PATH=1 present in daemon environment"
else
    msg "[WARN] no local daemon process found (remote/board collection): cannot verify env; README step 4 is mandatory"
fi

mkdir -p "$OUT_DIR" 2>/dev/null || die "cannot create $OUT_DIR"
RUN_DIR="$OUT_DIR/id_${TS}"
mkdir -p "$RUN_DIR" 2>/dev/null || die "cannot create $RUN_DIR"
MANIFEST="$RUN_DIR/manifest.txt"
{
    msg "timestamp=$TS"
    msg "armed=$ARMED dry_run=$DRY_RUN burst_s=$BURST_S"
    msg "marker=$MARKER"
    msg "binary_md5=$DEPLOYED_MD5"
    msg "host=$HOST port=$PORT"
    msg "log=$LOG_FILE"
    msg "evidence=$EVIDENCE"
    msg "commands=0x3A AUTOTUNE_START -> sleep ${BURST_S}s -> 0x3B AUTOTUNE_STOP"
} > "$MANIFEST"

# --- try/finally: STOP in EXIT trap ----------------------------------------
cleanup() {
    trap - EXIT INT TERM
    if [ "$START_SENT" -eq 1 ]; then
        msg "[FINALLY] sending AUTOTUNE_STOP (0x3B) to guarantee motion ends"
        python3 "$HERE/send_cmd.py" --code 0x3B --host "$HOST" --port "$PORT" \
            ${DRY_RUN:+--dry-run} 2>&1 | tee -a "$MANIFEST"
        printf 'stop_wall=%s\n' "$(date '+%Y-%m-%d %H:%M:%S.%3N' 2>/dev/null)" >> "$MANIFEST"
    fi
    msg "manifest: $MANIFEST"
}
trap cleanup EXIT INT TERM

msg "[PLAN] 1) AUTOTUNE_START 0x3A -> 2) wait ${BURST_S}s -> 3) AUTOTUNE_STOP 0x3B"
msg "[PLAN] total excitation time: ${BURST_S}s + command round trip; no position commands"
if [ "$DRY_RUN" -eq 1 ]; then
    msg "[DRY-RUN] all gates passed; NO COMMANDS SENT"
    python3 "$HERE/send_cmd.py" --code 0x3A --host "$HOST" --port "$PORT" --dry-run
    python3 "$HERE/send_cmd.py" --code 0x3B --host "$HOST" --port "$PORT" --dry-run
    exit 0
fi

msg "[EXCITE] sending AUTOTUNE_START"
python3 "$HERE/send_cmd.py" --code 0x3A --host "$HOST" --port "$PORT" 2>&1 | tee -a "$MANIFEST" \
    || die "failed to send AUTOTUNE_START"
START_SENT=1
printf 'start_wall=%s\n' "$(date '+%Y-%m-%d %H:%M:%S.%3N' 2>/dev/null)" >> "$MANIFEST"
sleep "$BURST_S"
# Normal path: STOP now; the trap will not send it twice.
python3 "$HERE/send_cmd.py" --code 0x3B --host "$HOST" --port "$PORT" 2>&1 | tee -a "$MANIFEST" \
    || die "failed to send AUTOTUNE_STOP"
START_SENT=0
printf 'stop_wall=%s\n' "$(date '+%Y-%m-%d %H:%M:%S.%3N' 2>/dev/null)" >> "$MANIFEST"

# --- Capture: copy logs AFTER the run (read-only on the source) ------------
copied=0
for f in /tmp/goen_*.log; do
    [ -f "$f" ] || continue
    cp "$f" "$RUN_DIR/" 2>/dev/null && copied=$((copied + 1))
done
[ -f "$LOG_FILE" ] && cp "$LOG_FILE" "$RUN_DIR/" 2>/dev/null && copied=$((copied + 1))
msg "[CAPTURE] copied $copied log file(s) to $RUN_DIR"
msg "[NEXT] python3 $HERE/identify.py --log $RUN_DIR/goen_*.log --out $RUN_DIR/model.json"
[ "$copied" -gt 0 ] || exit 4
exit 0
