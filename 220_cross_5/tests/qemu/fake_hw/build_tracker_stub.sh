#!/usr/bin/env bash
# Build an aarch64 drop-in replacement for lib_trac_tmml_8_CL.so from the
# tracker model in Software/tests/tracker_stub.
#
# The real backend requires OpenCL, which is unavailable under qemu-user.
# The stub exports the same create_track()/get_trac() symbols, so qemu can
# load it via LD_LIBRARY_PATH (see TRACKER_STUB_DIR in run_user.sh).
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "$HERE/../../../.." && pwd)"
CXX="${CXX:-/bin/aarch64-linux-gnu-g++-11}"
SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"
OUT="${TRACKER_STUB_DIR:-$HERE/shadow/tracker_stub}"

[[ -x "$CXX" ]] || { echo "no cross compiler: $CXX" >&2; exit 2; }
mkdir -p "$OUT"

"$CXX" -std=c++17 -fPIC -shared -O2 \
    -I "$ROOT/Software/tests/tracker_stub" \
    -I "$ROOT/Software/src/app/track" \
    -I "$SYSROOT/usr/include/opencv4" \
    "$ROOT/Software/tests/tracker_stub/trac_stub.cpp" \
    -o "$OUT/lib_trac_tmml_8_CL.so"

echo "stub: $OUT/lib_trac_tmml_8_CL.so"
echo "use:  TRACKER_STUB_DIR=$OUT USE_FAKE_HW=1 ./run_user.sh"
