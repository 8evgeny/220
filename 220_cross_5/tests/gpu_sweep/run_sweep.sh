#!/usr/bin/env bash
# Build and run the deterministic GPU parameter sweep.  Does NOT touch the
# board, does NOT run run_all.sh, does NOT modify production sources.
set -euo pipefail
cd "$(dirname "$0")"

echo "===== nvidia-smi (BEFORE) ====="
nvidia-smi --query-gpu=name,driver_version,compute_cap,utilization.gpu,memory.used,power.draw,temperature.gpu --format=csv,noheader

# RTX 5070 = Blackwell sm_120; CUDA 13.0 toolchain.
# Use the CONSISTENT toolkit at /usr/local/cuda-13.0: /usr/bin/nvcc is 13.0 but
# /usr/bin/cudafe++ is 12.0 on this box (mismatched -> "--static-host-stub").
# CUDA 13.0 supports gcc<=12 as host compiler (default gcc-13 is rejected).
NVCC=${NVCC:-/usr/local/cuda-13.0/bin/nvcc}
# Strict FP mode is REQUIRED for the GPU/CPU cross-check: fast-math, FMA
# contraction and FTZ make device and host round differently on this
# nonlinear, flip-count-sensitive model (that was the 0.0717 / 999 delta).
"$NVCC" -O3 -lineinfo -ccbin g++-12 \
        -fmad=false --ftz=false --prec-div=true --prec-sqrt=true \
        -gencode arch=compute_120,code=sm_120 \
        -o gsp_sweep gsp_sweep.cu

echo "===== SWEEP (args: $*) ====="
./gsp_sweep "$@"

echo "===== nvidia-smi (AFTER) ====="
nvidia-smi --query-gpu=name,driver_version,compute_cap,utilization.gpu,memory.used,power.draw,temperature.gpu --format=csv,noheader
