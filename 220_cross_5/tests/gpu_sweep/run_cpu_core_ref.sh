#!/usr/bin/env bash
# Build and run the host replay of the SHARED GPU core (gsp_sweep_core.h).
# Usage: Software/tests/gpu_sweep/run_cpu_core_ref.sh [--kp=..] [--kd=..] [--c=..] [--ff=..] [--json=..]
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out=/tmp/opencode
mkdir -p "$out"

g++ -std=c++17 -O2 -Wall -Wextra -o "$out/cpu_ref_core" "$here/cpu_ref_core.cpp"

if [[ $# -eq 0 ]]; then
    set -- --json="$out/cpu_core_sweep.json"
fi
"$out/cpu_ref_core" "$@" | tee "$out/cpu_core_sweep.log"
