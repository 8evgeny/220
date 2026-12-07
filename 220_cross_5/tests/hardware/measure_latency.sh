#!/usr/bin/env bash
# measure_latency.sh — оценка задержки контура сопровождения на реальной плате.
#
# Включает GyroPlatform.Trace_Speed_Cmd=true в config.ini, перезапускает демон,
# собирает метки [PLATFORM] updateTrackerObject / onTrackerSpeed из journalctl
# за заданное окно, считает задержку "объект -> команда скорости", частоты по
# меткам времени, p95, рывки команд, долю нулевых координат и автоматический
# VERDICT. Затем ВОССТАНАВЛИВАЕТ исходный конфиг и перезапускает демон (trap EXIT).
#
# ВАЖНО: конфиг правится только при остановленном демоне — в проекте известна
# проблема "два писателя config.ini". Резервная копия: <config>.bak.<timestamp>.
#
# Переменные окружения / аргументы:
#   COLLECT_SECONDS=20   длительность окна сбора (по умолчанию 20 с)
#   SETTLE_SECONDS=5     ожидание после старта демона до сбора
#   DAEMON_SERVICE=qgst-goen220   имя unit'а (systemd) или сервиса (SysV)
#   CONFIG_FILE=/path/to/config.ini  явный путь к конфигу (иначе поиск по списку)
#   LOG_FILE=/path/to/log    альтернатива journalctl (имеет приоритет, если задан;
#                            удобно для ручного сбора и для сухого прогона на хосте)
#   OUT_DIR=/tmp/hw_latency  куда писать raw-лог и отчёты
#   NO_RESTART=1             не останавливать/стартовать демон (конфиг только записать)
#   STEP_MS=20               ожидаемый шаг адаптера (для проверки частоты ±15%);
#                            в обычном режиме берётся из TrackerControl.Step_MS
#   CAMERA_FPS=0             частота камеры для проверки processing/camera (0 = не проверять;
#                            для HW-25 используйте hw_tracking_probe.sh)
#   --collect-only           не трогать конфиг и не перезапускать демон, просто собрать лог
#   --matrix                 прогон 4 комбинаций Step_MS=20/10 × Tracker_FPS=25/60:
#                            4 отдельных отчёта + сводная таблица; конфиг
#                            восстанавливается после КАЖДОЙ комбинации.
#                            Совместимо с NO_RESTART=1 и --collect-only (тогда
#                            конфиг не патчится, все 4 прогона читают один LOG_FILE).
#
# Код возврата: 0 — отчёт получен; 1 — критическая ошибка; 2 — нет меток в логе.

# Фиксируем C-локаль: в ru_RU mawk/`date` используют запятую как разделитель
# дробной части и читают "0.100000" как 0 — замеры были бы неверны.
export LC_ALL=C

COLLECT_SECONDS="${COLLECT_SECONDS:-20}"
SETTLE_SECONDS="${SETTLE_SECONDS:-5}"
DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
CONFIG_FILE="${CONFIG_FILE:-}"
LOG_FILE="${LOG_FILE:-}"
OUT_DIR="${OUT_DIR:-/tmp/hw_latency}"
NO_RESTART="${NO_RESTART:-0}"
STEP_MS="${STEP_MS:-}"
CAMERA_FPS="${CAMERA_FPS:-0}"
COLLECT_ONLY=0
MATRIX=0

for _arg in "$@"; do
    case "$_arg" in
        --collect-only) COLLECT_ONLY=1 ;;
        --matrix)       MATRIX=1 ;;
        -h|--help)
            printf '%s\n' \
                "Использование: $0 [--collect-only] [--matrix]" \
                "  --collect-only  собрать лог, не трогая конфиг и демон" \
                "  --matrix        прогон Step_MS=20/10 × Tracker_FPS=25/60 + сводка" \
                "  CONFIG_FILE=... LOG_FILE=... COLLECT_SECONDS=20 NO_RESTART=1 OUT_DIR=..."
            exit 0
            ;;
        *) printf '[WARN] неизвестный аргумент %s (игнорирую)\n' "$_arg" ;;
    esac
done

TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
PASS_CNT=0; WARN_CNT=0; FAIL_CNT=0
BACKUP=""
PATCHED=0
RAW="$OUT_DIR/platform_trace_${TS}.log"
FILTER="$OUT_DIR/platform_lines_${TS}.log"
REPORT="$OUT_DIR/latency_report_${TS}.txt"
SUMMARY="$OUT_DIR/matrix_summary_${TS}.txt"
mkdir -p "$OUT_DIR" 2>/dev/null

