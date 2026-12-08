#!/usr/bin/env bash
# Validate BOTH performance modes of throttle_cpu.sh.
#   full   : must show host-native ops/sec (ratio vs native ~= 1.0)
#   rk3588 : must converge to target_ops_per_sec (+/- 20 %)
# Also verifies that all three runs produced the SAME checksum, i.e. that
# throttling changed only the rate, never the work performed.
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BENCH="$HERE/bench_cpu"
THROTTLE="$HERE/throttle_cpu.sh"
CC="${CC:-gcc}"
ITERS="${VALIDATE_ITERS:-20000000}"
PROFILE="${PERF_PROFILE:-$HERE/profile.json}"
[[ -f "$PROFILE" ]] || PROFILE="$HERE/profile_template.json"

if [[ ! -x "$BENCH" ]]; then
    "$CC" -O2 -std=c11 -ffp-contract=off -fno-fast-math \
        -o "$BENCH" "$HERE/bench_cpu.c"
fi

json_get() {
    local key="$1"
    if command -v jq >/dev/null 2>&1; then
        # select(. != null) preserves a legitimate JSON false (jq's `//` drops it).
        jq -r "$key | select(. != null)" "$PROFILE" 2>/dev/null || true
    elif command -v python3 >/dev/null 2>&1; then
        python3 - "$PROFILE" "$key" <<'PY' 2>/dev/null || true
import json, sys
try:
    v = json.load(open(sys.argv[1]))
    for p in sys.argv[2].lstrip('.').split('.'):
        v = v[p]
    if v is not None:
        print(str(v).lower() if isinstance(v, bool) else v)
except Exception:
    pass
PY
    fi
}

field() { printf '%s\n' "$1" | sed -n "s/^$2=//p" | tail -1; }

ratio() { awk -v a="$1" -v b="$2" 'BEGIN { if (b <= 0) { print 0; exit } printf "%.4f", a/b }'; }
within_20() { awk -v r="$1" 'BEGIN { exit !(r >= 0.8 && r <= 1.2) }'; }

FAILED=0
report() {
    # $1 label, $2 measured ops/s, $3 reference ops/s, $4 checksum, $5 native checksum
    local label="$1" got="$2" ref="$3" sum="$4" native_sum="$5"
    local r; r="$(ratio "$got" "$ref")"
    local verdict="PASS"
    within_20 "$r" || verdict="FAIL"
    if [[ "$sum" != "$native_sum" ]]; then verdict="FAIL (checksum mismatch)"; fi
    [[ "$verdict" == PASS ]] || FAILED=1
    printf '[%-8s] ops/sec=%-14s ref=%-14s ratio=%-6s checksum=%s -> %s\n' \
        "$label" "$got" "$ref" "$r" "$sum" "$verdict"
}

echo "[validate] profile=$PROFILE estimated=$(json_get .estimated) iters=$ITERS"
echo "[validate] NOTE: 'full' is the DEFAULT mode for all functional tests."

NATIVE_OUT="$(GOEN_PERF_MODE=full "$BENCH" "$ITERS")"
NATIVE_OPS="$(field "$NATIVE_OUT" ops_per_sec)"
NATIVE_SUM="$(field "$NATIVE_OUT" checksum)"
printf '[%-8s] ops/sec=%-14s ref=%-14s ratio=%-6s checksum=%s -> BASELINE\n' \
    native "$NATIVE_OPS" "$NATIVE_OPS" 1.0000 "$NATIVE_SUM"

FULL_OUT="$(GOEN_PERF_MODE=full "$THROTTLE" "$BENCH" "$ITERS")"
FULL_OPS="$(field "$FULL_OUT" ops_per_sec)"
FULL_SUM="$(field "$FULL_OUT" checksum)"
report full "$FULL_OPS" "$NATIVE_OPS" "$FULL_SUM" "$NATIVE_SUM"

TARGET="$(json_get .target_ops_per_sec)"
if [[ -z "$TARGET" || "$TARGET" == null ]]; then
    echo "[validate] ERROR: no target_ops_per_sec in $PROFILE" >&2
    exit 2
fi
RK_OUT="$(GOEN_PERF_MODE=rk3588 "$THROTTLE" "$BENCH" "$ITERS")"
RK_OPS="$(field "$RK_OUT" ops_per_sec)"
RK_SUM="$(field "$RK_OUT" checksum)"
report rk3588 "$RK_OPS" "$TARGET" "$RK_SUM" "$NATIVE_SUM"

echo "[validate] result: $([[ $FAILED -eq 0 ]] && echo PASS || echo FAIL)"
exit "$FAILED"
