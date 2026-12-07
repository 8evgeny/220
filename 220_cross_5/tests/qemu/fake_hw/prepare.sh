#!/usr/bin/env bash
# Подготовка заглушек железа для QEMU-моделирования.
#
# НЕ требует root, НЕ пишет в /dev, НЕ устанавливает пакеты.
# Создаёт только файлы внутри fake_hw/shadow/:
#   shadow/bin/{sudo,service,v4l2-ctl}  — копии скриптов из fake_hw/bin/
#   shadow/dev/{video0,video11,video31} — обычные ФАЙлы-заглушки (НЕ device nodes!)
#   shadow/env.sh                        — экспорт PATH/переменных
#
# Реальные /dev/video0 и /dev/video11 НЕ создаются: код всё равно работает с
# абсолютными путями /dev/... (в qemu-user это пути хоста), а в принудительном
# fallback-режиме (fake_hw/config.ini) камеры не открываются вообще.
# Файлы в shadow/dev — только наглядный маркер «здесь должна быть камера».

set -euo pipefail

FAKE_HW_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SHADOW_DIR="$FAKE_HW_DIR/shadow"
SHADOW_BIN="$SHADOW_DIR/bin"
SHADOW_DEV="$SHADOW_DIR/dev"
CALLS_LOG="$SHADOW_DIR/calls.log"

mkdir -p "$SHADOW_BIN" "$SHADOW_DEV"

# Копируем перехватчики в один self-contained каталог: run_user.sh добавляет
# именно shadow/bin в начало PATH.
for f in sudo service v4l2-ctl; do
    if [[ ! -f "$FAKE_HW_DIR/bin/$f" ]]; then
        printf '[prepare] НЕТ ИСТОЧНИКА: %s/bin/%s\n' "$FAKE_HW_DIR" "$f" >&2
        exit 2
    fi
    cp -f -- "$FAKE_HW_DIR/bin/$f" "$SHADOW_BIN/$f"
    chmod +x "$SHADOW_BIN/$f"
done

# Обычные файлы-заглушки (НЕ mknod, НЕ root).
: > "$SHADOW_DEV/video0"
: > "$SHADOW_DEV/video11"
: > "$SHADOW_DEV/video31"
: > "$CALLS_LOG"

cat > "$SHADOW_DIR/env.sh" <<EOF
# Сгенерировано fake_hw/prepare.sh — можно source'нуть вручную:
#   source $SHADOW_DIR/env.sh
export FAKE_HW_DIR="$FAKE_HW_DIR"
export FAKE_HW_DEV="$SHADOW_DEV"
export FAKE_HW_LOG="$CALLS_LOG"
export PATH="$SHADOW_BIN:\$PATH"
EOF

printf '[prepare] каталог заглушек: %s\n' "$SHADOW_DIR" >&2
printf '[prepare] перехватываемые команды: sudo, service, v4l2-ctl\n' >&2
printf '[prepare] pseudo-dev: %s/video0, /video11, /video31 (обычные файлы, не device nodes)\n' \
    "$SHADOW_DEV" >&2
printf '[prepare] journal вызовов: %s\n' "$CALLS_LOG" >&2
printf '[prepare] теперь: USE_FAKE_HW=1 %s/../run_user.sh\n' "$FAKE_HW_DIR" >&2
