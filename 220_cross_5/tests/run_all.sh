#!/usr/bin/env bash
# Единый раннер тестов qgst-goen220:
#   1) host: tracker math (unit/)         — 35 тестов, g++ 13, без Qt/GStreamer
#   2) host: tracker .so model (tracker_stub/) — 292 проверки, OpenCV4
#   3) qemu-user: кросс-собранные Qt6-интеграционные тесты (integration/)
#
# Usage:
#   ./run_all.sh [build-root]
#   SKIP_QEMU=1 ./run_all.sh          # не запускать qemu-тесты
#   SKIP_INTEGRATION=1 ./run_all.sh   # полностью пропустить интеграционные тесты
#   CXX=/path/to/aarch64-g++ SYSROOT=... QT_STAGE=... ./run_all.sh
#
# Коды возврата: 0 — все включённые наборы прошли; 1 — хоть один провалился.
# Пропуск из-за отсутствия инструментов/флагов НЕ считается провалом.
set -uo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_ROOT="${1:-/tmp/goen220-tests}"
UNIT_BUILD="$BUILD_ROOT/unit"
STUB_BUILD="$BUILD_ROOT/tracker_stub"
INTEGRATION_BUILD="$BUILD_ROOT/integration"
INTEGRATION_RUN_DIR="$BUILD_ROOT/integration-run"

CXX="${CXX:-/bin/aarch64-linux-gnu-g++-11}"
SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"
QT_STAGE="${QT_STAGE:-/home/projects/goen-220/qt_arm64_build/stage}"
QEMU="${QEMU_AARCH64:-${QEMU:-}}"
SKIP_QEMU="${SKIP_QEMU:-0}"
SKIP_INTEGRATION="${SKIP_INTEGRATION:-0}"

declare -a RESULTS=()
note()  { RESULTS+=("$1: $2"); }
pass()  { note "$1" "PASS"; }
fail()  { note "$1" "FAIL"; }
skip()  { note "$1" "SKIP ($2)"; }

run_ctest_suite() {
    local name="$1" src="$2" build="$3"
    echo
    echo "=== $name (host) ==="
    mkdir -p "$build"
    if cmake -S "$src" -B "$build" >"$build.configure.log" 2>&1 && \
       cmake --build "$build" -j >"$build.build.log" 2>&1 && \
       ctest --test-dir "$build" --output-on-failure; then
        pass "$name"
        return 0
    fi
    fail "$name"
    echo "  configure: $build.configure.log"
    echo "  build    : $build.build.log"
    return 1
}

rc=0

run_ctest_suite "unit"        "$HERE/unit"          "$UNIT_BUILD"        || rc=1
run_ctest_suite "tracker_stub" "$HERE/tracker_stub" "$STUB_BUILD"        || rc=1

echo
echo "=== acceptance ДО/ПОСЛЕ автокалибровки (host, node) ==="
if command -v node >/dev/null 2>&1; then
    if node "$HERE/visualization/run_acceptance.js"; then
        pass acceptance
    else
        fail acceptance
        rc=1
    fi
else
    skip acceptance "нет node"
fi

echo
echo "=== integration (cross aarch64 / qemu-user) ==="
if [[ "$SKIP_INTEGRATION" == "1" ]]; then
    skip integration "SKIP_INTEGRATION=1"
elif [[ "$SKIP_QEMU" == "1" ]]; then
    skip integration "SKIP_QEMU=1"
elif [[ ! -x "$CXX" ]]; then
    skip integration "нет кросс-компилятора $CXX"
elif [[ ! -d "$SYSROOT" ]]; then
    skip integration "нет sysroot $SYSROOT"
elif [[ ! -d "$QT_STAGE" ]]; then
    skip integration "нет Qt6 stage $QT_STAGE"
else
    if [[ -z "$QEMU" ]]; then
        if command -v qemu-aarch64-static >/dev/null 2>&1; then
            QEMU="$(command -v qemu-aarch64-static)"
        elif command -v qemu-aarch64 >/dev/null 2>&1; then
            QEMU="$(command -v qemu-aarch64)"
        else
            skip integration "нет qemu-aarch64 / qemu-aarch64-static"
        fi
    fi
    if [[ -n "$QEMU" ]]; then
        mkdir -p "$INTEGRATION_BUILD"
        if cmake -S "$HERE/integration" -B "$INTEGRATION_BUILD" \
                -DCMAKE_SYSTEM_NAME=Linux \
                -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
                -DCMAKE_CXX_COMPILER="$CXX" \
                -DCMAKE_SYSROOT="$SYSROOT" \
                -DCMAKE_PREFIX_PATH="$QT_STAGE" \
                -DGOEN220_SYSROOT="$SYSROOT" \
                -DQT_STAGE="$QT_STAGE" \
                >"$INTEGRATION_BUILD.configure.log" 2>&1 && \
           cmake --build "$INTEGRATION_BUILD" -j >"$INTEGRATION_BUILD.build.log" 2>&1; then
            echo "  cross build: OK ($INTEGRATION_BUILD/goen220_integration_tests)"
            mkdir -p "$INTEGRATION_RUN_DIR"
            if LC_ALL=C.UTF-8 \
               QEMU_AARCH64="$QEMU" \
               RUN_DIR="$INTEGRATION_RUN_DIR" \
               RUN_TIMEOUT="${INTEGRATION_TIMEOUT:-180}" \
               QEMU_NO_STAGE=1 \
               "$HERE/qemu/run_user.sh" \
                   "$INTEGRATION_BUILD/goen220_integration_tests"; then
                pass integration
            else
                fail integration
                rc=1
            fi
        else
            fail integration
            echo "  configure: $INTEGRATION_BUILD.configure.log"
            echo "  build    : $INTEGRATION_BUILD.build.log"
            rc=1
        fi
    fi
fi

echo
echo "=== summary (build root: $BUILD_ROOT) ==="
for line in "${RESULTS[@]}"; do
    printf '  %-14s %s\n' "${line%%: *}" "${line#*: }"
done
echo "=== overall rc=$rc ==="
exit "$rc"
