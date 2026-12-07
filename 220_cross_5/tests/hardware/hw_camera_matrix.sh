#!/usr/bin/env bash
# hw_camera_matrix.sh — полуавтоматический прогон матрицы старта демона qgst-goen220:
#   TV+ИК / только TV / только ИК / без камер (videotestsrc fallback).
#
# Конфиг для каждого сценария готовится как КОПИЯ исходного config.ini в
# $OUT_DIR/cfg_<timestamp>/. Рабочий config.ini НЕ трогается, пока явно не
# задан --apply (или не настроен свой запуск через DAEMON_CMD).
#
# Режимы запуска:
#   1) DRY_RUN=1            — только готовит конфиги и печатает план, таблица DRY;
#   2) --apply              — автоматически: стоп демона -> подмена рабочего
#                             config.ini копией сценария -> старт -> сбор ->
#                             стоп -> восстановление исходного конфига (trap EXIT).
#   3) DAEMON_CMD='...'     — автоматический старт своим лаунчером; в команде можно
#                             использовать %CONFIG% (подставляется путь к копии
#                             конфига сценария) и/или env HW_CONFIG_FILE.
#   4) без флагов (MANUAL)  — полуавтоматический режим: скрипт печатает путь к
#                             готовому конфигу, оператор стартует демон вручную и
#                             нажимает Enter; затем идёт сбор лога и проверка.
#
# Переменные окружения:
#   CONFIG_FILE=/path/to/config.ini   исходный конфиг (иначе поиск по списку)
#   DAEMON_SERVICE=qgst-goen220       unit systemd / сервис SysV
#   DAEMON_NAME=qgst-goen220          имя процесса для pgrep
#   DAEMON_CMD='...'                  лаунчер с %CONFIG% (например, LD_LIBRARY_PATH=... ./qgst-goen220)
#   ENCODER_PLUGIN=mpph265enc         значение MPEG-TS.Encoder_Plugin во всех сценариях
#   WAIT_SECONDS=30                   выдержка после старта перед сбором лога
#   LOG_LINES=300                     fallback для journalctl (-n)
#   LOG_FILE=/path/to/log             альтернатива journalctl
#   RESTART_AFTER=1                   в --apply: перезапустить демон с исходным конфигом в конце
#   OUT_DIR=/tmp/hw_camera_matrix     артефакты
#   DRY_RUN=1                         ничего не запускать/не менять
#
# Код возврата: 0 — нет FAIL; 1 — есть FAIL (SKIP/DRY в код не влияют).

export LC_ALL=C

msg() { printf '%s\n' "$*"; }
have() { command -v "$1" >/dev/null 2>&1; }
warn() { WARN_CNT=$((WARN_CNT + 1)); msg "[WARN] $*"; }

# journalctl в пустом журнале пишет "-- No entries --" — убираем такие строки.
clean_log() {
    local f="$1" tmp="$1.clean.$$"
    if have grep && [ -s "$f" ]; then
        grep -vE '^[[:space:]]*$|^-- No entries --$' "$f" > "$tmp" 2>/dev/null
        cat "$tmp" > "$f" 2>/dev/null
        rm -f "$tmp" 2>/dev/null
    fi
}

WAIT_SECONDS="${WAIT_SECONDS:-30}"
LOG_LINES="${LOG_LINES:-300}"
DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
DAEMON_NAME="${DAEMON_NAME:-qgst-goen220}"
CONFIG_FILE="${CONFIG_FILE:-}"
DAEMON_CMD="${DAEMON_CMD:-}"
ENCODER_PLUGIN="${ENCODER_PLUGIN:-mpph265enc}"
LOG_FILE="${LOG_FILE:-}"
OUT_DIR="${OUT_DIR:-/tmp/hw_camera_matrix}"
DRY_RUN="${DRY_RUN:-0}"
RESTART_AFTER="${RESTART_AFTER:-1}"
APPLY=0
HERE="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"

for _arg in "$@"; do
    case "$_arg" in
        --apply)   APPLY=1 ;;
        --dry-run) DRY_RUN=1 ;;
        -h|--help)
            msg "Использование: $0 [--apply|--dry-run] [CONFIG_FILE=...] [DAEMON_CMD='...']"
            msg "  --apply    подменять рабочий config.ini (с бэкапом и восстановлением)"
            msg "  --dry-run  только подготовить конфиги и напечатать план"
            exit 0
            ;;
        *) msg "[WARN] неизвестный аргумент '$_arg' (игнорирую)" ;;
    esac
done

