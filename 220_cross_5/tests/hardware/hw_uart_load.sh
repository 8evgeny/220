#!/usr/bin/env bash
# hw_uart_load.sh — оценка загрузки UART ГСП по логу демона с включённым
# GyroPlatform.Trace_Speed_Cmd=true (HW-08).
#
# Считает частоту маркеров [PLATFORM] setControlSpeed / onTrackerSpeed /
# updateTrackerObject, оценивает трафик по протоколу:
#   17 байт  — команда скорости (одна на вызов m_pHost->setControlSpeed),
#    9 байт  — запрос статуса,
#   56 байт  — ответ на запрос статуса (1:1 запросу),
#   115200 8N1 = 11520 байт/с полезной пропускной способности.
# Печатает оценочную загрузку в % и предупреждение при превышении порога.
#
# ВАЖНО: маркеры onTrackerSpeed и PID->host setControlSpeed — диагностические
# «близнецы» той же команды скорости и в байты НЕ складываются.
# В расчёт берутся строки '[PLATFORM] setControlSpeed' (не PID->host);
# если их нет — fallback на onTrackerSpeed с WARN.
#
# Переменные окружения:
#   JOURNAL_UNITS="qgst-goen220"  unit'ы journalctl (через пробел)
#   LOG_FILE=/path/to/log         готовый лог вместо journalctl (режим разбора)
#   COLLECT_SECONDS=20            окно journalctl --since (при live-сборе)
#   LOG_LINES=5000                fallback: journalctl -n без --since
#   STATUS_PERIOD_MS=10           период опроса статуса ГСП в мс (10 мс = 100 Гц,
#                                 именно так ставит main_app.cpp в режиме слежения)
#   WARN_PERCENT=30               порог предупреждения
#   FAIL_ON_HIGH=1                вернуть 1 при загрузке > порога (по умолчанию 0)
#   OUT_DIR=/tmp/hw_uart_load     артефакты
#
# Код возврата: 0 — отчёт получен (в т.ч. при WARN), 1 — нет лога / высокий порог при FAIL_ON_HIGH.

export LC_ALL=C

msg() { printf '%s\n' "$*"; }
have() { command -v "$1" >/dev/null 2>&1; }

# journalctl в пустом журнале пишет "-- No entries --" — это НЕ лог.
log_nonempty() {
    local f="$1"
    [ -s "$f" ] || return 1
    if have grep; then
        grep -qvE '^[[:space:]]*$|^-- No entries --$' "$f" >/dev/null 2>&1
        return $?
    fi
    return 0
}

DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
JOURNAL_UNITS="${JOURNAL_UNITS:-$DAEMON_SERVICE}"
LOG_FILE="${LOG_FILE:-}"
COLLECT_SECONDS="${COLLECT_SECONDS:-20}"
LOG_LINES="${LOG_LINES:-5000}"
STATUS_PERIOD_MS="${STATUS_PERIOD_MS:-10}"
WARN_PERCENT="${WARN_PERCENT:-30}"
FAIL_ON_HIGH="${FAIL_ON_HIGH:-0}"
SPEED_BYTES="${SPEED_BYTES:-17}"
STATUS_REQ_BYTES="${STATUS_REQ_BYTES:-9}"
STATUS_RESP_BYTES="${STATUS_RESP_BYTES:-56}"
UART_BYTES_PER_SEC="${UART_BYTES_PER_SEC:-11520}"
OUT_DIR="${OUT_DIR:-/tmp/hw_uart_load}"

PASS_CNT=0; FAIL_CNT=0; WARN_CNT=0
TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
mkdir -p "$OUT_DIR" 2>/dev/null
RAW="$OUT_DIR/uart_log_${TS}.log"
REPORT="$OUT_DIR/uart_load_report_${TS}.txt"
: > "$REPORT" 2>/dev/null

report() {
    msg "$*"
    printf '%s\n' "$*" >> "$REPORT" 2>/dev/null
}
pass() { PASS_CNT=$((PASS_CNT + 1)); report "[PASS] $*"; }
warn() { WARN_CNT=$((WARN_CNT + 1)); report "[WARN] $*"; }
fail() { FAIL_CNT=$((FAIL_CNT + 1)); report "[FAIL] $*"; }

