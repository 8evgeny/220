#!/usr/bin/env bash
# Build and run the host CPU reference sweep (no Qt, no board, no repo edits).
# Usage: Software/tests/gpu_sweep/run_cpu_ref.sh [--kp=..] [--kd=..] [--c=..] [--ff=..] [--json=..]
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
out=/tmp/opencode
mkdir -p "$out"

g++ -std=c++17 -O2 -o "$out/cpu_ref" \
    -I"$root/Software/src/app/gpf/tracker_adapter" \
    -I"$root/Software/src/app/gpf" \
    -I"$root/Software/tests/unit" \
    "$here/cpu_ref.cpp" \
    "$root/Software/tests/unit/white_box_adapter.cpp" \
    "$root/Software/tests/unit/white_box_pid.cpp" \
    "$root/Software/src/app/gpf/motion_profile.cpp" \
    "$root/Software/src/app/gpf/position_controller.cpp"

if [[ $# -eq 0 ]]; then
    set -- --json="$out/cpu_sweep.json"
fi
"$out/cpu_ref" "$@" | tee "$out/cpu_sweep.log"