PASS_CNT=0; FAIL_CNT=0; WARN_CNT=0
TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
CFG_DIR="$OUT_DIR/cfg_$TS"
mkdir -p "$OUT_DIR" "$CFG_DIR" 2>/dev/null || msg "[WARN] не удалось создать $OUT_DIR/$CFG_DIR"
ORIGINAL_COPY="$OUT_DIR/config_original_${TS}.ini"
SUMMARY="$OUT_DIR/matrix_report_${TS}.txt"
BACKUP=""
PATCHED=0
DPID=""

case "$WAIT_SECONDS" in ''|*[!0-9]*) WAIT_SECONDS=30 ;; esac
case "$LOG_LINES" in ''|*[!0-9]*) LOG_LINES=300 ;; esac

manual=1
[ "$APPLY" -eq 1 ] && manual=0
[ -n "$DAEMON_CMD" ] && manual=0
[ "$DRY_RUN" = "1" ] && manual=0

# ---------------------------------------------------------------------------
find_config() {
    local c
    [ -n "$CONFIG_FILE" ] && [ -f "$CONFIG_FILE" ] && return 0
    for c in \
        /home/khadas/qt_projects/qgst-goen220/config.ini \
        /home/khadas/qgst-goen220/config.ini \
        /opt/goen220/config.ini \
        "$PWD/config.ini" \
        ./config.ini \
        "$HERE/../../prebuild/config.ini"
    do
        if [ -f "$c" ]; then CONFIG_FILE="$c"; return 0; fi
    done
    return 1
}

have_priv() {
    [ "$(id -u 2>/dev/null)" = "0" ] && return 0
    have sudo && sudo -n true >/dev/null 2>&1
}

run_priv() {
    if [ "$(id -u 2>/dev/null)" = "0" ]; then "$@"; return $?; fi
    if have sudo && sudo -n true >/dev/null 2>&1; then sudo -n "$@"; return $?; fi
    "$@"
}

svc_cmd() {
    local action="$1"
    if have systemctl; then run_priv systemctl "$action" "$DAEMON_SERVICE" 2>/dev/null; return $?; fi
    if [ -x /usr/sbin/service ]; then run_priv /usr/sbin/service "$DAEMON_SERVICE" "$action" 2>/dev/null; return $?; fi
    return 1
}

find_pid() {
    local p cmd comm
    if have pgrep; then
        for p in $(pgrep -f -- "$DAEMON_NAME" 2>/dev/null); do
            [ "$p" = "$$" ] && continue
            [ "$p" = "$PPID" ] && continue
            [ -r "/proc/$p/comm" ] || continue
            IFS= read -r comm < "/proc/$p/comm" 2>/dev/null || continue
            case "$comm" in "$DAEMON_NAME"*) printf '%s\n' "$p"; return ;; esac
        done
    fi
    if [ -d /proc ]; then
        for p in /proc/[0-9]*; do
            [ -r "$p/cmdline" ] || continue
            cmd="$(tr '\0' ' ' < "$p/cmdline" 2>/dev/null)" || continue
            case "$cmd" in
                *hw_camera_matrix.sh*|*"$DAEMON_NAME"*) printf '%s\n' "${p##*/}"; return ;;
            esac
        done
    fi
    return 1
}

# patch_cfg <src> <dst> <tv> <ir> <encoder> — правит только копию.
patch_cfg() {
    local src="$1" dst="$2" tv="$3" ir="$4" enc="$5" tmp="$2.tmp.$$"
    awk -v tv="$tv" -v ir="$ir" -v enc="$enc" '
        /^[[:space:]]*[#;]/ { print; next }
        /^[[:space:]]*TVCam[.]TV_Cam_Enable[[:space:]]*=/ && !tv_done {
            print "TVCam.TV_Cam_Enable=" tv; tv_done=1; next }
        /^[[:space:]]*IRCam[.]IR_Cam_Enable[[:space:]]*=/ && !ir_done {
            print "IRCam.IR_Cam_Enable=" ir; ir_done=1; next }
        /^[[:space:]]*MPEG-TS[.]Encoder_Plugin[[:space:]]*=/ && !enc_done {
            print "MPEG-TS.Encoder_Plugin=" enc; enc_done=1; next }
        { print }
        END {
            if (!tv_done)  print "TVCam.TV_Cam_Enable=" tv
            if (!ir_done)  print "IRCam.IR_Cam_Enable=" ir
            if (!enc_done) print "MPEG-TS.Encoder_Plugin=" enc
        }
    ' "$src" > "$tmp" 2>/dev/null || return 1
    cat "$tmp" > "$dst" 2>/dev/null || { rm -f "$tmp"; return 1; }
    rm -f "$tmp"
    return 0
}

tv_of() { case "$1" in TV_IR|TV_ONLY) printf 'true' ;; *) printf 'false' ;; esac; }
ir_of() { case "$1" in TV_IR|IR_ONLY) printf 'true' ;; *) printf 'false' ;; esac; }

