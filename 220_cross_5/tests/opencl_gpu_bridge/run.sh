#!/usr/bin/env bash
# Start the host OpenCL->GPU server, run a qemu-user command with the ARM64
# shim first on LD_LIBRARY_PATH, then stop the server.
#
# Performance mode (OCLB_PERF_MODE, default = full):
#   --full     native RTX 5070 speed, NO synthetic slowdown. This is the
#              default for ALL functional tests (video variants, autotune,
#              reset/reacquire, JSON equivalence) and keeps the measured
#              8-17x speedup. Timing tests in this mode are meaningless for
#              the Mali target.
#   --emulate  apply the synthetic Mali-G610 slowdown configured by
#              OCLB_GPU_SLOWDOWN / OCLB_SYNTH_DELAY_US (or read the factor
#              from gpu_profile.json when neither is set). Use ONLY for
#              tests that measure kernel latency.
# The existing PoCL path is untouched: nothing in this script sources the
# PoCL env or changes production files.  If you do not run this script, the
# tracker keeps using libpocl exactly as before.
#
# Usage:
#   ./run.sh --smoke
#   ./run.sh --full --smoke
#   ./run.sh --emulate qemu-aarch64-static -L "$SYSROOT" /path/to/arm64/binary ARGS...
#   ./run.sh --bench                       # native RTX numbers (full mode)
#   OCLB_PERF_MODE=mali ./run.sh --bench   # Mali-estimate numbers
#   ./run.sh qemu-aarch64-static -L "$SYSROOT" /path/to/arm64/binary ARGS...
#
# Env: BRIDGE_BUILD_DIR, QEMU_AARCH64, SYSROOT, BRIDGE_SERVER_LOG, OCLB_VERBOSE,
#      OCLB_PERF_MODE, OCLB_GPU_SLOWDOWN, OCLB_SYNTH_DELAY_US.
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BRIDGE_BUILD_DIR:-$HERE/build}"
SHIM_DIR="$BUILD_DIR"                    # contains libOpenCL.so.1
SERVER="$BUILD_DIR/gpu_server"
BENCH="$BUILD_DIR/bench_gpu"
SMOKE="$BUILD_DIR/smoke_arm"
SERVER_LOG="${BRIDGE_SERVER_LOG:-/tmp/opencode/ocl_bridge_server.log}"
QEMU="${QEMU_AARCH64:-/usr/bin/qemu-aarch64-static}"
RAW_SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"

usage() {
    sed -n '19,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 2
}

[[ $# -gt 0 ]] || usage

PERF_MODE="${OCLB_PERF_MODE:-full}"
DO_SMOKE=0
DO_BENCH=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --full)    PERF_MODE=full; shift ;;
        --emulate) PERF_MODE=mali; shift ;;
        --smoke)   DO_SMOKE=1; shift ;;
        --bench)   DO_BENCH=1; shift ;;
        -h|--help) usage ;;
        *)         break ;;
    esac
done

case "$PERF_MODE" in
    full|mali) ;;
    *) echo "[bridge] invalid OCLB_PERF_MODE='$PERF_MODE' (expected full|mali)" >&2; exit 2 ;;
esac
export OCLB_PERF_MODE="$PERF_MODE"

if [[ "$PERF_MODE" == "full" ]]; then
    if [[ -n "${OCLB_GPU_SLOWDOWN:-}" || -n "${OCLB_SYNTH_DELAY_US:-}" ]]; then
        echo "[bridge] full mode: ignoring OCLB_GPU_SLOWDOWN / OCLB_SYNTH_DELAY_US" >&2
    fi
    unset OCLB_GPU_SLOWDOWN OCLB_SYNTH_DELAY_US
else
    if [[ -z "${OCLB_GPU_SLOWDOWN:-}" && -z "${OCLB_SYNTH_DELAY_US:-}" ]]; then
        PROFILE="$HERE/gpu_profile.json"
        if [[ -f "$PROFILE" ]] && command -v jq >/dev/null 2>&1; then
            factor="$(jq -r '.slowdownFactor' "$PROFILE")"
            if [[ "$factor" != "null" && -n "$factor" ]]; then
                export OCLB_GPU_SLOWDOWN="$factor"
                echo "[bridge] mali mode: using slowdownFactor=$factor from gpu_profile.json" >&2
            fi
        else
            echo "[bridge] mali mode: set OCLB_GPU_SLOWDOWN or OCLB_SYNTH_DELAY_US" >&2
        fi
    fi
fi

# Build on demand so the script works right after checkout.
if [[ ! -f "$SERVER" || ! -f "$SHIM_DIR/libOpenCL.so.1" || ! -f "$SMOKE" || ! -f "$BENCH" ]]; then
    echo "[bridge] building bridge artifacts in $BUILD_DIR ..." >&2
    cmake -S "$HERE" -B "$BUILD_DIR" -DBRIDGE_BUILD_DIR="$BUILD_DIR"
    cmake --build "$BUILD_DIR" -j
fi

if [[ "$DO_BENCH" == 1 ]]; then
    [[ $# -eq 0 ]] || { echo "[bridge] --bench takes no qemu arguments" >&2; exit 2; }
    echo "[bridge] running bench_gpu (perf_mode=$PERF_MODE)" >&2
    exec "$BENCH" "$@"
fi

[[ $# -gt 0 || "$DO_SMOKE" == 1 ]] || usage

if [[ "$DO_SMOKE" == 1 ]]; then
    [[ -x "$QEMU" ]] || { echo "[bridge] qemu not found: $QEMU" >&2; exit 127; }
    [[ -d "$RAW_SYSROOT" ]] || { echo "[bridge] sysroot not found: $RAW_SYSROOT" >&2; exit 2; }
    set -- "$QEMU" -L "$RAW_SYSROOT" "$SMOKE"
fi

mkdir -p "$(dirname -- "$SERVER_LOG")"
: > "$SERVER_LOG"

"$SERVER" >"$SERVER_LOG" 2>&1 &
SERVER_PID=$!

cleanup() {
    if kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi
}
trap cleanup EXIT INT TERM

# Wait until the server has bound its sockets (up to ~5 s).
for _ in $(seq 1 100); do
    if grep -q 'listening' "$SERVER_LOG" 2>/dev/null; then
        break
    fi
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        echo "[bridge] server exited during startup:" >&2
        cat "$SERVER_LOG" >&2
        exit 1
    fi
    sleep 0.05
done
if ! grep -q 'listening' "$SERVER_LOG" 2>/dev/null; then
    echo "[bridge] server did not become ready; log: $SERVER_LOG" >&2
    cat "$SERVER_LOG" >&2
    exit 1
fi
echo "[bridge] server ready (pid=$SERVER_PID, log=$SERVER_LOG, perf_mode=$PERF_MODE)" >&2
echo "[bridge] LD_LIBRARY_PATH shim first: $SHIM_DIR" >&2

# CRITICAL: shim directory MUST precede PoCL / sysroot library paths.
export LD_LIBRARY_PATH="$SHIM_DIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

set +e
"$@"
RC=$?
set -e
exit "$RC"
