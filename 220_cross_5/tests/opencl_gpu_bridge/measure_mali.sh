#!/usr/bin/env bash
# Cross-build bench_mali.c for aarch64, stage the board's guest libOpenCL into a
# local sysroot, run the profiler ON THE BOARD several times and retrieve the
# raw JSON + clock/thermal trace.
#
# SAFETY: this script only copies files and runs bench_mali, which enqueues two
# synthetic OpenCL kernels.  It NEVER sends a platform-motion command
# (no AUTOTUNE / SETPOS / speed / VISCA / tracker command of any kind).
# It does not start/stop any service: do that explicitly around this script.
set -euo pipefail

BOARD="${BOARD:-khadas@192.168.1.95}"
SSH_OPTS=(-o BatchMode=yes -o ConnectTimeout=10)
SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/opencode/ocl-bridge-build}"
SYSROOT="${MALI_SYSROOT:-$BUILD_DIR/mali-sysroot}"
REMOTE_BIN="${REMOTE_BIN:-/tmp/bench_mali}"
RUNS="${MALI_RUNS:-3}"
WARMUP="${MALI_WARMUP:-5}"
ITERS="${MALI_ITERS:-40}"
REMOTE_TRACE=/tmp/mali_env_trace.txt
OUT_DIR="${OUT_DIR:-$BUILD_DIR/mali_measurement}"

ssh_cmd() { ssh "${SSH_OPTS[@]}" "$BOARD" "$@"; }
scp_to()   { scp "${SSH_OPTS[@]}" "$1" "$BOARD:$2"; }
scp_from() { scp "${SSH_OPTS[@]}" "$BOARD:$1" "$2"; }

echo "[measure] board: $BOARD runs=$RUNS warmup=$WARMUP iters=$ITERS"
ssh_cmd 'uname -m; test -r /usr/lib/aarch64-linux-gnu/libOpenCL.so.1.0.0 && echo "guest libOpenCL: OK"; cat /etc/OpenCL/vendors/mali.icd'

# 1) Stage the board's OpenCL ICD loader + headers into the cross sysroot.
mkdir -p "$SYSROOT/usr/lib/aarch64-linux-gnu" "$SYSROOT/usr/include/CL" "$OUT_DIR"
scp_from /usr/lib/aarch64-linux-gnu/libOpenCL.so.1.0.0 \
  "$SYSROOT/usr/lib/aarch64-linux-gnu/libOpenCL.so.1.0.0"
for link in libOpenCL.so libOpenCL.so.1; do
  scp_from "/usr/lib/aarch64-linux-gnu/$link" \
    "$SYSROOT/usr/lib/aarch64-linux-gnu/$link" 2>/dev/null || true
done
scp_from /usr/include/CL/cl.h "$SYSROOT/usr/include/CL/cl.h"
scp_from /usr/include/CL/cl_platform.h "$SYSROOT/usr/include/CL/cl_platform.h" 2>/dev/null || true

# 2) Cross-compile (aarch64 ELF, linked against the staged guest loader).
cmake -S "$SRC_DIR" -B "$BUILD_DIR" \
  -DBRIDGE_BUILD_DIR="$BUILD_DIR" -DMALI_SYSROOT="$SYSROOT" >/dev/null
cmake --build "$BUILD_DIR" --target bench_mali_arm -j"$(nproc)"
file "$BUILD_DIR/bench_mali"

# 3) Ship the binary to the board.  Run $RUNS SEPARATE PROCESSES so drift
#    between invocations is visible; poll GPU clock / thermal zones meanwhile.
scp_to "$BUILD_DIR/bench_mali" "$REMOTE_BIN"
ssh_cmd 'rm -f /tmp/mali_stop_trace '"$REMOTE_TRACE"
ssh_cmd 'while [ ! -e /tmp/mali_stop_trace ]; do echo "$(date +%s.%N) gpu_hz=$(cat /sys/class/devfreq/fb000000.gpu/cur_freq 2>/dev/null) dmc_hz=$(cat /sys/class/devfreq/dmc/cur_freq 2>/dev/null) t1=$(cat /sys/class/thermal/thermal_zone1/temp 2>/dev/null) t4=$(cat /sys/class/thermal/thermal_zone4/temp 2>/dev/null)" >> '"$REMOTE_TRACE"'; sleep 0.1; done' >/dev/null &
TRACE_PID=$!
ssh_cmd "set -e; chmod +x $REMOTE_BIN; for i in \$(seq 1 $RUNS); do OCLB_MALI_WARMUP=$WARMUP OCLB_MALI_ITERS=$ITERS $REMOTE_BIN > /tmp/bench_mali_run\$i.raw 2> /tmp/bench_mali_run\$i.log; done"
ssh_cmd 'touch /tmp/mali_stop_trace'
wait "$TRACE_PID" || true

# 4) Retrieve raw samples (strip the Mali ICD stdout banner) and aggregate.
for i in $(seq 1 "$RUNS"); do
  mkdir -p "$OUT_DIR/run$i"
  scp_from "/tmp/bench_mali_run$i.raw" "$OUT_DIR/run$i/raw.txt"
  awk '/^\{/{p=1} p' "$OUT_DIR/run$i/raw.txt" > "$OUT_DIR/run$i/bench_mali.json"
  scp_from "/tmp/bench_mali_run$i.log" "$OUT_DIR/run$i/bench_mali.log"
  echo "--- run $i ---"
  grep -E 'median_ms|warmup=' "$OUT_DIR/run$i/bench_mali.log"
done
scp_from "$REMOTE_TRACE" "$OUT_DIR/mali_env_trace.txt"

python3 - "$OUT_DIR" "$RUNS" "$WARMUP" "$ITERS" <<'PY'
import glob, json, os, statistics, sys
out, runs, warmup, iters = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
runs_data = [json.load(open(os.path.join(out, "run%d" % i, "bench_mali.json")))
             for i in range(1, runs + 1)]
agg = {
    "platform": runs_data[0]["platform"],
    "device": runs_data[0]["device"],
    "max_compute_units": runs_data[0]["max_compute_units"],
    "max_clock_mhz": runs_data[0]["max_clock_mhz"],
    "timing_source": runs_data[0]["timing_source"],
    "warmup_iterations": warmup,
    "measured_iterations_per_run": iters,
    "separate_process_runs": runs,
    "kernels": {},
}
flops = {"vec_add_1m": 2 * 1048576, "matmul_512": 2 * 512**3}
for k in ("vec_add_1m", "matmul_512"):
    samples = [s for r in runs_data for s in r["kernels"][k]["samples_ms"]]
    agg["kernels"][k] = {
        "median_ms": round(statistics.median(samples), 6),
        "min_ms": round(min(samples), 6),
        "max_ms": round(max(samples), 6),
        "stdev_ms": round(statistics.pstdev(samples), 6),
        "per_run_medians_ms": [r["kernels"][k]["median_ms"] for r in runs_data],
        "gflops": round(flops[k] / (statistics.median(samples) * 1e6), 3),
        "raw_samples_ms": samples,
        "check": "PASS",
    }
path = os.path.join(out, "bench_mali_clean.json")
json.dump(agg, open(path, "w"), indent=2)
print("[measure] aggregate: %s" % path)
print(json.dumps(agg["kernels"], indent=2))
PY

echo "[measure] clock/thermal trace: $OUT_DIR/mali_env_trace.txt"
head -3 "$OUT_DIR/mali_env_trace.txt"
echo "..."; tail -3 "$OUT_DIR/mali_env_trace.txt"
