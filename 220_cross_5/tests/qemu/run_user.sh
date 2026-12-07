#!/usr/bin/env bash
# qemu-user: запуск кросс-собранного aarch64 бинарника (или unit-теста)
# через qemu-aarch64 -L <sysroot>.
#
# Ничего не устанавливает. Если qemu-aarch64 отсутствует — внятное сообщение
# и выход с кодом 127.
#
# Использование:
#   ./run_user.sh [ФАЙЛ_aarch64 [АРГУМЕНТЫ ...]]
#   USE_FAKE_HW=1 ./run_user.sh                  # с подставными service/sudo/v4l2-ctl
#   RUN_TIMEOUT=60 ./run_user.sh /path/to/test   # ограничить время работы
#
# Переменные: QEMU_AARCH64/QEMU, SYSROOT, QT_STAGE, CONFIG_INI, TRACKING_INI,
# RUN_DIR, QEMU_LOG, RUN_TIMEOUT, USE_FAKE_HW, QEMU_NO_STAGE.
# Подробности — README.md.

set -uo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SOFTWARE_DIR="$(cd -- "$SCRIPT_DIR/../.." && pwd)"

SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"
QT_STAGE="${QT_STAGE:-/home/projects/goen-220/qt_arm64_build/stage}"
FAKE_HW_DIR="$SCRIPT_DIR/fake_hw"

