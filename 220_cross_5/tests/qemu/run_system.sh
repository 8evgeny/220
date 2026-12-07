#!/usr/bin/env bash
# ШАБЛОН запуска qemu-system-aarch64 -M virt (полная VM aarch64).
#
# ВАЖНО: модели RK3588 в mainline QEMU НЕТ. Это virt + минимальный rootfs
# + заглушки железа, а не эмуляция SoC. См. README.md.
#
# Ничего не устанавливает и не скачивает. При отсутствии qemu-system-aarch64
# печатает внятное сообщение и выходит с кодом 127.
#
# Пример:
#   KERNEL=/path/to/Image INITRD=/path/to/initrd ROOTFS=/path/to/rootfs.ext4 \
#   SHARE_DIR=$(pwd) MEM=2048 SMP=2 ./run_system.sh
#
# Переменные: QEMU_SYSTEM/QEMU, KERNEL, INITRD, ROOTFS, SHARE_DIR, MACHINE,
# CPU, MEM, SMP, SERIAL, MONITOR, KERNEL_CMDLINE, BIOS.

set -uo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

MACHINE="${MACHINE:-virt}"
CPU="${CPU:-cortex-a57}"     # для -M virt; альтернатива: -cpu max
MEM="${MEM:-2048}"
SMP="${SMP:-2}"
SERIAL="${SERIAL:-stdio}"    # stdio | pty | none
KERNEL="${KERNEL:-}"
INITRD="${INITRD:-}"
ROOTFS="${ROOTFS:-}"         # образ ext4 (подключается как virtio-blk /dev/vda)
SHARE_DIR="${SHARE_DIR:-$SCRIPT_DIR}"  # экспортируется в гостя через 9p (mount_tag=work)
MONITOR="${MONITOR:-}"
KERNEL_CMDLINE="${KERNEL_CMDLINE:-}"
BIOS="${BIOS:-}"

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    sed -n '2,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 0
fi

