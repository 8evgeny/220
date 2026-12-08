#!/usr/bin/env bash
# hw_tracking_probe.sh — HR-25: дедупликация / счётчик кадров трекера.
#
# Считает частоту метки трекера [PLATFORM] updateTrackerObject (прокси числа
# обработанных кадров) по меткам времени лога, сравнивает её с ожидаемой
# частотой кадров камеры (CAMERA_FPS, по умолчанию 60) и выдаёт VERDICT:
#   processing/camera <= 1.05  -> PASS
#   1.05 < ratio <= 2.0        -> WARN
#   ratio > 2.0                -> FAIL  (признак дублирования кадров)
#
# Дополнительно печатает частоту [PLATFORM] onTrackerSpeed (это ЧАСТОТА КОМАНД
# 50/100 Гц, а не кадры — в ratio НЕ входит) и сумму [Bridge] drop= из лога.
#
# По умолчанию, как и measure_latency.sh: бэкап config.ini, включение
# GyroPlatform.Trace_Speed_Cmd=true, перезапуск демона, сбор лога и
# ВОССТАНОВЛЕНИЕ конфига/демона через trap EXIT.
#
# Переменные окружения / аргументы:
#   CAMERA_FPS=25|60        ожидаемая частота камеры (по умолчанию 60)
#   COLLECT_SECONDS=20      окно сбора
#   SETTLE_SECONDS=5        выдержка после старта демона
#   DAEMON_SERVICE=qgst-goen220
#   CONFIG_FILE=...         явный путь к config.ini (иначе поиск по списку)
#   LOG_FILE=...            готовый лог (имеет приоритет над journalctl;
#                           нужен для --collect-only / --dry-run на хосте)
#   OUT_DIR=/tmp/hw_tracking_probe  артефакты
#   NO_RESTART=1            не трогать демон (только записать конфиг)
#   DRY_RUN=1 / --dry-run   сухой прогон на подставном LOG_FILE: конфиг и демон
#                           не трогаются, анализируется готовый лог
#   --collect-only          собрать лог, не меняя конфиг и демон
#
# Код возврата: 0 — отчёт получен; 1 — критическая ошибка; 2 — нет меток
# трекера в логе. VERDICT FAIL фиксируется в отчёте (как и в measure_latency.sh).

export LC_ALL=C

CAMERA_FPS="${CAMERA_FPS:-60}"
COLLECT_SECONDS="${COLLECT_SECONDS:-20}"
SETTLE_SECONDS="${SETTLE_SECONDS:-5}"
DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
CONFIG_FILE="${CONFIG_FILE:-}"
LOG_FILE="${LOG_FILE:-}"
OUT_DIR="${OUT_DIR:-/tmp/hw_tracking_probe}"
NO_RESTART="${NO_RESTART:-0}"
DRY_RUN="${DRY_RUN:-0}"
COLLECT_ONLY=0

for _arg in "$@"; do
    case "$_arg" in
        --collect-only) COLLECT_ONLY=1 ;;
        --dry-run)      DRY_RUN=1 ;;
        -h|--help)
            printf '%s\n' \
                "Использование: $0 [--collect-only|--dry-run]" \
                "  --collect-only  собрать лог, не трогая конфиг и демон" \
                "  --dry-run       проанализировать готовый LOG_FILE (сухой прогон)" \
                "  CAMERA_FPS=25|60 LOG_FILE=/path/to/log OUT_DIR=/tmp/hw_tracking_probe"
            exit 0
            ;;
        *) printf '[WARN] неизвестный аргумент %s (игнорирую)\n' "$_arg" ;;
    esac
done
[ "$DRY_RUN" = "1" ] && COLLECT_ONLY=1

TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
PASS_CNT=0; WARN_CNT=0; FAIL_CNT=0
BACKUP=""
PATCHED=0
RAW="$OUT_DIR/tracking_${TS}.log"
FILTER="$OUT_DIR/tracking_lines_${TS}.log"
REPORT="$OUT_DIR/tracking_report_${TS}.txt"
mkdir -p "$OUT_DIR" 2>/dev/null

have() { command -v "$1" >/dev/null 2>&1; }
msg() { printf '%s\n' "$*"; }
pass() { PASS_CNT=$((PASS_CNT + 1)); msg "[PASS] $*"; }
warn() { WARN_CNT=$((WARN_CNT + 1)); msg "[WARN] $*"; }
fail() { FAIL_CNT=$((FAIL_CNT + 1)); msg "[FAIL] $*"; }