usage() {
    sed -n '2,13p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

# ── поиск qemu-user (не ставим, только проверяем) ──────────────────────────
resolve_qemu() {
    local candidate
    if [[ -n "${QEMU_AARCH64:-${QEMU:-}}" ]]; then
        candidate="${QEMU_AARCH64:-$QEMU}"
        if command -v "$candidate" >/dev/null 2>&1; then
            command -v "$candidate"
            return 0
        fi
        if [[ -x "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
        printf '[run_user] QEMU NOT FOUND: указан QEMU_AARCH64=%s (нет в PATH и не исполняемый файл)\n' \
            "$candidate" >&2
        return 127
    fi
    for candidate in qemu-aarch64 qemu-aarch64-static; do
        if command -v "$candidate" >/dev/null 2>&1; then
            command -v "$candidate"
            return 0
        fi
    done
    cat >&2 <<'EOF'
[run_user] QEMU NOT FOUND: не найден qemu-aarch64 / qemu-aarch64-static.

Это нормально на этапе подготовки: эмулятор ставится отдельно, в фоне.
После установки проверьте:   command -v qemu-aarch64
Либо укажите путь явно:      QEMU_AARCH64=/path/to/qemu-aarch64 ./run_user.sh

(установка НА ЭТОМ ХОСТЕ намеренно не выполняется этим скриптом;
 типичный пакет в Ubuntu/Debian: qemu-user-static)
EOF
    return 127
}

# ── аргументы ──────────────────────────────────────────────────────────────
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

TARGET="${1:-$SOFTWARE_DIR/build/qgst-goen220}"
if [[ $# -ge 1 ]]; then
    shift
fi
EXTRA_ARGS=("$@")

if [[ ! -e "$TARGET" ]]; then
    printf '[run_user] НЕТ ФАЙЛА: %s\n' "$TARGET" >&2
    exit 2
fi
if [[ ! -d "$SYSROOT" ]]; then
    printf '[run_user] НЕТ SYSROOT: %s (задайте SYSROOT=...)\n' "$SYSROOT" >&2
    exit 2
fi

QEMU_BIN="$(resolve_qemu)" || exit $?

RUN_DIR="${RUN_DIR:-$SCRIPT_DIR/.run/user}"
LOG_FILE="${QEMU_LOG:-$RUN_DIR/qgst-goen220.stderr.log}"
BIN_NAME="$(basename -- "$TARGET")"
TARGET_RUN="$TARGET"

# ── подготовка ран-дира ────────────────────────────────────────────────────
# Приложение читает config.ini и tracking.ini через applicationDirPath(),
# поэтому копируем бинарник и конфиги в один каталог. Симлинк НЕ подходит:
# /proc/self/exe в Linux резолвится до реального файла в Software/build/.
if [[ "${QEMU_NO_STAGE:-0}" != "1" ]]; then
    mkdir -p "$RUN_DIR/gst" "$RUN_DIR/registry" "$(dirname -- "$LOG_FILE")"
    cp -f -- "$TARGET" "$RUN_DIR/$BIN_NAME"
    chmod +x "$RUN_DIR/$BIN_NAME"
    TARGET_RUN="$RUN_DIR/$BIN_NAME"

    cfg_src="${CONFIG_INI:-$FAKE_HW_DIR/config.ini}"
    if [[ -f "$cfg_src" ]]; then
        cp -f -- "$cfg_src" "$RUN_DIR/config.ini"
    else
        printf '[run_user] ВНИМАНИЕ: нет config.ini (%s), используется конфиг из prebuild если есть\n' \
            "$cfg_src" >&2
        [[ -f "$SOFTWARE_DIR/prebuild/config.ini" ]] && \
            cp -f -- "$SOFTWARE_DIR/prebuild/config.ini" "$RUN_DIR/config.ini"
    fi

    trk_src="${TRACKING_INI:-$SOFTWARE_DIR/prebuild/gst/tracking.ini}"
    if [[ -f "$trk_src" ]]; then
        cp -f -- "$trk_src" "$RUN_DIR/tracking.ini"
    fi

    # Плагины проекта из Software/build/gst (libgoentrack, libfpsmonitor, ...).
    for so in "$SOFTWARE_DIR"/build/gst/*.so; do
        [[ -e "$so" ]] && cp -f -- "$so" "$RUN_DIR/gst/"
    done
fi

# ── окружение гостевого процесса ───────────────────────────────────────────
# -L и QEMU_LD_PREFIX задают путь поиска aarch64-загрузчика/библиотек.
# Это НЕ chroot: абсолютные пути хоста видны гостевому процессу как есть.
export QEMU_LD_PREFIX="$SYSROOT"

export LD_LIBRARY_PATH="$QT_STAGE/lib:$SYSROOT/usr/lib/aarch64-linux-gnu:$SYSROOT/usr/lib:$SYSROOT/lib:$RUN_DIR/gst${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# Модель трекерного .so: подменяем lib_trac_tmml_8_CL.so заглушкой из
# Software/tests/tracker_stub (реальный бэкенд требует OpenCL, недоступный в QEMU).
# Каталог должен содержать файл с именем lib_trac_tmml_8_CL.so и idempotent API.
if [[ -n "${TRACKER_STUB_DIR:-}" ]]; then
    export LD_LIBRARY_PATH="$TRACKER_STUB_DIR:$LD_LIBRARY_PATH"
fi
export QT_PLUGIN_PATH="$QT_STAGE/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
export QT_DEBUG_PLUGINS="${QT_DEBUG_PLUGINS:-0}"

export GST_PLUGIN_PATH="$RUN_DIR/gst:$SYSROOT/usr/lib/aarch64-linux-gnu/gstreamer-1.0:$SYSROOT/usr/lib/aarch64-linux-gnu/gstreamer1.0/gstreamer-1.0${GST_PLUGIN_PATH:+:$GST_PLUGIN_PATH}"
export GST_REGISTRY="${GST_REGISTRY:-$RUN_DIR/registry/gstreamer-1.0.registry}"

# Заглушки железа: подставные sudo/service/v4l2-ctl перехватываются через PATH.
# ВАЖНО: в коде используется sudo -n /usr/sbin/service isp-goen220 <action>,
# поэтому подставной sudo в PATH обязателен — подставной /usr/sbin/service
# без root в систему не кладётся. В принудительном fallback-режиме сервис
# restart не вызывается, но "stop" при старте пайплайна вызывается всегда.
if [[ "${USE_FAKE_HW:-0}" == "1" ]]; then
    if [[ ! -x "$FAKE_HW_DIR/shadow/bin/sudo" ]]; then
        printf '[run_user] USE_FAKE_HW=1, но заглушки не подготовлены. Сначала: %s/fake_hw/prepare.sh\n' \
            "$SCRIPT_DIR" >&2
        exit 2
    fi
    export PATH="$FAKE_HW_DIR/shadow/bin:$PATH"
    export FAKE_HW_DIR FAKE_HW_LOG="${FAKE_HW_LOG:-$FAKE_HW_DIR/shadow/calls.log}"
fi

CMD=("$QEMU_BIN" -L "$SYSROOT" "$TARGET_RUN" "${EXTRA_ARGS[@]}")
if [[ "${RUN_TIMEOUT:-0}" =~ ^[0-9]+$ ]] && (( RUN_TIMEOUT > 0 )); then
    CMD=(timeout --signal=INT --kill-after=5s "${RUN_TIMEOUT}" "${CMD[@]}")
fi

printf '[run_user] qemu : %s\n' "$QEMU_BIN" >&2
printf '[run_user] ld   : %s\n' "$SYSROOT" >&2
printf '[run_user] exe  : %s\n' "$TARGET_RUN" >&2
printf '[run_user] log  : %s (stderr)\n' "$LOG_FILE" >&2

mkdir -p "$(dirname -- "$LOG_FILE")"
: > "$LOG_FILE"

# stdout оставляем в терминале; stderr дублируем в лог для smoke_expect.sh.
"${CMD[@]}" 2> >(tee -a "$LOG_FILE" >&2)
RC=$?

printf '[run_user] exit=%d; проверить лог: %s/smoke_expect.sh %s\n' \
    "$RC" "$SCRIPT_DIR" "$LOG_FILE" >&2
exit "$RC"
