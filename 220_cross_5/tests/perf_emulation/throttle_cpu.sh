#!/usr/bin/env bash
# Run an arbitrary (e.g. qemu-user ARM64) command at one of two explicit
# performance modes. NO root privileges are required.
#
#   GOEN_PERF_MODE=full      (default) -- native host speed, NO throttling.
#                            Use for ALL functional tests (SIM-01..05,
#                            tracker_video variants, autotune/reset, GUI).
#   GOEN_PERF_MODE=rk3588    -- pin to one host core and throttle the duty
#                            cycle to the RK3588-equivalent compute rate.
#                            Use ONLY for timing / energy measurements.
#
# CLI flags --full / --emulate override the env; env overrides the default.
# Every invocation prints exactly one startup line to stderr:
#   [perf] mode=full|rk3588 profile=<path> estimated=true|false|unknown
#
# Throttle mechanisms, in order: cgroup v2 cpu.max (if writable without
# root) -> cpulimit(1) (if installed) -> periodic SIGSTOP/SIGCONT in a
# private session (always available). Force one with PERF_THROTTLE=
# cgroup|cpulimit|sigstop|none. PERF_SCALE_OVERRIDE=<float> overrides the
# calibration (useful when correcting for qemu translation overhead).
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

usage() {
    cat <<EOF
usage: $0 [--full|--emulate] [--profile FILE] [--] COMMAND [ARGS...]

  --full      no throttling, native host speed (DEFAULT)
  --emulate   RK3588-equivalent CPU throttling (alias: --rk3588)
  --profile   calibration JSON (default: ./profile.json, then profile_template.json)
  --          end of throttle options

env: GOEN_PERF_MODE=full|rk3588, PERF_PROFILE, PERF_SCALE_OVERRIDE,
     PERF_THROTTLE=cgroup|cpulimit|sigstop|none, PERF_CPU=<core>,
     PERF_PERIOD_US=<int> (SIGSTOP period, default 20000)
EOF
}

die() { printf '[perf] ERROR: %s\n' "$*" >&2; exit 2; }
warn() { printf '[perf] WARNING: %s\n' "$*" >&2; }

MODE=""
PROFILE="${PERF_PROFILE:-}"
while [[ $# -gt 0 ]]; do
    case "$1" in
        --full)     MODE=full; shift ;;
        --emulate|--rk3588) MODE=rk3588; shift ;;
        --profile)  [[ $# -ge 2 ]] || die "--profile needs a path"; PROFILE="$2"; shift 2 ;;
        --profile=*) PROFILE="${1#*=}"; shift ;;
        -h|--help)  usage; exit 0 ;;
        --)         shift; break ;;
        -*)         die "unknown option: $1" ;;
        *)          break ;;
    esac
done

if [[ -z "$MODE" ]]; then MODE="${GOEN_PERF_MODE:-full}"; fi
case "$MODE" in
    full|rk3588) ;;
    *) die "GOEN_PERF_MODE must be 'full' or 'rk3588' (got: '$MODE')" ;;
esac

if [[ -z "$PROFILE" ]]; then
    if   [[ -f "$HERE/profile.json" ]]; then          PROFILE="$HERE/profile.json"
    elif [[ -f "$HERE/profile_template.json" ]]; then PROFILE="$HERE/profile_template.json"
    fi
fi

json_get() {
    local key="$1"
    [[ -n "$PROFILE" && -f "$PROFILE" ]] || return 0
    if command -v jq >/dev/null 2>&1; then
        # select(. != null) preserves a legitimate JSON false (jq's `//` drops it).
        jq -r "$key | select(. != null)" "$PROFILE" 2>/dev/null || true
    elif command -v python3 >/dev/null 2>&1; then
        python3 - "$PROFILE" "$key" <<'PY' 2>/dev/null || true
import json, sys
try:
    v = json.load(open(sys.argv[1]))
    for part in sys.argv[2].lstrip('.').split('.'):
        v = v[part]
    if v is not None:
        print(str(v).lower() if isinstance(v, bool) else v)
except Exception:
    pass
PY
    fi
}

norm_bool() {
    case "$(printf '%s' "$1" | tr '[:upper:]' '[:lower:]')" in
        true)  printf 'true\n' ;;
        false) printf 'false\n' ;;
        *)     printf 'unknown\n' ;;
    esac
}

EST="$(norm_bool "$(json_get .estimated)")"
if [[ "$EST" == unknown ]]; then EST="$(norm_bool "$(json_get .target.estimated)")"; fi

# The ONE required startup line. Always emitted, in both modes.
printf '[perf] mode=%s profile=%s estimated=%s\n' \
       "$MODE" "${PROFILE:-none}" "$EST" >&2