run_priv() {
    if [ "$(id -u 2>/dev/null)" = "0" ]; then "$@"; return; fi
    if have sudo && sudo -n true >/dev/null 2>&1; then sudo -n "$@"; return; fi
    warn "sudo -n недоступен — выполняю '$*' от текущего пользователя"
    "$@"
}

svc_cmd() {
    local action="$1"
    if have systemctl; then run_priv systemctl "$action" "$DAEMON_SERVICE" 2>/dev/null; return $?; fi
    if [ -x /usr/sbin/service ]; then run_priv /usr/sbin/service "$DAEMON_SERVICE" "$action" 2>/dev/null; return $?; fi
    warn "нет systemctl/service — управление демоном вручную: $action $DAEMON_SERVICE"
    return 1
}

find_config() {
    local c
    [ -n "$CONFIG_FILE" ] && [ -f "$CONFIG_FILE" ] && return 0
    for c in \
        /home/khadas/qt_projects/qgst-goen220/config.ini \
        /home/khadas/qgst-goen220/config.ini \
        /opt/goen220/config.ini \
        "$PWD/config.ini" \
        ./config.ini
    do
        if [ -f "$c" ]; then CONFIG_FILE="$c"; return 0; fi
    done
    return 1
}

set_trace() {
    local value="$1" file="$CONFIG_FILE" tmp
    [ -f "$file" ] || return 1
    tmp="${file}.tmp.$$"
    awk -v v="$value" '
        BEGIN { done = 0 }
        /^[[:space:]]*GyroPlatform[.]Trace_Speed_Cmd[[:space:]]*=/ && !done {
            print "GyroPlatform.Trace_Speed_Cmd=" v; done = 1; next
        }
        { print }
        END { if (!done) print "GyroPlatform.Trace_Speed_Cmd=" v }
    ' "$file" > "$tmp" 2>/dev/null || { rm -f "$tmp"; return 1; }
    cat "$tmp" > "$file" 2>/dev/null || { rm -f "$tmp"; return 1; }
    rm -f "$tmp"
    return 0
}

cleanup() {
    trap - EXIT INT TERM
    if [ "$PATCHED" -eq 1 ]; then
        msg ""
        msg "--- Восстановление конфигурации ---"
        if [ "$NO_RESTART" != "1" ] && [ "$COLLECT_ONLY" -eq 0 ]; then
            svc_cmd stop >/dev/null 2>&1 || warn "не удалось остановить демона перед восстановлением конфига"
            sleep 1
        fi
        if [ -n "$BACKUP" ] && [ -f "$BACKUP" ]; then
            if cat "$BACKUP" > "$CONFIG_FILE" 2>/dev/null; then
                pass "конфиг восстановлен из $BACKUP"
            else
                fail "НЕ удалось восстановить конфиг из $BACKUP (см. бэкап вручную)"
            fi
        fi
        if [ "$NO_RESTART" != "1" ] && [ "$COLLECT_ONLY" -eq 0 ]; then
            if svc_cmd start >/dev/null 2>&1; then
                pass "демон $DAEMON_SERVICE перезапущен с исходным конфигом"
            else
                fail "НЕ удалось перезапустить демон $DAEMON_SERVICE — сделайте это вручную"
            fi
        else
            warn "NO_RESTART=1: демон НЕ перезапущен — перезапустите вручную"
        fi
    fi
}
trap cleanup EXIT INT TERM

clean_log() {
    local f="$1" tmp
    [ -s "$f" ] || return 0
    tmp="${f}.clean.$$"
    if have grep; then
        grep -vE '^[[:space:]]*$|^-- No entries --$' "$f" > "$tmp" 2>/dev/null
        cat "$tmp" > "$f" 2>/dev/null
        rm -f "$tmp" 2>/dev/null
    fi
}