case "$COLLECT_SECONDS" in ''|*[!0-9]*) COLLECT_SECONDS=20 ;; esac
case "$LOG_LINES" in ''|*[!0-9]*) LOG_LINES=5000 ;; esac
case "$STATUS_PERIOD_MS" in ''|*[!0-9]*) STATUS_PERIOD_MS=10 ;; esac
case "$WARN_PERCENT" in ''|*[!0-9]*) WARN_PERCENT=30 ;; esac
[ "$STATUS_PERIOD_MS" -le 0 ] && STATUS_PERIOD_MS=10

# ---------------------------------------------------------------------------
report "=== Сбор лога ==="
report "JOURNAL_UNITS: $JOURNAL_UNITS | LOG_FILE: ${LOG_FILE:-<не задан>}"
START="$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)"

if [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
    if have tail; then tail -n "$LOG_LINES" "$LOG_FILE" > "$RAW" 2>/dev/null
    else cat "$LOG_FILE" > "$RAW" 2>/dev/null; fi
    log_nonempty "$RAW" && pass "LOG_FILE: прочитан $LOG_FILE ($(wc -l < "$RAW" 2>/dev/null) строк)"
elif have journalctl; then
    : > "$RAW" 2>/dev/null
    if [ "$COLLECT_SECONDS" -gt 0 ]; then
        jargs=""
        for u in $JOURNAL_UNITS; do jargs="$jargs -u $u"; done
        # shellcheck disable=SC2086
        journalctl --no-pager -o short-iso $jargs --since "$START" > "$RAW" 2>/dev/null
        log_nonempty "$RAW" || sleep "$COLLECT_SECONDS"
    fi
    if ! log_nonempty "$RAW"; then
        jargs=""
        for u in $JOURNAL_UNITS; do jargs="$jargs -u $u"; done
        # shellcheck disable=SC2086
        journalctl --no-pager -n "$LOG_LINES" $jargs > "$RAW" 2>/dev/null
    fi
    log_nonempty "$RAW" && pass "journalctl: $(wc -l < "$RAW" 2>/dev/null) строк -> $RAW"
else
    warn "journalctl недоступен и LOG_FILE не задан"
fi

if ! log_nonempty "$RAW"; then
    fail "нет лога для анализа (задайте LOG_FILE или проверьте journalctl/JOURNAL_UNITS)"
    report "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi

if ! grep -q -- '\[PLATFORM\]' "$RAW" 2>/dev/null; then
    warn "в логе нет меток [PLATFORM] — проверьте GyroPlatform.Trace_Speed_Cmd=true"
fi
if grep -q -- 'signal: -100' "$RAW" 2>/dev/null; then
    warn "в логе есть 'signal: -100' (аварийный выход демона)"
fi

# ---------------------------------------------------------------------------
report ""
report "=== Разбор меток и оценка трафика ==="
awk \
    -v window="$COLLECT_SECONDS" \
    -v spd_bytes="$SPEED_BYTES" \
    -v req_bytes="$STATUS_REQ_BYTES" \
    -v resp_bytes="$STATUS_RESP_BYTES" \
    -v uart_bps="$UART_BYTES_PER_SEC" \
    -v status_ms="$STATUS_PERIOD_MS" \
    -v warn_pct="$WARN_PERCENT" \
    '
    BEGIN { first = -1; prev = -1; last = -1; nObj = 0; nTrack = 0; nPid = 0; nSpeed = 0 }
    function tosec(s,   t,a,b) {
        # В логах, записанных под ru_RU, дробная часть отделяется запятой.
        if (match(s, /[0-9][0-9]:[0-9][0-9]:[0-9][0-9][.,][0-9]+/)) {
            t = substr(s, RSTART, RLENGTH); split(t, a, ":"); split(a[3], b, "[.,]")
            return a[1]*3600 + a[2]*60 + b[1] + ("0." b[2])
        }
        if (match(s, /[0-9][0-9]:[0-9][0-9]:[0-9][0-9]/)) {
            t = substr(s, RSTART, RLENGTH); split(t, a, ":")
            return a[1]*3600 + a[2]*60 + a[3]
        }
        return -1
    }
    /\[PLATFORM\]/ {
        t = tosec($0)
        if (t >= 0) {
            if (prev >= 0 && t + 43200 < prev) t += 86400
            if (first < 0) first = t
            last = t; prev = t
        }
        if (index($0, "updateTrackerObject")) {
            nObj++
        } else if (index($0, "onTrackerSpeed")) {
            nTrack++
        } else if (index($0, "PID->host setControlSpeed")) {
            nPid++
        } else if (index($0, "setControlSpeed")) {
            nSpeed++
        }
    }
    END {
        span = (first >= 0 && last >= first) ? (last - first) : window
        if (span <= 0) span = window
        if (span <= 0) span = 1
        cmdSrc = "setControlSpeed"
        nCmd = nSpeed
        if (nCmd == 0 && nTrack > 0) { nCmd = nTrack; cmdSrc = "onTrackerSpeed (fallback)" }

        cmdRate = nCmd / span
        statusRate = (status_ms > 0 ? 1000.0 / status_ms : 0)
        bCmd = cmdRate * spd_bytes
        bStatus = statusRate * (req_bytes + resp_bytes)
        total = bCmd + bStatus
        pct = (uart_bps > 0 ? total / uart_bps * 100.0 : 0)

        printf "Окно анализа: %.3f с (источник: %s)\n", span, (first >= 0 ? "метки лога" : "COLLECT_SECONDS")
        printf "Маркеров [PLATFORM]: %d\n", nObj + nTrack + nPid + nSpeed
        printf "  updateTrackerObject:      %4d (%.2f /с)\n", nObj, nObj/span
        printf "  onTrackerSpeed:           %4d (%.2f /с)\n", nTrack, nTrack/span
        printf "  PID->host setControlSpeed:%4d (%.2f /с) [дубликат, не в трафике]\n", nPid, nPid/span
        printf "  setControlSpeed:          %4d (%.2f /с)\n", nSpeed, nSpeed/span
        printf "Команд скорости в UART: %.2f /с (источник: %s)\n", cmdRate, cmdSrc
        printf "Опрос статуса: %.2f /с (период %d мс)\n", statusRate, status_ms
        printf "Байты/с: команды %.1f (%.0f Б × %.2f/с) + статус %.1f ((%.0f+%.0f) Б × %.2f/с) = %.1f\n", \
               bCmd, spd_bytes, cmdRate, bStatus, req_bytes, resp_bytes, statusRate, total
        printf "Пропускная способность UART: %.0f Б/с (115200 8N1)\n", uart_bps
        printf "LOAD_PCT=%.2f\n", pct
        printf "ЗАГРУЗКА UART ГСП: %.2f %% от %.0f Б/с\n", pct, uart_bps
        if (pct > warn_pct)
            printf "ПРЕДУПРЕЖДЕНИЕ: загрузка > %.0f %% — линия перегружена, увеличьте STATUS_PERIOD_MS/таймаут или снизьте частоту команд\n", warn_pct
        else
            printf "Загрузка в норме (порог %.0f %%)\n", warn_pct
    }
    ' "$RAW" > "$REPORT.append" 2>/dev/null

msg ""
cat "$REPORT.append" 2>/dev/null
cat "$REPORT.append" >> "$REPORT" 2>/dev/null
rm -f "$REPORT.append" 2>/dev/null

PCT_LINE="$(grep '^LOAD_PCT=' "$REPORT" 2>/dev/null | tail -n 1)"
PCT="${PCT_LINE#LOAD_PCT=}"
case "$PCT" in ''|*[!0-9.]*) PCT=0 ;; esac

HIGH=0
if [ "$PCT" != "0" ]; then
    awk -v p="$PCT" -v w="$WARN_PERCENT" 'BEGIN { exit !(p > w) }' && HIGH=1
fi
if [ "$HIGH" -eq 1 ]; then
    warn "загрузка UART ${PCT}% > порога ${WARN_PERCENT}%"
else
    pass "загрузка UART ${PCT}% <= порога ${WARN_PERCENT}%"
fi

msg ""
msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"
msg "Артефакты: $OUT_DIR (отчёт: $REPORT, сырой лог: $RAW)"
if [ "$FAIL_CNT" -gt 0 ]; then
    msg "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi
if [ "$HIGH" -eq 1 ] && [ "$FAIL_ON_HIGH" = "1" ]; then
    msg "РЕЗУЛЬТАТ: FAIL (FAIL_ON_HIGH=1)"
    exit 1
fi
msg "РЕЗУЛЬТАТ: OK"
exit 0