have() { command -v "$1" >/dev/null 2>&1; }
msg() { printf '%s\n' "$*"; }
pass() { PASS_CNT=$((PASS_CNT + 1)); msg "[PASS] $*"; }
warn() { WARN_CNT=$((WARN_CNT + 1)); msg "[WARN] $*"; }
fail() { FAIL_CNT=$((FAIL_CNT + 1)); msg "[FAIL] $*"; }

run_priv() {
    if [ "$(id -u 2>/dev/null)" = "0" ]; then
        "$@"
        return
    fi
    if have sudo && sudo -n true >/dev/null 2>&1; then
        sudo -n "$@"
        return
    fi
    warn "sudo -n недоступен — выполняю '$*' от текущего пользователя"
    "$@"
}

svc_cmd() {
    local action="$1"
    if have systemctl; then
        run_priv systemctl "$action" "$DAEMON_SERVICE" 2>/dev/null
        return $?
    fi
    if [ -x /usr/sbin/service ]; then
        run_priv /usr/sbin/service "$DAEMON_SERVICE" "$action" 2>/dev/null
        return $?
    fi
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

# read_ini_key <key> — вывести значение ключа из конфига (пусто, если нет).
read_ini_key() {
    [ -f "$CONFIG_FILE" ] || return 1
    awk -v k="$1" '
        { line = $0; sub(/^[ \t]+/, "", line) }
        index(line, k "=") == 1 { v = substr(line, length(k) + 2) }
        END { if (v != "") print v }
    ' "$CONFIG_FILE" 2>/dev/null
}

# set_ini_key <key> <value> — меняет/добавляет ключ, не трогая остальные строки.
set_ini_key() {
    local key="$1" value="$2" file="$CONFIG_FILE" tmp
    [ -f "$file" ] || return 1
    tmp="${file}.tmp.$$"
    awk -v k="$key" -v v="$value" '
        BEGIN { done = 0 }
        { line = $0; sub(/^[ \t]+/, "", line) }
        !done && index(line, k "=") == 1 { print k "=" v; done = 1; next }
        { print }
        END { if (!done) print k "=" v }
    ' "$file" > "$tmp" 2>/dev/null || { rm -f "$tmp"; return 1; }
    cat "$tmp" > "$file" 2>/dev/null || { rm -f "$tmp"; return 1; }
    rm -f "$tmp"
    return 0
}

set_trace() { set_ini_key "GyroPlatform.Trace_Speed_Cmd" "$1"; }

restore_config_now() {
    if [ -n "$BACKUP" ] && [ -f "$BACKUP" ] && [ -n "$CONFIG_FILE" ]; then
        cat "$BACKUP" > "$CONFIG_FILE" 2>/dev/null
    fi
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

# clean_log <file> — journalctl в пустом журнале пишет "-- No entries --".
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

# ---------------------------------------------------------------------------
# collect_logs <raw> <filter> — собрать лог в raw-файл.
# LOG_FILE (если задан) имеет приоритет: это позволяет сухой прогон на хосте
# без демона. Иначе используется journalctl -o short-iso.
collect_logs() {
    local raw="$1" filter="$2" start
    start="$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)"
    : > "$raw" 2>/dev/null
    : > "$filter" 2>/dev/null
    if [ "$COLLECT_SECONDS" -gt 0 ]; then
        msg "Жду ${COLLECT_SECONDS} с (создайте/сопроводите цель в поле зрения)..."
        sleep "$COLLECT_SECONDS"
    fi
    if [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
        if have tail; then
            tail -n 5000 "$LOG_FILE" > "$raw" 2>/dev/null
        else
            cat "$LOG_FILE" > "$raw" 2>/dev/null
        fi
        [ -s "$raw" ] && pass "LOG_FILE: прочитан $LOG_FILE"
    fi
    if [ ! -s "$raw" ] && have journalctl; then
        journalctl --no-pager -o short-iso -u "$DAEMON_SERVICE" --since "$start" \
            > "$raw" 2>/dev/null
        if [ ! -s "$raw" ]; then
            journalctl --no-pager -u "$DAEMON_SERVICE" --since "$start" > "$raw" 2>/dev/null
        fi
        clean_log "$raw"
        [ -s "$raw" ] && pass "journalctl: $(wc -l < "$raw" 2>/dev/null) строк -> $raw"
    fi
    [ -s "$raw" ]
}

# ---------------------------------------------------------------------------
# analyze <raw> <filter> <report> <step_ms> <camera_fps>
# Один awk считает ВСЁ: задержку (min/avg/p95/max), частоты и периоды по меткам,
# рывки pitch/yaw, долю нулевых координат, VERDICT и машинные METRIC-строки.
analyze() {
    awk -v window="$COLLECT_SECONDS" -v filtered="$2" \
        -v step_ms="$4" -v camera_fps="$5" '
    BEGIN { prev=-1; first=-1; last=-1; lastObj=-1; lastSpd=-1; lastPitch=""; lastYaw="" }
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
    function sortasc(a, n,   i,j,k) {
        for (i=2; i<=n; i++) {
            k=a[i]; j=i-1
            while (j>=1 && a[j]>k) { a[j+1]=a[j]; j-- }
            a[j+1]=k
        }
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
            cx = numval($0, "cx"); cy = numval($0, "cy")
            if (cx != "" && cy != "" && cx == 0 && cy == 0) nZero++
            if (t >= 0) lastObj = t
        } else if (index($0, "onTrackerSpeed")) {
            nSpd++
            pv = numval($0, "pitch"); yv = numval($0, "yaw")
            if (pv != "") {
                if (lastPitch != "") { d=pv-lastPitch; if (d<0) d=-d; if (d>jerkP) jerkP=d }
                lastPitch = pv
            }
            if (yv != "") {
                if (lastYaw != "") { d=yv-lastYaw; if (d<0) d=-d; if (d>jerkY) jerkY=d }
                lastYaw = yv
            }
            if (lastObj >= 0 && t >= lastObj) {
                d = t - lastObj; nPair++
                dvals[nPair] = d; sum += d
                if (nPair == 1 || d < dMin) dMin = d
                if (d > dMax) dMax = d
            }
            if (lastSpd >= 0 && t >= lastSpd) {
                per = t - lastSpd; nPer++
                sumPer += per
                if (nPer == 1 || per < pMin) pMin = per
                if (per > pMax) pMax = per
            }
            lastSpd = t
        } else if (index($0, "PID->host setControlSpeed")) {
            nPid++
        } else if (index($0, "adapterStep tick")) {
            nTick++
        } else if (index($0, "setControlSpeed")) {
            nSet++
        }
    }
    END {
        span = (first >= 0 && last >= first) ? (last - first) : window
        if (span <= 0) span = (window > 0 ? window : 1)
        objRate = nObj / span
        spdRate = nSpd / span
        spdPer  = (nPer > 0 ? sumPer / nPer : 0)
        if (nPair > 0) {
            sortasc(dvals, nPair)
            idx = int(0.95 * nPair)
            if (idx < 0.95 * nPair) idx++
            if (idx < 1) idx = 1
            if (idx > nPair) idx = nPair
            p95 = dvals[idx]
        }
        zeroFrac = (nObj > 0 ? nZero / nObj : 0)
        expRate = (step_ms > 0 ? 1000.0 / step_ms : 0)

        printf "Окно сбора: %d с\n", window
        printf "Окно анализа по меткам: %.3f с (первая..последняя метка [PLATFORM])\n", span
        printf "Строк [PLATFORM]: %d (filtered: %s)\n", nObj + nSpd + nPid, filtered
        printf "updateTrackerObject: %d\n", nObj
        printf "onTrackerSpeed:      %d (%.2f /с)\n", nSpd, (window > 0 ? nSpd/window : 0)
        printf "PID->host setControlSpeed: %d\n", nPid
        if (nPair > 0)
            printf "Задержка onTrackerSpeed - updateTrackerObject: n=%d, min=%.1f мс, avg=%.1f мс, max=%.1f мс\n", \
                   nPair, dMin*1000, (sum/nPair)*1000, dMax*1000
        else
            print "Задержка: НЕТ пар updateTrackerObject -> onTrackerSpeed (нет сопровождения или гейтинг/флаг выключен)"
        if (nPer > 0)
            printf "Период onTrackerSpeed: n=%d, min=%.1f мс, avg=%.1f мс, max=%.1f мс (%.1f Гц)\n", \
                   nPer, pMin*1000, (sumPer/nPer)*1000, pMax*1000, (sumPer > 0 ? nPer/sumPer : 0)

        print ""
        print "--- Дополнительные метрики (HW-07 / HW-25 / HW-26) ---"
        printf "Частота по меткам: updateTrackerObject %.2f /с (период %.1f мс)\n", objRate, (objRate > 0 ? 1000/objRate : 0)
        printf "Частота по меткам: onTrackerSpeed      %.2f /с (период %.1f мс)\n", spdRate, (spdRate > 0 ? 1000/spdRate : 0)
        if (nPair > 0) printf "Задержка p95: %.1f мс (n=%d)\n", p95*1000, nPair
        printf "Рывки команд: max|Δpitch|=%.4f °/с, max|Δyaw|=%.4f °/с\n", jerkP, jerkY
        printf "Нулевые координаты (cx=0 && cy=0): %d/%d (%.1f%%)\n", nZero, nObj, zeroFrac*100
        printf "Прочие метки: setControlSpeed=%d, adapterStep tick=%d (ожидаемая частота onTrackerSpeed=%.1f Гц при Step_MS=%d)\n", \
               nSet, nTick, expRate, step_ms
        if (camera_fps > 0)
            printf "Processing/camera ratio: %.2f (обработка %.2f /с, камера %.0f /с)\n", \
                   (objRate/camera_fps), objRate, camera_fps
        if (step_ms >= 20 && spdRate > 80)
            print "ВНИМАНИЕ: частота onTrackerSpeed > 80/с — проверьте UART ГСП (известный риск 100 Гц / timeout 10 мс)"

        dAvg = (nPair > 0 ? (sum/nPair)*1000 : 0)
        verdict = "PASS"; notes = ""
        if (nPair == 0) { verdict = "FAIL"; notes = notes "; нет пар updateTrackerObject->onTrackerSpeed" }
        else {
            if (dAvg >= 80) { verdict = "FAIL"; notes = notes "; avg>=80мс" }
            if (dMax*1000 >= 120) { verdict = "FAIL"; notes = notes "; max>=120мс" }
        }
        if (expRate > 0 && spdRate > 0 && (spdRate < expRate*0.85 || spdRate > expRate*1.15)) {
            if (verdict != "FAIL") verdict = "WARN"
            notes = notes "; частота onTrackerSpeed вне ±15% от 1000/Step_MS"
        }
        if (step_ms >= 20 && spdRate > 80) {
            if (verdict != "FAIL") verdict = "WARN"
            notes = notes "; >80/с при Step_MS=20 (UART)"
        }
        if (nObj > 0 && zeroFrac > 0.20) {
            if (verdict != "FAIL") verdict = "WARN"
            notes = notes "; доля нулевых координат >20%"
        }
        if (camera_fps > 0 && objRate > camera_fps*1.05) {
            if (verdict != "FAIL") verdict = "WARN"
            notes = notes "; обработка трекера > камеры+5%"
        }

        print ""
        print "--- Машинные метрики (для сводки) ---"
        printf "METRIC span=%.6f\n", span
        printf "METRIC obj_n=%d\n", nObj
        printf "METRIC spd_n=%d\n", nSpd
        printf "METRIC obj_rate=%.4f\n", objRate
        printf "METRIC spd_rate=%.4f\n", spdRate
        printf "METRIC pair_n=%d\n", nPair
        printf "METRIC lat_min_ms=%.3f\n", dMin*1000
        printf "METRIC lat_avg_ms=%.3f\n", (nPair > 0 ? (sum/nPair)*1000 : 0)
        printf "METRIC lat_p95_ms=%.3f\n", p95*1000
        printf "METRIC lat_max_ms=%.3f\n", dMax*1000
        printf "METRIC jerk_pitch=%.4f\n", jerkP
        printf "METRIC jerk_yaw=%.4f\n", jerkY
        printf "METRIC zero_n=%d\n", nZero
        printf "METRIC zero_frac=%.4f\n", zeroFrac
        printf "METRIC verdict=%s\n", verdict

        print ""
        printf "VERDICT: %s (%s)\n", verdict, (notes == "" ? "все пороги соблюдены" : substr(notes, 3))
    }
    ' "$1" > "$3" 2>/dev/null
}

get_metric_str() {
    local line
    line="$(grep -m1 "^METRIC $1=" "$2" 2>/dev/null)"
    printf '%s' "${line#*=}"
}

get_metric_num() {
    local v
    v="$(get_metric_str "$1" "$2")"
    case "$v" in ''|*[!0-9.\-]*) v=0 ;; esac
    printf '%s' "$v"
}

report_verdict() {
    local v="$1"
    case "$v" in
        PASS) pass "VERDICT: PASS" ;;
        WARN) warn "VERDICT: WARN" ;;
        FAIL) fail "VERDICT: FAIL" ;;
        *)    warn "VERDICT: $v (неизвестный)" ;;
    esac
}

