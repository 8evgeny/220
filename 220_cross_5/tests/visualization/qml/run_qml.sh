#!/usr/bin/env bash
# Запуск QML-визуализатора через qml-раннер Qt 6.10.3.
# По умолчанию — headless (offscreen + software), как требуется для проверки.
# Переопределить можно переменными окружения, например:
#   QT_QPA_PLATFORM=xcb ./run_qml.sh     # реальное окно на X11
set -euo pipefail

QTDIR="/CADs/Qt/6.10.3/gcc_64"
QML_RUNNER="$QTDIR/bin/qml"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [[ ! -x "$QML_RUNNER" ]]; then
    echo "Не найден qml-раннер: $QML_RUNNER" >&2
    exit 1
fi

# Разрешить XMLHttpRequest читать локальные JSON-файлы (Qt 6 отключает это по умолчанию).
export QML_XHR_ALLOW_FILE_READ=1
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
export QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-software}"

cd "$SCRIPT_DIR"
exec "$QML_RUNNER" main.qml "$@"