collect_logs() {
    local raw="$1" filter="$2" start
    start="$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)"
    : > "$raw" 2>/dev/null
    : > "$filter" 2>/dev/null
    if [ "$COLLECT_SECONDS" -gt 0 ]; then
        msg "Жду ${COLLECT_SECONDS} с (в поле зрения должна быть цель)..."
        sleep "$COLLECT_SECONDS"
    fi
    if [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
        if have tail; then tail -n 5000 "$LOG_FILE" > "$raw" 2>/dev/null
        else cat "$LOG_FILE" > "$raw" 2>/dev/null; fi
        [ -s "$raw" ] && pass "LOG_FILE: прочитан $LOG_FILE"
    fi
    if [ ! -s "$raw" ] && have journalctl; then
        journalctl --no-pager -o short-iso -u "$DAEMON_SERVICE" --since "$start" > "$raw" 2>/dev/null
        if [ ! -s "$raw" ]; then
            journalctl --no-pager -u "$DAEMON_SERVICE" --since "$start" > "$raw" 2>/dev/null
        fi
        clean_log "$raw"
        [ -s "$raw" ] && pass "journalctl: $(wc -l < "$raw" 2>/dev/null) строк -> $raw"
    fi
    [ -s "$raw" ]
}

analyze() {
    awk -v window="$COLLECT_SECONDS" -v filtered="$2" -v camera_fps="$4" '
    BEGIN { prev=-1; first=-1; last=-1; firstObj=-1; lastObj=-1 }
    function tosec(s,   t,a,b) {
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
    function numval(line, key,   p, rest) {
        p = index(line, key "=")
        if (p == 0) return ""
        rest = substr(line, p + length(key) + 1)
        if (match(rest, /^[ \t]*[-+]?[0-9]+([.][0-9]+)?/))
            return (substr(rest, RSTART, RLENGTH) + 0)
        return ""
    }
    /\[PLATFORM\]/ {
        t = tosec($0)
        if (t >= 0) {
            if (prev >= 0 && t + 43200 < prev) t += 86400
            if (first < 0) first = t
            last = t; prev = t
        }
        print $0 > filtered
        if (index($0, "updateTrackerObject")) {
            nObj++
            if (firstObj < 0) firstObj = t
            lastObj = t
        } else if (index($0, "onTrackerSpeed")) {
            nSpd++
        }
    }
    index($0, "[Bridge]") && index($0, "drop=") {
        dv = numval($0, "drop")
        if (dv != "") { nDrop++; dropSum += dv; if (dv > dropMax) dropMax = dv }
    }
    END {
        #Span считаем по первым/последним меткам трекера (надёжнее, чем по всем [PLATFORM]).
        span = (firstObj >= 0 && lastObj >= firstObj) ? (lastObj - firstObj) : window
        if (span <= 0) span = (first >= 0 && last > first) ? (last - first) : (window > 0 ? window : 1)
        if (span <= 0) span = 1
        objRate = nObj / span
        spdRate = nSpd / span
        ratio = (camera_fps > 0 ? objRate / camera_fps : 0)

        if (nObj == 0) verdict = "FAIL"
        else if (ratio <= 1.05) verdict = "PASS"
        else if (ratio <= 2.0) verdict = "WARN"
        else verdict = "FAIL"

        printf "Окно сбора: %d с\n", window
        printf "Окно анализа по меткам трекера: %.3f с\n", span
        printf "Частота кадров камеры (CAMERA_FPS): %.0f /с\n", camera_fps
        print ""
        print "--- Счётчики ---"
        printf "updateTrackerObject (обработано кадров): %d (%.2f /с)\n", nObj, objRate
        printf "onTrackerSpeed (команды, НЕ кадры!):     %d (%.2f /с)\n", nSpd, spdRate
        printf "[Bridge] drop=: записей=%d, сумма=%.0f, максимум=%.0f\n", nDrop, dropSum, dropMax
        printf "С-period обработки: %.2f мс/кадр\n", (objRate > 0 ? 1000/objRate : 0)
        print ""
        printf "PROCESSING/CAMERA RATIO = %.3f  (пороги: <=1.05 PASS, <=2 WARN, >2 FAIL)\n", ratio
        if (nSpd > 0 && objRate > 0)
            printf "Соотношение команд/кадров: %.2f (ожидается ~1000/Step_MS поделённое на кадры)\n", spdRate/objRate
        if (nDrop > 0 && dropMax > 0)
            print "ВНИМАНИЕ: в логе есть [Bridge] drop>0 — проверьте потери на 60 к/с (ожидается drop=0)"

        print ""
        print "--- Машинные метрики ---"
        printf "METRIC span=%.6f\n", span
        printf "METRIC obj_n=%d\n", nObj
        printf "METRIC spd_n=%d\n", nSpd
        printf "METRIC obj_rate=%.4f\n", objRate
        printf "METRIC spd_rate=%.4f\n", spdRate
        printf "METRIC ratio=%.4f\n", ratio
        printf "METRIC drop_sum=%.0f\n", dropSum
        printf "METRIC drop_max=%.0f\n", dropMax
        printf "METRIC verdict=%s\n", verdict

        print ""
        printf "VERDICT: %s (%s)\n", verdict, \
            (nObj == 0 ? "нет меток трекера" : \
             (verdict == "PASS" ? "дублирования нет" : \
              (verdict == "WARN" ? "возможно дублирование кадров" : "дублирование кадров / нет данных")))
    }
    ' "$1" > "$3" 2>/dev/null
}

get_metric_str() {
    local line
    line="$(grep -m1 "^METRIC $1=" "$2" 2>/dev/null)"
    printf '%s' "${line#*=}"
}

msg "=== Подготовка ==="
case "$COLLECT_SECONDS" in ''|*[!0-9]*) COLLECT_SECONDS=20 ;; esac
case "$SETTLE_SECONDS" in ''|*[!0-9]*) SETTLE_SECONDS=5 ;; esac
case "$CAMERA_FPS" in ''|*[!0-9.]*) CAMERA_FPS=60 ;; esac
case "$CAMERA_FPS" in 0|0.0) CAMERA_FPS=60 ;; esac
msg "Окно сбора: ${COLLECT_SECONDS} с, CAMERA_FPS=${CAMERA_FPS}"
case "$CAMERA_FPS" in
    25|60|25.0|60.0) ;;
    *) warn "CAMERA_FPS не равно 25 или 60 — убедитесь, что это реальная частота камеры" ;;