stop_all() {
    trap - EXIT INT TERM
    if [ "$APPLY" -eq 1 ] && [ "$PATCHED" -eq 1 ]; then
        msg ""
        msg "--- Восстановление исходного конфигурации ---"
        svc_cmd stop >/dev/null 2>&1
        sleep 1
        if [ -n "$BACKUP" ] && [ -f "$BACKUP" ]; then
            if cat "$BACKUP" > "$CONFIG_FILE" 2>/dev/null; then
                msg "[PASS] рабочий config.ini восстановлен из $BACKUP"
            else
                msg "[FAIL] НЕ восстановлен config.ini — сделайте это вручную из $BACKUP"
                FAIL_CNT=$((FAIL_CNT + 1))
            fi
        fi
        PATCHED=0
        if [ "$RESTART_AFTER" = "1" ]; then
            if svc_cmd start >/dev/null 2>&1; then
                msg "[PASS] демон $DAEMON_SERVICE перезапущен с исходным конфигом"
            else
                msg "[WARN] не удалось перезапустить демон — сделайте вручную"
                WARN_CNT=$((WARN_CNT + 1))
            fi
        else
            msg "[WARN] RESTART_AFTER=0: демон остаётся остановленным"
            WARN_CNT=$((WARN_CNT + 1))
        fi
    fi
}
trap stop_all EXIT INT TERM

# ---------------------------------------------------------------------------
msg "=== Подготовка матрицы ==="
if [ "$DRY_RUN" = "1" ]; then
    msg "DRY_RUN=1: демон не запускается, рабочий конфиг не трогается"
fi
if ! find_config; then
    msg "[FAIL] config.ini не найден; задайте CONFIG_FILE=/path/to/config.ini"
    exit 1
fi
msg "Исходный конфиг: $CONFIG_FILE"
if ! cp "$CONFIG_FILE" "$ORIGINAL_COPY" 2>/dev/null && ! cat "$CONFIG_FILE" > "$ORIGINAL_COPY" 2>/dev/null; then
    msg "[FAIL] не удалось скопировать конфиг в $ORIGINAL_COPY — прерываю"
    exit 1
fi
msg "Копия исходного конфига: $ORIGINAL_COPY"
msg "Каталог конфигов сценариев: $CFG_DIR"
if [ "$APPLY" -eq 1 ]; then
    if ! have_priv; then
        msg "[FAIL] --apply требует root или sudo -n (управление сервисом и конфигом)"
        exit 1
    fi
    BACKUP="${CONFIG_FILE}.bak.matrix.${TS}"
    if cp "$CONFIG_FILE" "$BACKUP" 2>/dev/null || cat "$CONFIG_FILE" > "$BACKUP" 2>/dev/null; then
        msg "Бэкап рабочего конфига: $BACKUP"
    else
        msg "[FAIL] не удалось сделать бэкап рабочего конфига — прерываю"
        exit 1
    fi
fi
if [ "$manual" -eq 1 ]; then
    msg "MANUAL-режим: для каждого сценария скопируйте показанный конфиг в рабочий"
    msg "  config.ini при ОСТАНОВЛЕННОМ демоне, запустите демон и нажмите Enter."
fi