# ---------------------------------------------------------------------------
msg "=== Подготовка ==="
case "$COLLECT_SECONDS" in ''|*[!0-9]*) COLLECT_SECONDS=20 ;; esac
case "$SETTLE_SECONDS" in ''|*[!0-9]*) SETTLE_SECONDS=5 ;; esac
case "$CAMERA_FPS" in ''|*[!0-9]*) CAMERA_FPS=0 ;; esac
msg "Окно сбора: ${COLLECT_SECONDS} с, ожидание после старта: ${SETTLE_SECONDS} с"

if [ "$MATRIX" -eq 1 ]; then
    # ------------------------------- МАТРИЦА -------------------------------
    msg "Режим МАТРИЦЫ: Step_MS=20/10 × Tracker_FPS=25/60 (4 прогона)"
    if [ "$COLLECT_ONLY" -eq 0 ]; then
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
        PATCHED=1
    else
        msg "--collect-only в матрице: конфиг не патчится, LOG_FILE читается 4 раза"
    fi

    : > "$SUMMARY" 2>/dev/null
    NAMES=(); STEPS=(); FPS=(); VDS=(); LAVG=(); LP95=(); LMAX=(); SRATE=(); ORATE=(); JERK=(); ZERO=()
    COMBOS="20 25|20 60|10 25|10 60"
    OLD_IFS="$IFS"
    IFS='|'
    for spec in $COMBOS; do
        IFS="$OLD_IFS"
        set -- $spec
        step="$1"; fps="$2"
        name="S${step}_F${fps}"
        msg ""
        msg "--- Комбинация $name: Step_MS=$step, Tracker_FPS=$fps ---"

        if [ "$COLLECT_ONLY" -eq 0 ]; then
            if [ "$NO_RESTART" != "1" ]; then
                svc_cmd stop >/dev/null 2>&1 || warn "не удалось остановить демона"
                sleep 1
            fi
            restore_config_now
            set_ini_key "GyroPlatform.Trace_Speed_Cmd" true || warn "не удалось включить trace"
            set_ini_key "TrackerControl.Step_MS" "$step" || warn "не удалось записать Step_MS"
            set_ini_key "TrackerControl.Tracker_FPS" "$fps" || warn "не удалось записать Tracker_FPS"
            if [ "$NO_RESTART" != "1" ]; then
                if svc_cmd start >/dev/null 2>&1; then sleep "$SETTLE_SECONDS"; else warn "демон не запущен"; fi
            else
                warn "NO_RESTART=1: демон не перезапускается — метки появятся после ручного рестарта"
            fi
        fi

        cRAW="$OUT_DIR/${TS}_${name}_platform_trace.log"
        cFILTER="$OUT_DIR/${TS}_${name}_platform_lines.log"
        cREPORT="$OUT_DIR/${TS}_${name}_latency_report.txt"
        if collect_logs "$cRAW" "$cFILTER"; then
            analyze "$cRAW" "$cFILTER" "$cREPORT" "$step" "$CAMERA_FPS"
        else
            fail "нет логов для $name (ни LOG_FILE, ни journalctl)"
            printf 'НЕТ ЛОГОВ\n' > "$cREPORT"
        fi
        cat "$cREPORT" 2>/dev/null

        v="$(get_metric_str verdict "$cREPORT")"
        [ -z "$v" ] && v="FAIL"
        NAMES+=("$name"); STEPS+=("$step"); FPS+=("$fps"); VDS+=("$v")
        LAVG+=("$(get_metric_num lat_avg_ms "$cREPORT")")
        LP95+=("$(get_metric_num lat_p95_ms "$cREPORT")")
        LMAX+=("$(get_metric_num lat_max_ms "$cREPORT")")
        SRATE+=("$(get_metric_num spd_rate "$cREPORT")")
        ORATE+=("$(get_metric_num obj_rate "$cREPORT")")
        JERK+=("$(get_metric_num jerk_pitch "$cREPORT")")
        ZERO+=("$(get_metric_num zero_frac "$cREPORT")")
        report_verdict "$v"

        # ВОССТАНОВЛЕНИЕ конфига после КАЖДОЙ комбинации.
        if [ "$COLLECT_ONLY" -eq 0 ]; then
            if [ "$NO_RESTART" != "1" ]; then svc_cmd stop >/dev/null 2>&1; fi
            restore_config_now
            if [ "$NO_RESTART" != "1" ]; then svc_cmd start >/dev/null 2>&1; fi
            pass "конфиг восстановлен после $name"
            msg "отчёт: $cREPORT | сырой лог: $cRAW"
        else
            msg "отчёт: $cREPORT | сырой лог: $cRAW"
        fi
        IFS='|'
    done
    IFS="$OLD_IFS"

    msg ""
    msg "=== Сводная таблица матрицы (STEP × FPS) ==="
    {
        printf '%-10s %8s %7s %8s %9s %9s %9s %10s %9s %11s %8s\n' \
            'КОМБО' 'Step_MS' 'FPS' 'VERDICT' 'avg,мс' 'p95,мс' 'max,мс' 'onSpd,1/с' 'obj,1/с' 'maxΔpitch' 'zero,%'
        for i in "${!NAMES[@]}"; do
            printf '%-10s %8s %7s %8s %9.1f %9.1f %9.1f %10.2f %9.2f %11.4f %8.1f\n' \
                "${NAMES[$i]}" "${STEPS[$i]}" "${FPS[$i]}" "${VDS[$i]}" \
                "${LAVG[$i]}" "${LP95[$i]}" "${LMAX[$i]}" "${SRATE[$i]}" \
                "${ORATE[$i]}" "${JERK[$i]}" "$(awk -v f="${ZERO[$i]}" 'BEGIN{print f*100}')"
        done
    } | tee "$SUMMARY"
    msg "Сводка: $SUMMARY"

    if [ "$COLLECT_ONLY" -eq 0 ]; then
        PATCHED=0   # конфиг уже восстановлен после последней комбинации
    fi
    msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"
    exit 0