esac

if [ "$COLLECT_ONLY" -eq 1 ]; then
    if [ "$DRY_RUN" = "1" ]; then
        msg "РЕЖИМ DRY RUN: конфиг и демон не трогаются, анализируется LOG_FILE"
    else
        msg "Режим --collect-only: конфиг и демон не трогаются"
    fi
else
    if ! find_config; then
        fail "config.ini не найден; задайте CONFIG_FILE=/path/to/config.ini"
        exit 1
    fi
    pass "конфиг: $CONFIG_FILE"
    BACKUP="${CONFIG_FILE}.bak.${TS}"
    if cp "$CONFIG_FILE" "$BACKUP" 2>/dev/null || cat "$CONFIG_FILE" > "$BACKUP" 2>/dev/null; then
        pass "бэкап: $BACKUP"
    else
        fail "не удалось создать бэкап конфига — прерываю"
        exit 1
    fi
    if [ "$NO_RESTART" != "1" ]; then
        svc_cmd stop >/dev/null 2>&1 || warn "не удалось остановить демона"
        sleep 1
    else
        warn "NO_RESTART=1: конфиг будет изменён на работающем демоне (риск двух писателей)"
    fi
    if set_trace true; then
        PATCHED=1
        pass "GyroPlatform.Trace_Speed_Cmd=true записан в конфиг"
    else
        fail "не удалось записать GyroPlatform.Trace_Speed_Cmd=true"
        exit 1
    fi
    if [ "$NO_RESTART" != "1" ]; then
        if svc_cmd start >/dev/null 2>&1; then
            pass "демон $DAEMON_SERVICE запущен"
        else
            warn "не удалось запустить демон $DAEMON_SERVICE"
        fi
        sleep "$SETTLE_SECONDS"
    else
        warn "перезапуск пропущен — метки появятся только после ручного рестарта"
    fi
fi

msg ""
msg "=== Сбор логов ==="
if ! collect_logs "$RAW" "$FILTER"; then
    fail "нет логов: ни LOG_FILE, ни journalctl"
    exit 1
fi

msg ""
msg "=== Разбор меток трекера ==="
analyze "$RAW" "$FILTER" "$REPORT" "$CAMERA_FPS"
cat "$REPORT" 2>/dev/null

msg ""
if [ -s "$FILTER" ]; then
    pass "метки [PLATFORM] найдены -> $FILTER"
else
    warn "меток [PLATFORM] нет: проверьте Trace_Speed_Cmd=true и захват цели"
fi
V="$(get_metric_str verdict "$REPORT")"
case "$V" in
    PASS) pass "VERDICT: PASS" ;;
    WARN) warn "VERDICT: WARN" ;;
    FAIL) fail "VERDICT: FAIL" ;;
    *)    warn "VERDICT: $V (неизвестный)" ;;
esac
RATIO="$(get_metric_str ratio "$REPORT")"
OBJ_N="$(get_metric_str obj_n "$REPORT")"
pass "отчёт: $REPORT"
msg "Сырой лог: $RAW"
msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"

case "$OBJ_N" in ''|*[!0-9]*) OBJ_N=0 ;; esac
if [ "$OBJ_N" -eq 0 ]; then
    exit 2
fi
exit 0
