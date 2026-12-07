#!/usr/bin/env bash
# Проверка stderr-лога qgst-goen220 на ключевые маркеры корректного старта.
#
#   ./smoke_expect.sh [ЛОГ ...]        # по умолчанию $QEMU_LOG или .run/user/...stderr.log
#   SMOKE_REQUIRE_WATCHDOG_MARKER=1 ./smoke_expect.sh   # требовать маркер IGNORED
#
# Возвращает 0 при успешном smoke-тесте, 1 при обнаружении проблем.
# Логи Qt (qDebug/qWarning) и GStreamer (g_printerr) идут в STDERR —
# run_user.sh уже сохраняет их в лог-файл.

set -uo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_LOG="${QEMU_LOG:-$SCRIPT_DIR/.run/user/qgst-goen220.stderr.log}"

LOGS=("$@")
if (( ${#LOGS[@]} == 0 )); then
    LOGS=("$DEFAULT_LOG")
fi

for f in "${LOGS[@]}"; do
    if [[ ! -r "$f" ]]; then
        printf '[smoke] НЕТ ДОСТУПА К ЛОГУ: %s\n' "$f" >&2
        printf '[smoke] запустите сначала: USE_FAKE_HW=1 %s/run_user.sh\n' "$SCRIPT_DIR" >&2
        exit 1
    fi
done

FAIL=0

# Найти хотя бы одно совпадение; $1 — имя проверки, $2 — regexp.
check_any() {
    local name="$1" pattern="$2" out
    if out="$(grep -nHE -m1 -- "$pattern" "${LOGS[@]}" 2>/dev/null)"; then
        printf 'PASS  %-34s %s\n' "$name" "$out"
        return 0
    fi
    printf 'FAIL  %-34s нет совпадения: %s\n' "$name" "$pattern"
    FAIL=1
    return 1
}

# Убедиться, что совпадений НЕТ.
check_absent() {
    local name="$1" pattern="$2" out
    if out="$(grep -nHE -m1 -- "$pattern" "${LOGS[@]}" 2>/dev/null)"; then
        printf 'FAIL  %-34s найдено: %s\n' "$name" "$out"
        FAIL=1
        return 1
    fi
    printf 'PASS  %-34s совпадений нет\n' "$name"
    return 0
}

printf '[smoke] логи: %s\n' "${LOGS[*]}"
printf '[smoke] проверка маркеров корректного старта\n'

# 1) Синтетический режим: обе камеры недоступны → videotestsrc.
#    В исходнике строка "[MPEG-TS] No cameras → videotestsrc fallback";
#    ищем подстроку без Unicode-стрелки.
check_any "videotestsrc fallback" 'videotestsrc fallback'

# 2) Готовность видеотракта. sig_STREAM_RDY в исходниках НЕ логируется,
#    поэтому принимаем равнозначные маркеры готовности пайплайна.
READY_RE='sig_STREAM_RDY|\[Transport\] Pipeline started|MPEG-TS: .*TV:Y\(test\)|GST PIPE STARTED'
check_any "stream ready (STREAM_RDY)" "$READY_RE"

# 3) Watchdog таймаута инициализации: марка IGNORED = не сбой.
#    Маркер присутствует только если таймер реально сработал; при быстром
#    старте его может не быть — тогда достаточно п.2 и отсутствия -100.
if grep -qHE 'video_init timeout IGNORED' "${LOGS[@]}" 2>/dev/null; then
    printf 'PASS  %-34s watchdog сработал, но проигнорирован\n' 'video_init timeout IGNORED'
elif [[ "${SMOKE_REQUIRE_WATCHDOG_MARKER:-0}" == "1" ]]; then
    printf 'FAIL  %-34s маркер отсутствует (SMOKE_REQUIRE_WATCHDOG_MARKER=1)\n' \
        'video_init timeout IGNORED'
    FAIL=1
else
    printf 'NOTE  %-34s маркера нет (таймер не сработал при быстром старте — норма)\n' \
        'video_init timeout IGNORED'
fi

# 4) Запрещённые маркеры: служебный сигнал -100 = watchdog всё-таки убил процесс.
#    SIGTERM/SIGINT (15/2) при корректном завершении — допустимы, их не трогаем.
check_absent "нет termination signal -100" 'Handling termination event, signal:[[:space:]]*-100'

# 5) Дополнительные однозначные признаки провала старта.
check_absent "нет Pipeline parse error" 'Pipeline parse error'
check_absent "нет FATAL ERROR" 'FATAL ERROR:'

if (( FAIL == 0 )); then
    printf '[smoke] SMOKE: PASS\n'
    exit 0
fi
printf '[smoke] SMOKE: FAIL — см. FAIL-строки выше\n'
exit 1