[[ $# -gt 0 ]] || die "no command given"

# ---------------------------------------------------------------- full mode
if [[ "$MODE" == full ]]; then
    exec "$@"                       # no taskset, no quota, no signals
fi

# -------------------------------------------------------------- rk3588 mode
if [[ "$EST" == true ]]; then
    {
        echo '=============================================================='
        echo '[perf] WARNING: RK3588 reference rate is ESTIMATED, NOT MEASURED.'
        echo '[perf] WARNING: timing numbers from this run are provisional.'
        echo '[perf] WARNING: run bench_cpu_arm64 on the board, then set'
        echo '[perf] WARNING: target_ops_per_sec + estimated:false in profile.json.'
        echo '=============================================================='
    } >&2
elif [[ "$EST" == unknown ]]; then
    warn "profile has no 'estimated' field; assuming uncalibrated profile"
fi

is_num() { [[ "$1" =~ ^[0-9]+([.][0-9]+)?([eE][+-]?[0-9]+)?$ ]]; }

scale="${PERF_SCALE_OVERRIDE:-}"
if [[ -z "$scale" || "$scale" == null ]]; then scale="$(json_get .cpuScale)"; fi
if [[ -z "$scale" || "$scale" == null ]]; then
    host="$(json_get .host_ops_per_sec)"
    target="$(json_get .target_ops_per_sec)"
    if is_num "$host" && is_num "$target"; then
        scale="$(awk -v h="$host" -v t="$target" 'BEGIN { printf "%.9f", h/t }')"
    fi
fi
is_num "$scale" || die "no valid cpuScale in $PROFILE (run validate.sh / fill profile.json)"
awk -v s="$scale" 'BEGIN { exit !(s > 0) }' || die "cpuScale must be > 0 (got $scale)"

pct="$(awk -v s="$scale" 'BEGIN { p = 100.0/s; if (p > 100) p = 100; printf "%.4f", p }')"
duty_correction="${PERF_DUTY_CORRECTION:-$(json_get .sigstop_duty_correction)}"
is_num "$duty_correction" || duty_correction=1.0
awk -v c="$duty_correction" 'BEGIN { exit !(c > 0 && c <= 1) }' || duty_correction=1.0
if awk -v s="$scale" 'BEGIN { exit !(s <= 1.0) }'; then
    warn "cpuScale=$scale <= 1: host is not faster than target; cannot accelerate, running unthrottled"
fi

CORE="${PERF_CPU:-$(json_get .host.cpu_core)}"
[[ "$CORE" =~ ^[0-9]+$ ]] || CORE=0
PERF_PERIOD_US="${PERF_PERIOD_US:-20000}"
[[ "$PERF_PERIOD_US" =~ ^[0-9]+$ ]] || PERF_PERIOD_US=20000

RUN=()
if command -v taskset >/dev/null 2>&1; then
    RUN+=(taskset -c "$CORE")
else
    warn "taskset missing: running without CPU affinity"
fi
RUN+=("$@")

CGROUP_DIR=""
try_cgroup() {
    local cg quota
    [[ "${PERF_THROTTLE:-auto}" == auto || "${PERF_THROTTLE:-auto}" == cgroup ]] || return 1
    [[ -d /sys/fs/cgroup ]] || return 1
    cg="/sys/fs/cgroup/goen_perf_emulation.$$"
    mkdir "$cg" 2>/dev/null || return 1
    quota="$(awk -v s="$scale" 'BEGIN { q=int(100000.0/s); if(q<1)q=1; if(q>100000)q=100000; print q }')"
    if ! echo "$quota 100000" > "$cg/cpu.max" 2>/dev/null; then
        rmdir "$cg" 2>/dev/null || true
        return 1
    fi
    CGROUP_DIR="$cg"
    return 0
}

run_cgroup() {
    printf '[perf] throttle=cgroup v2 cpu.max quota=%s/100000 core=%s scale=%s duty=%s%%\n' \
        "$(cat "$CGROUP_DIR/cpu.max" | cut -d' ' -f1)" "$CORE" "$scale" "$pct" >&2
    /bin/sh -c 'printf "%s\n" "$$" > "$1"; shift; exec "$@"' sh \
        "$CGROUP_DIR/cgroup.procs" "${RUN[@]}" &
    local child=$!
    local rc=0
    set +e
    wait "$child"; rc=$?
    set -e
    rmdir "$CGROUP_DIR" 2>/dev/null || true
    return "$rc"
}

run_cpulimit() {
    local pct_int
    pct_int="$(awk -v p="$pct" 'BEGIN { i=int(p); if(i<1)i=1; print i }')"
    printf '[perf] throttle=cpulimit limit=%s%% core=%s scale=%s\n' \
        "$pct_int" "$CORE" "$scale" >&2
    local rc=0
    set +e
    cpulimit -l "$pct_int" -- "${RUN[@]}"
    rc=$?
    set -e
    return "$rc"
}

# Fork-free timing via bash `read -t` on an unwritten FIFO; avoids spawning
# `sleep` twice per period (which would bias the duty cycle noticeably).
run_sigstop() {
    local tmpdir pidfile pgid watcher rc=0 i
    local run_s stop_s sig_pct
    sig_pct="$(awk -v p="$pct" -v c="$duty_correction" \
        'BEGIN { q=p*c; if(q<0.01)q=0.01; if(q>100)q=100; printf "%.4f", q }')"
    run_s="$(awk -v p="$sig_pct" -v t="$PERF_PERIOD_US" \
        'BEGIN { r=t*p/100.0; if(r<0.0001)r=0.0001; printf "%.6f", r/1000000.0 }')"
    stop_s="$(awk -v p="$sig_pct" -v t="$PERF_PERIOD_US" \
        'BEGIN { r=t*p/100.0; if(r<0.0001)r=0.0001; if(r>t-0.0001)r=t-0.0001; printf "%.6f", (t-r)/1000000.0 }')"
    printf '[perf] throttle=SIGSTOP/SIGCONT period=%sus run=%ss stop=%ss core=%s scale=%s duty=%s%% (corrected from %s%%, c=%s)\n' \
        "$PERF_PERIOD_US" "$run_s" "$stop_s" "$CORE" "$scale" "$sig_pct" "$pct" "$duty_correction" >&2

    tmpdir="$(mktemp -d "${TMPDIR:-/tmp}/goen-perf.XXXXXX")"
    pidfile="$tmpdir/pgid"
    mkfifo "$tmpdir/timer"
    exec 9<>"$tmpdir/timer"

    # Private session => we can stop the whole process group (qemu + children)
    # without ever stopping this wrapper or the caller's shell.
    setsid --wait /bin/sh -c 'printf "%s\n" "$$" > "$1"; shift; exec "$@"' sh \
        "$pidfile" "${RUN[@]}" &
    local launcher=$!
    for ((i=0; i<200; i++)); do
        [[ -s "$pidfile" ]] && break
        sleep 0.01
    done
    if [[ ! -s "$pidfile" ]]; then
        warn "target did not report its pgid; running unthrottled"
        kill "$launcher" 2>/dev/null || true
        wait "$launcher" 2>/dev/null || true
        exec 9>&- 9<&- 2>/dev/null || true
        rm -rf -- "$tmpdir"
        return 2
    fi
    pgid="$(cat "$pidfile")"

    (
        while kill -0 "$pgid" 2>/dev/null; do
            read -t "$run_s"  -u 9 || true
            [[ "${PERF_DEBUG_TIMING:-0}" == 1 ]] && printf '[perf:dbg] STOP %s\n' "$(date +%s%N)" >&2 || true
            kill -STOP -- "-$pgid" 2>/dev/null || break
            read -t "$stop_s" -u 9 || true
            [[ "${PERF_DEBUG_TIMING:-0}" == 1 ]] && printf '[perf:dbg] CONT %s\n' "$(date +%s%N)" >&2 || true
            kill -CONT -- "-$pgid" 2>/dev/null || break
        done
        kill -CONT -- "-$pgid" 2>/dev/null || true
    ) &
    watcher=$!

    set +e
    wait "$launcher"; rc=$?
    set -e

    kill "$watcher" 2>/dev/null || true
    wait "$watcher" 2>/dev/null || true
    kill -CONT -- "-$pgid" 2>/dev/null || true
    exec 9>&- 9<&- 2>/dev/null || true
    rm -rf -- "$tmpdir"
    return "$rc"
}

case "${PERF_THROTTLE:-auto}" in
    auto)
        if try_cgroup; then
            run_cgroup
        elif command -v cpulimit >/dev/null 2>&1; then
            run_cpulimit
        else
            run_sigstop
        fi
        ;;
    cgroup)
        if try_cgroup; then run_cgroup; else run_sigstop; fi
        ;;
    cpulimit)
        command -v cpulimit >/dev/null 2>&1 || die "PERF_THROTTLE=cpulimit requested but cpulimit is not installed"
        run_cpulimit
        ;;
    sigstop)  run_sigstop ;;
    none)     warn "PERF_THROTTLE=none: running UNTHROTTLED in rk3588 mode"; "${RUN[@]}" ;;
    *)        die "invalid PERF_THROTTLE=${PERF_THROTTLE}" ;;
esac