SCENARIOS="TV_IR TV_ONLY IR_ONLY NO_CAM"
RESULT_LINES=""
for sc in $SCENARIOS; do
    cfg="$CFG_DIR/${sc}.ini"
    tv="$(tv_of "$sc")"; ir="$(ir_of "$sc")"
    if ! patch_cfg "$CONFIG_FILE" "$cfg" "$tv" "$ir" "$ENCODER_PLUGIN"; then
        msg "[FAIL] $sc: не удалось подготовить конфиг $cfg"
        FAIL_CNT=$((FAIL_CNT + 1))
        RESULT_LINES="$RESULT_LINES$(printf '%-10s %-6s %-6s %-12s %-6s %s' "$sc" "$tv" "$ir" "$ENCODER_PLUGIN" FAIL 'ошибка подготовки конфига')\n"
        continue
    fi
    msg ""
    msg "--- Сценарий $sc: TV=$tv ИК=$ir Энкодер=$ENCODER_PLUGIN ---"
    msg "  конфиг: $cfg"
    if [ "$DRY_RUN" = "1" ]; then
        msg "  DRY_RUN: пропуск старта/сбора; план:"
        if [ "$APPLY" -eq 1 ]; then
            msg "    systemctl stop $DAEMON_SERVICE; cp $cfg $CONFIG_FILE; systemctl start $DAEMON_SERVICE"
        elif [ -n "$DAEMON_CMD" ]; then
            msg "    bash -c '${DAEMON_CMD//%CONFIG%/$cfg}'"
        else
            msg "    (оператор) cp $cfg $CONFIG_FILE && systemctl start $DAEMON_SERVICE"
        fi
        msg "    sleep $WAIT_SECONDS; journalctl -u $DAEMON_SERVICE --since <T0>; проверка маркеров"
        RESULT_LINES="${RESULT_LINES}$(printf '%-10s %-6s %-6s %-12s %-6s %s' "$sc" "$tv" "$ir" "$ENCODER_PLUGIN" DRY 'план подготовлен')\n"
        continue
    fi

    log="$OUT_DIR/matrix_${sc}_${TS}.log"
    stdout_log="$OUT_DIR/stdout_${sc}_${TS}.log"
    : > "$log" 2>/dev/null
    : > "$stdout_log" 2>/dev/null
    DPID=""
    T0="$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)"

    if [ "$manual" -eq 1 ]; then
        if [ -t 0 ]; then
            msg "  Подготовьтесь: скопируйте $cfg в рабочий config.ini при остановленном демоне."
            msg "  Запустите демон, затем нажмите Enter (начнётся отсчёт $WAIT_SECONDS с)."
            read -r _answer || true
        else
            msg "  [WARN] stdin не терминал: MANUAL-прогон пропущен (нужен интерактивный запуск)"
            WARN_CNT=$((WARN_CNT + 1))
            RESULT_LINES="${RESULT_LINES}$(printf '%-10s %-6s %-6s %-12s %-6s %s' "$sc" "$tv" "$ir" "$ENCODER_PLUGIN" SKIP 'требуется интерактивный оператор')\n"
            continue
        fi
    elif [ "$APPLY" -eq 1 ]; then
        svc_cmd stop >/dev/null 2>&1
        sleep 1
        if cat "$cfg" > "$CONFIG_FILE" 2>/dev/null; then
            PATCHED=1
        else
            msg "[FAIL] $sc: не удалось записать конфиг сценария в рабочий $CONFIG_FILE"
            FAIL_CNT=$((FAIL_CNT + 1))
            RESULT_LINES="${RESULT_LINES}$(printf '%-10s %-6s %-6s %-12s %-6s %s' "$sc" "$tv" "$ir" "$ENCODER_PLUGIN" FAIL 'запись конфига')\n"
            continue
        fi
        if ! svc_cmd start >/dev/null 2>&1; then
            msg "[WARN] $sc: не удалось стартовать сервис $DAEMON_SERVICE"
            WARN_CNT=$((WARN_CNT + 1))
        fi
    else
        _cmd="${DAEMON_CMD//%CONFIG%/$cfg}"
        HW_CONFIG_FILE="$cfg" bash -c "$_cmd" > "$stdout_log" 2>&1 &
        DPID=$!
        msg "  демо запущен: PID=$DPID (HW_CONFIG_FILE=$cfg)"
    fi

    msg "  Жду $WAIT_SECONDS с..."
    sleep "$WAIT_SECONDS"

    # --- сбор лога ---
    if have journalctl; then
        journalctl --no-pager -u "$DAEMON_SERVICE" --since "$T0" > "$log" 2>/dev/null
        clean_log "$log"
        if [ ! -s "$log" ]; then
            journalctl --no-pager -n "$LOG_LINES" -u "$DAEMON_SERVICE" > "$log" 2>/dev/null
            clean_log "$log"
        fi
    fi
    if [ -s "$stdout_log" ]; then cat "$stdout_log" >> "$log" 2>/dev/null; fi
    if [ ! -s "$log" ] && [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
        if have tail; then tail -n 5000 "$LOG_FILE" > "$log" 2>/dev/null; else cat "$LOG_FILE" > "$log" 2>/dev/null; fi
        clean_log "$log"
    fi
    if [ -s "$log" ]; then
        msg "  лог сценария: $log ($(wc -l < "$log" 2>/dev/null) строк)"
    else
        msg "  [WARN] $sc: лог пуст — проверка маркеров невозможна"
        WARN_CNT=$((WARN_CNT + 1))
    fi

    # --- останов ---
    if [ -n "$DPID" ]; then
        if kill -0 "$DPID" 2>/dev/null; then
            kill -TERM "$DPID" 2>/dev/null
            _i=0
            while [ "$_i" -lt 10 ] && kill -0 "$DPID" 2>/dev/null; do _i=$((_i + 1)); sleep 1; done
            kill -KILL "$DPID" 2>/dev/null
        fi
    elif [ "$APPLY" -eq 1 ]; then
        svc_cmd stop >/dev/null 2>&1
    elif [ "$manual" -eq 1 ] && [ -t 0 ]; then
        msg "  Остановите демон вручную и нажмите Enter для перехода к следующему сценарию."
        read -r _answer || true
    fi

    # --- проверка маркеров ---
    _problems=""
    if [ ! -s "$log" ]; then
        _problems="нет лога"
    else
        if grep -q -- 'signal: -100' "$log" 2>/dev/null; then
            _problems="$_problems signal:-100"
        fi
        if grep -qiE 'Segfault|SIGSEGV|segmentation fault|signal: 11' "$log" 2>/dev/null; then
            _problems="$_problems Segfault"
        fi
        if grep -q -- 'Pipeline parse error' "$log" 2>/dev/null; then
            _problems="$_problems parse-error"
        fi
        if ! grep -q -- 'MPEG-TS:' "$log" 2>/dev/null; then
            _problems="$_problems нет-баннера-MPEG-TS"
        fi
        banner="$(grep -- 'MPEG-TS:' "$log" 2>/dev/null | tail -n 1)"
        case "$sc" in
            TV_IR)
                echo "$banner" | grep -q 'TV:Y' && echo "$banner" | grep -q 'IR:Y' \
                    || _problems="$_problems ожидалось TV:Y IR:Y"
                echo "$banner" | grep -q '(test)' && _problems="$_problems неожиданный videotestsrc"
                if grep -q -- 'No cameras.*videotestsrc fallback' "$log" 2>/dev/null; then
                    _problems="$_problems неожиданный fallback"
                fi
                ;;
            TV_ONLY)
                echo "$banner" | grep -q 'TV:Y' && echo "$banner" | grep -q 'IR:N' \
                    || _problems="$_problems ожидалось TV:Y IR:N"
                echo "$banner" | grep -q '(test)' && _problems="$_problems неожиданный videotestsrc"
                ;;
            IR_ONLY)
                echo "$banner" | grep -q 'TV:N' && echo "$banner" | grep -q 'IR:Y' \
                    || _problems="$_problems ожидалось TV:N IR:Y"
                echo "$banner" | grep -q '(test)' && _problems="$_problems неожиданный videotestsrc"
                ;;
            NO_CAM)
                grep -q -- 'No cameras.*videotestsrc fallback' "$log" 2>/dev/null \
                    || _problems="$_problems нет fallback-маркера"
                echo "$banner" | grep -q '(test)' || _problems="$_problems нет (test) в баннере"
                grep -q -- 'video_init timeout IGNORED: synthetic videotestsrc mode' "$log" 2>/dev/null \
                    || msg "  [WARN] нет маркера 'video_init timeout IGNORED: synthetic...' (зависит от тайминга)"
                ;;
        esac
        msg "  баннер: ${banner:-<нет>}"
    fi

    if [ -z "$_problems" ]; then
        msg "  [PASS] $sc: маркеры в норме"
        PASS_CNT=$((PASS_CNT + 1))
        _status=PASS; _comment="маркеры в норме"
    else
        msg "  [FAIL] $sc:$_problems"
        FAIL_CNT=$((FAIL_CNT + 1))
        _status=FAIL; _comment="$(printf '%s' "$_problems" | sed 's/^ //')"
    fi
    RESULT_LINES="${RESULT_LINES}$(printf '%-10s %-6s %-6s %-12s %-6s %s' "$sc" "$tv" "$ir" "$ENCODER_PLUGIN" "$_status" "$_comment")\n"
done

# ---------------------------------------------------------------------------
msg ""
msg "================ ИТОГОВАЯ ТАБЛИЦА ================"
{
    printf '%-10s %-6s %-6s %-12s %-6s %s\n' СЦЕНАРИЙ TV ИК ЭНКОДЕР СТАТУС КОММЕНТАРИЙ
    printf '%b' "$RESULT_LINES"
} | tee "$SUMMARY" 2>/dev/null
msg ""
msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"
msg "Артефакты: $OUT_DIR (отчёт: $SUMMARY)"
if [ "$FAIL_CNT" -gt 0 ]; then
    msg "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi
msg "РЕЗУЛЬТАТ: OK"
exit 0