# ── поиск qemu-system (только проверка) ────────────────────────────────────
resolve_qemu() {
    local candidate
    if [[ -n "${QEMU_SYSTEM:-${QEMU:-}}" ]]; then
        candidate="${QEMU_SYSTEM:-$QEMU}"
        if command -v "$candidate" >/dev/null 2>&1; then
            command -v "$candidate"
            return 0
        fi
        if [[ -x "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
        printf '[run_system] QEMU NOT FOUND: QEMU_SYSTEM=%s недоступен\n' "$candidate" >&2
        return 127
    fi
    for candidate in qemu-system-aarch64 qemu-system-aarch64-static; do
        if command -v "$candidate" >/dev/null 2>&1; then
            command -v "$candidate"
            return 0
        fi
    done
    cat >&2 <<'EOF'
[run_system] QEMU NOT FOUND: не найден qemu-system-aarch64.

QEMU ставится отдельно (в фоне); этот скрипт его не устанавливает.
После установки: command -v qemu-system-aarch64
Или явно:        QEMU_SYSTEM=/path/to/qemu-system-aarch64 ./run_system.sh

(типичный пакет в Ubuntu/Debian: qemu-system-arm)
EOF
    return 127
}

QEMU_BIN="$(resolve_qemu)" || exit $?

# ── обязательные параметры VM ──────────────────────────────────────────────
if [[ -z "$KERNEL" || ! -f "$KERNEL" ]]; then
    cat >&2 <<EOF
[run_system] НЕТ ЯДРА: KERNEL=$KERNEL

qemu-system не может загрузиться без aarch64-ядра. Укажите, например:
  KERNEL=/path/to/Image INITRD=/path/to/initrd.img ROOTFS=/path/to/rootfs.ext4 \\
    $(basename "${BASH_SOURCE[0]}")

Источник ядра/rootfs — отдельная сборка (Buildroot arm64, Debian arm64 и т.п.).
DTB из sysroot (linux-image-rockchip-6.1, rk3588s-khadas-edge2.dtb) относится
к РЕАЛЬНОМУ железу и для -M virt не используется.
EOF
    exit 2
fi
if [[ -z "$INITRD" || ! -f "$INITRD" ]]; then
    printf '[run_system] НЕТ INITRD: INITRD=%s (если не нужен — соберите ядро с встроенными драйверами и задайте INITRD=/dev/null)\n' \
        "$INITRD" >&2
    exit 2
fi

QEMU_OPTS=(
    -M "$MACHINE"
    -cpu "$CPU"
    -m "$MEM"
    -smp "$SMP"
    -kernel "$KERNEL"
    -initrd "$INITRD"
)

APPEND="console=ttyAMA0,115200 earlycon"
if [[ -n "$ROOTFS" ]]; then
    if [[ ! -f "$ROOTFS" ]]; then
        printf '[run_system] НЕТ ROOTFS: %s (ожидается образ ext4)\n' "$ROOTFS" >&2
        exit 2
    fi
    QEMU_OPTS+=(
        -drive "file=$ROOTFS,if=none,id=rootfs,format=raw"
        -device "virtio-blk-device,drive=rootfs"
    )
    APPEND="$APPEND root=/dev/vda rw"
elif [[ -z "$KERNEL_CMDLINE" ]]; then
    printf '[run_system] ВНИМАНИЕ: ROOTFS не задан — ядро должно получить root= через KERNEL_CMDLINE (например root=/dev/root)\n' >&2
fi
if [[ -n "$KERNEL_CMDLINE" ]]; then
    APPEND="$APPEND $KERNEL_CMDLINE"
fi
QEMU_OPTS+=(-append "$APPEND")

# ── serial console ─────────────────────────────────────────────────────────
case "$SERIAL" in
    stdio)
        QEMU_OPTS+=(-nographic -serial mon:stdio)
        ;;
    pty)
        QEMU_OPTS+=(-display none -serial pty)
        printf '[run_system] serial выведен в pty (имя напечатает QEMU); монитор: -monitor %s\n' \
            "${MONITOR:-tcp:127.0.0.1:4444,server,nowait}" >&2
        ;;
    none)
        QEMU_OPTS+=(-nographic -serial none)
        ;;
    *)
        printf '[run_system] неизвестный SERIAL=%s (ожидается stdio|pty|none)\n' "$SERIAL" >&2
        exit 2
        ;;
esac
if [[ -n "$MONITOR" ]]; then
    QEMU_OPTS+=(-monitor "$MONITOR")
elif [[ "$SERIAL" == "pty" ]]; then
    QEMU_OPTS+=(-monitor "tcp:127.0.0.1:4444,server,nowait")
fi
if [[ -n "$BIOS" ]]; then
    QEMU_OPTS+=(-bios "$BIOS")
fi

# ── user-mode сеть + 9p расшаривание этого каталога ───────────────────────
QEMU_OPTS+=(
    -netdev "user,id=net0,hostfwd=tcp::2222-:22"
    -device "virtio-net-device,netdev=net0"
)
if [[ -d "$SHARE_DIR" ]]; then
    QEMU_OPTS+=(
        -fsdev "local,id=work,path=$SHARE_DIR,security_model=none"
        -device "virtio-9p-device,fsdev=work,mount_tag=work"
    )
fi

printf '[run_system] qemu   : %s\n' "$QEMU_BIN" >&2
printf '[run_system] machine: %s / cpu=%s / mem=%sM / smp=%s\n' "$MACHINE" "$CPU" "$MEM" "$SMP" >&2
printf '[run_system] kernel : %s\n' "$KERNEL" >&2
printf '[run_system] append : %s\n' "$APPEND" >&2
printf '[run_system] share  : %s → 9p mount_tag=work\n' "$SHARE_DIR" >&2
printf '[run_system] В госте: mount -t 9p -o trans=virtio work /work\n' >&2
printf '[run_system] ВНИМАНИЕ: -M virt НЕ эмулирует RK3588 (ISP/MPP/UART/GPIO отсутствуют)\n' >&2

exec "$QEMU_BIN" "${QEMU_OPTS[@]}"