fi

# --------------------------- ОДИНОЧНЫЙ ПРОГОН ---------------------------
if [ "$COLLECT_ONLY" -eq 0 ]; then
    if ! find_config; then
        fail "config.ini не найден; задайте CONFIG_FILE=/path/to/config.ini"
        exit 1
    fi
    pass "конфиг: $CONFIG_FILE"
    if [ -z "$STEP_MS" ]; then STEP_MS="$(read_ini_key TrackerControl.Step_MS)"; fi
    case "$STEP_MS" in ''|*[!0-9]*) STEP_MS=20 ;; esac
    BACKUP="${CONFIG_FILE}.bak.${TS}"
    if cp "$CONFIG_FILE" "$BACKUP" 2>/dev/null || cat "$CONFIG_FILE" > "$BACKUP" 2>/dev/null; then
        pass "бэкап: $BACKUP"
    else
        fail "не удалось создать бэкап конфига — прерываю"
        exit 1
    fi
    if [ "$NO_RESTART" != "1" ]; then
        svc_cmd stop >/dev/null 2>&1 || warn "не удалось остановить демона — проверьте, не перезапишет ли он конфиг"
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
            warn "не удалось запустить демон $DAEMON_SERVICE — проверьте сервис вручную"
        fi
        sleep "$SETTLE_SECONDS"
    else
        warn "перезапуск пропущен — метки появятся только после ручного рестарта"
    fi
else
    msg "Режим --collect-only: конфиг и демон не трогаются"
    case "$STEP_MS" in ''|*[!0-9]*) STEP_MS=20 ;; esac
fi

msg ""
msg "=== Сбор логов ==="
if ! collect_logs "$RAW" "$FILTER"; then
    fail "нет логов: ни journalctl, ни доступного LOG_FILE"
    exit 1
fi

msg ""
msg "=== Разбор меток [PLATFORM] ==="
analyze "$RAW" "$FILTER" "$REPORT" "$STEP_MS" "$CAMERA_FPS"
cat "$REPORT" 2>/dev/null

msg ""
if [ -s "$FILTER" ]; then
    pass "метки [PLATFORM] найдены -> $FILTER"
else
    warn "меток [PLATFORM] нет: проверьте, что Trace_Speed_Cmd=true и цель захвачена"
fi
report_verdict "$(get_metric_str verdict "$REPORT")"
pass "отчёт: $REPORT"
msg "Сырой лог: $RAW"
msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"

PAIR_N="$(get_metric_num pair_n "$REPORT")"
case "$PAIR_N" in ''|*[!0-9]*) PAIR_N=0 ;; esac
if [ "$PAIR_N" -eq 0 ]; then
    exit 2
fi
exit 0
