#!/usr/bin/env bash
# Запуск SIM-03 / SIM-04 под qemu-user + PoCL + РЕАЛЬНЫЙ lib_trac_tmml_8_CL.so.
# Ничего не ставится в систему; все временные файлы — в /tmp/opencode.
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SOFTWARE="$(cd -- "$HERE/../.." && pwd)"
APP="$SOFTWARE/src/app"
RAW_SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"
SYSROOT="$RAW_SYSROOT"
QT_STAGE="${QT_STAGE:-/home/projects/goen-220/qt_arm64_build/stage}"
POCL_PREFIX="${POCL_PREFIX:-/tmp/opencode/pocl_icd_arm64}"
QEMU_BIN="${QEMU_AARCH64:-/usr/bin/qemu-aarch64-static}"

# Разбор флагов оболочки. `--autotune` выбирает SIM-04; остальные флаги
# пробрасываются бинарнику (он умеет --video/--channel/--scale/...).
MODE=sim03
VIDEO=rect
CHANNEL=tv
GPU=0
EXTRA=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        --autotune) MODE=sim04; shift ;;
        --gpu)      GPU=1; shift ;;
        --video)    VIDEO="${2:-rect}"; EXTRA+=("$1" "${2:-rect}"); shift 2 ;;
        --channel)  CHANNEL="${2:-tv}"; EXTRA+=("$1" "${2:-tv}"); shift 2 ;;
        --scale|--reset-at|--min-ball-radius|--frames|--dx)
                    EXTRA+=("$1" "${2:-}"); shift 2 ;;
        --*)        EXTRA+=("$1"); shift ;;
        *)          break ;;
    esac
done

DEFAULT_BIN="/tmp/opencode/tracker-video-build/test_real_tracker_video"
[[ "$MODE" == "sim04" ]] && DEFAULT_BIN="/tmp/opencode/tracker-video-build/test_real_tracker_autotune_video"
if [[ -z "${BIN:-}" ]]; then
    BIN="${1:-$DEFAULT_BIN}"
    [[ $# -gt 0 ]] && shift
fi
EXTRA+=("$@")

if [[ "$VIDEO" == "rect" && "$CHANNEL" == "tv" ]]; then
    DEFAULT_OUT="/tmp/opencode/tracker_video_${MODE}.json"
else
    DEFAULT_OUT="/tmp/opencode/tracker_video_${MODE}_${VIDEO}_${CHANNEL}.json"
fi
OUT="${OUT:-$DEFAULT_OUT}"
INI="${INI:-$SOFTWARE/prebuild/gst/tracking.ini}"

if [[ ! -f "$POCL_PREFIX/env.sh" ]]; then
    echo "[SIM-03/04] готовлю PoCL (первый запуск) ..." >&2
    "$HERE/../qemu/fake_hw/setup_pocl_icd.sh"
fi
# shellcheck disable=SC1090
source "$POCL_PREFIX/env.sh"     # OCL_ICD_VENDORS, POCL_CACHE_DIR, SYSROOT=оверлей

# PoCL запускает clang-16 (aarch64) для сборки OpenCL-ядер; clang ищет `ld`
# в хостовом PATH и находит x86-64 /usr/bin/ld → "unrecognised emulation mode:
# aarch64linux". Подкладываем qemu-обёртку над aarch64-linux-gnu-ld.
WRAP="${POCL_PREFIX}/qemu-toolchain-bin"
mkdir -p "$WRAP"
cat > "$WRAP/ld" <<EOF
#!/bin/sh
exec $QEMU_BIN -L $SYSROOT $SYSROOT/usr/bin/aarch64-linux-gnu-ld "\$@"
EOF
chmod +x "$WRAP/ld"
export PATH="$WRAP:$PATH"

# НЕ задавайте TRACKER_STUB_DIR: иначе LD_LIBRARY_PATH подсунет заглушку.
export LD_LIBRARY_PATH="$APP/lib:$QT_STAGE/lib:$QT_STAGE/usr/lib/aarch64-linux-gnu:\
$SYSROOT/usr/lib/aarch64-linux-gnu:${LD_LIBRARY_PATH:-}"

# Идентичная qemu-команда для обоих бэкендов (elin path не меняется).
run_pocl() {
    "$QEMU_BIN" -L "$SYSROOT" "$BIN" "$OUT" "$INI" "${EXTRA[@]}"
}

# GPU-путь: bridge/run.sh сам стартует gpu_server, ждёт 'listening', кладёт
# ARM64-шим First на LD_LIBRARY_PATH (ПЕРЕД PoCL) и останавливает сервер на exit.
# Передаём тот же sysroot/бинарник/аргументы — разница только в cl_* бэкенде.
run_gpu() {
    # host gpu_server — x86-64: не должен видеть ARM64 PoCL ICD из env.sh,
    # иначе его ICD loader не находит ни одной платформы. Гостю ICD не нужен
    # (cl_* идут через шим), PoCL-переменные убираем только для этого child.
    env -u OCL_ICD_VENDORS -u POCL_ICD -u POCL_CACHE_DIR \
    BRIDGE_BUILD_DIR="${BRIDGE_BUILD_DIR:-/tmp/opencode/ocl-bridge-build}" \
    BRIDGE_SERVER_LOG="${BRIDGE_SERVER_LOG:-/tmp/opencode/ocl_bridge_tracker_video.log}" \
    QEMU_AARCH64="$QEMU_BIN" \
    SYSROOT="$SYSROOT" \
    "$HERE/../opencl_gpu_bridge/run.sh" \
        "$QEMU_BIN" -L "$SYSROOT" "$BIN" "$OUT" "$INI" "${EXTRA[@]}"
}

if [[ "$GPU" == "1" ]]; then
    GPU_LOG="${BRIDGE_SERVER_LOG:-/tmp/opencode/ocl_bridge_tracker_video.log}"
    set +e
    run_gpu
    GPU_RC=$?
    set -e
    if [[ $GPU_RC -ne 0 ]]; then
        echo "[gpu] GPU path FAILED (rc=$GPU_RC). Server log ($GPU_LOG):" >&2
        cat "$GPU_LOG" >&2 2>/dev/null || true
        echo "[gpu] Falling back to PoCL (CPU) path automatically." >&2
        run_pocl
        exit $?
    fi
    echo "[gpu] GPU path OK; server log: $GPU_LOG" >&2
    exit 0
fi

run_pocl
