#!/usr/bin/env bash
# hw_smoke.sh — базовая smoke-проверка демона qgst-goen220 на реальной плате RK3588.
#
# Что делает:
#   1) смотрит /dev/video* и ожидаемые узлы камер (TV / ИК / ISP);
#   2) проверяет статус сервисов isp-goen220 и демона (systemd или SysV service);
#   3) находит PID демона (pgrep, при отсутствии — обход /proc);
#   4) убеждается, что процесс жив >= AGE_SECONDS секунд;
#   5) читает логи journalctl (или LOG_FILE) и ищет "signal: -100" и ключевые маркеры;
#   6) проверяет UDP/TCP-порты через ss / netstat / /proc/net/{udp,tcp}.
#
# Важно: скрипт НЕ использует set -e и не падает, если какой-то инструмент
# отсутствует. Отсутствующие проверки дают WARN, не критичные сбои — FAIL.
#
# Переопределение под стенд (env):
#   ISP_SERVICE=isp-goen220  DAEMON_SERVICE=qgst-goen220  DAEMON_NAME=qgst-goen220
#   AGE_SECONDS=10  LOG_LINES=200  LOG_FILE=/var/log/goen220.log
#   TV_DEV=/dev/video0  IR_DEV=/dev/video11  ISP_DEV=/dev/video31
#   UDP_PORTS="52516 5016"  TCP_PORTS="52516"
#   OUT_DIR=/tmp/hw_smoke
#
# Код возврата: 0 — нет FAIL; 1 — есть FAIL. WARN не влияют на код возврата.

# C-локаль: стабильный разбор чисел/времени в awk и одинаковый формат дат.
export LC_ALL=C

ISP_SERVICE="${ISP_SERVICE:-isp-goen220}"
DAEMON_SERVICE="${DAEMON_SERVICE:-qgst-goen220}"
DAEMON_NAME="${DAEMON_NAME:-qgst-goen220}"
AGE_SECONDS="${AGE_SECONDS:-10}"
LOG_LINES="${LOG_LINES:-200}"
LOG_FILE="${LOG_FILE:-}"
TV_DEV="${TV_DEV:-/dev/video0}"
IR_DEV="${IR_DEV:-/dev/video11}"
ISP_DEV="${ISP_DEV:-/dev/video31}"
UDP_PORTS="${UDP_PORTS:-52516 5016}"
TCP_PORTS="${TCP_PORTS:-52516}"
OUT_DIR="${OUT_DIR:-/tmp/hw_smoke}"

PASS_CNT=0
FAIL_CNT=0
WARN_CNT=0
TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
mkdir -p "$OUT_DIR" 2>/dev/null

have() { command -v "$1" >/dev/null 2>&1; }

msg() { printf '%s\n' "$*"; }

pass() { PASS_CNT=$((PASS_CNT + 1)); msg "[PASS] $*"; }
fail() { FAIL_CNT=$((FAIL_CNT + 1)); msg "[FAIL] $*"; }
warn() { WARN_CNT=$((WARN_CNT + 1)); msg "[WARN] $*"; }

section() { msg ""; msg "=== $* ==="; }

# ---------------------------------------------------------------------------
# 1. Устройства
# ---------------------------------------------------------------------------
check_dev() {
    local dev="$1" label="$2" required="$3"
    if [ -z "$dev" ]; then
        warn "$label: путь не задан"
        return
    fi
    if [ -e "$dev" ]; then
        if [ -r "$dev" ]; then
            pass "$label: $dev присутствует, читается"
        else
            warn "$label: $dev есть, но нет права чтения"
        fi
    else
        if [ "$required" = "1" ]; then
            fail "$label: $dev ОТСУТСТВУЕТ"
        else
            warn "$label: $dev отсутствует (возможно, камера отключена или режим videotestsrc)"
        fi
    fi
}

section "V4L2 устройства"
if have ls; then
    ls -l /dev/video* 2>/dev/null || warn "/dev/video* не найдены"
else
    warn "ls отсутствует, пропуск перечисления /dev/video*"
fi
# TV и ИК могут быть намеренно отключены (тесты HW-02..HW-04), поэтому required=0.
check_dev "$TV_DEV"  "TV (FCB-EV9500M)" 0
check_dev "$IR_DEV"  "ИК (MINI640)"     0
check_dev "$ISP_DEV" "ISP-узел ИК"      0
if have v4l2-ctl; then
    for d in "$TV_DEV" "$IR_DEV" "$ISP_DEV"; do
        [ -e "$d" ] && v4l2-ctl -d "$d" --list-formats-ext 2>/dev/null | head -n 12
    done
else
    warn "v4l2-ctl отсутствует — проверка форматов/частот пропущена"
fi

# ---------------------------------------------------------------------------
# 2. Сервисы
# ---------------------------------------------------------------------------
service_active() {
    local svc="$1"
    if have systemctl; then
        systemctl is-active --quiet "$svc" 2>/dev/null && return 0
        return 1
    fi
    if [ -x /usr/sbin/service ]; then
        /usr/sbin/service "$svc" status >/dev/null 2>&1 && return 0
        return 1
    fi
    return 2
}

check_service() {
    local svc="$1" label="$2"
    if [ -z "$svc" ]; then warn "$label: имя сервиса не задано"; return; fi
    service_active "$svc"
    case $? in
        0) pass "$label: сервис '$svc' активен" ;;
        1) fail "$label: сервис '$svc' НЕ активен" ;;
        *) warn "$label: нет systemctl/service — проверьте вручную" ;;
    esac
}

section "Сервисы"
check_service "$ISP_SERVICE" "ISP"
check_service "$DAEMON_SERVICE" "демон"

# ---------------------------------------------------------------------------
# 3. PID и время жизни процесса
# ---------------------------------------------------------------------------
find_pid() {
    local p cmd comm candidates=""
    if have pgrep; then
        candidates="$(pgrep -f -- "$DAEMON_NAME" 2>/dev/null)"
    elif [ -d /proc ]; then
        for p in /proc/[0-9]*; do
            [ -r "$p/cmdline" ] || continue
            cmd="$(tr '\0' ' ' < "$p/cmdline" 2>/dev/null)" || continue
            case "$cmd" in
                *"$DAEMON_NAME"*) candidates="$candidates ${p##*/}" ;;
            esac
        done
    fi
    # Сначала точное совпадение имени процесса (comm = exec-имя бинарника).
    for p in $candidates; do
        [ -r "/proc/$p/comm" ] || continue
        IFS= read -r comm < "/proc/$p/comm" 2>/dev/null || continue
        if [ -n "$comm" ] && [ "${comm#"$DAEMON_NAME"}" != "$comm" ]; then
            printf '%s\n' "$p"
            return
        fi
    done
    # Затем совпадение в cmdline, но не сам скрипт и не родительский shell
    # (иначе env-переменная с именем демона даёт ложное срабатывание).
    for p in $candidates; do
        [ "$p" = "$$" ] && continue
        [ "$p" = "$PPID" ] && continue
        [ -r "/proc/$p/cmdline" ] || continue
        cmd="$(tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null)" || continue
        case "$cmd" in
            *hw_smoke.sh*|*measure_latency.sh*) continue ;;
            *"$DAEMON_NAME"*) printf '%s\n' "$p"; return ;;
        esac
    done
}

section "Процесс демона"
PID="$(find_pid)"
if [ -n "$PID" ]; then
    pass "найден PID демона: $PID"
    if [ -r "/proc/$PID/cmdline" ]; then
        msg "  cmdline: $(tr '\0' ' ' < "/proc/$PID/cmdline" 2>/dev/null)"
    fi
    AGE="${AGE_SECONDS}"
    case "$AGE" in ''|*[!0-9]*) AGE=10 ;; esac
    if [ "$AGE" -gt 0 ]; then
        alive=1
        i=0
        while [ "$i" -lt "$AGE" ]; do
            if ! kill -0 "$PID" 2>/dev/null || [ ! -d "/proc/$PID" ]; then
                alive=0
                break
            fi
            i=$((i + 1))
            sleep 1
        done
        if [ "$alive" -eq 1 ]; then
            pass "процесс $PID жив >= ${AGE} с (аварийного выхода нет)"
        else
            fail "процесс $PID УМЕР через ${i} с (ожидали ${AGE} с)"
        fi
    fi
else
    fail "процесс демона '$DAEMON_NAME' не найден (pgrep/процессы)"
fi

# ---------------------------------------------------------------------------
# 4. Логи: signal: -100 и диагностические маркеры
# ---------------------------------------------------------------------------
section "Логи"
LOGFILE="$OUT_DIR/journal_${TS}.log"
: > "$LOGFILE" 2>/dev/null
if have journalctl; then
    journalctl --no-pager -n "$LOG_LINES" \
        -u "$DAEMON_SERVICE" -u "$ISP_SERVICE" > "$LOGFILE" 2>/dev/null
    if [ -s "$LOGFILE" ]; then
        pass "journalctl: прочитано $(wc -l < "$LOGFILE" 2>/dev/null) строк -> $LOGFILE"
    else
        warn "journalctl: пустой вывод (units '$DAEMON_SERVICE', '$ISP_SERVICE')"
    fi
else
    warn "journalctl отсутствует"
fi
if [ ! -s "$LOGFILE" ] && [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
    cat "$LOG_FILE" > "$LOGFILE" 2>/dev/null
    [ -s "$LOGFILE" ] && pass "LOG_FILE: прочитан $LOG_FILE"
fi
if [ ! -s "$LOGFILE" ] && [ -r /var/log/syslog ]; then
    grep -E 'qgst|isp-goen220|PLATFORM|CAM CHECK' /var/log/syslog > "$LOGFILE" 2>/dev/null
    [ -s "$LOGFILE" ] && pass "syslog: прочитан /var/log/syslog"
fi

if [ -s "$LOGFILE" ]; then
    if grep -q -- 'signal: -100' "$LOGFILE" 2>/dev/null; then
        fail "в логе есть 'signal: -100' (аварийный handleSignal, тест HW-01..HW-06)"
        grep -n -- 'signal: -100' "$LOGFILE" | tail -n 5
    else
        pass "в логе НЕТ 'signal: -100'"
    fi
    for marker in 'CAM CHECK' 'videotestsrc' 'video_init timeout' 'Watchdog' 'PLATFORM'; do
        cnt="$(grep -c -- "$marker" "$LOGFILE" 2>/dev/null)"
        case "$cnt" in ''|*[!0-9]*) cnt=0 ;; esac
        msg "  маркер '$marker': $cnt"
    done
    if grep -q -- 'CAM CHECK.*FAILED' "$LOGFILE" 2>/dev/null; then
        warn "есть [CAM CHECK] FAILED — сверьтесь с HW-01..HW-06"
    fi
    if grep -q -- 'permission denied\|Device busy\|GST ERROR\|ERROR from sink' "$LOGFILE" 2>/dev/null; then
        warn "в логе есть ошибки GST/UART (permission denied / Device busy / GST ERROR)"
    fi
else
    warn "нет доступного лога — проверка 'signal: -100' пропущена"
fi

# ---------------------------------------------------------------------------
# 5. Порты (UDP / TCP)
# ---------------------------------------------------------------------------
# port_hex — порт в формате /proc/net/{udp,tcp}, 4 шестнадцатеричных цифры.
port_hex() { printf '%04X' "$1" 2>/dev/null; }

udp_listening_proc() {
    local hx; hx="$(port_hex "$1")"
    awk -v h="$hx" 'NR>1 { split($2,a,":"); if (toupper(a[2])==h) { f=1; exit } } END { exit !f }' \
        /proc/net/udp 2>/dev/null
}

tcp_listening_proc() {
    local hx; hx="$(port_hex "$1")"
    awk -v h="$hx" 'NR>1 { split($2,a,":"); if (toupper(a[2])==h && $4=="0A") { f=1; exit } } END { exit !f }' \
        /proc/net/tcp 2>/dev/null
}

check_port() {
    local kind="$1" port="$2"
    case "$port" in ''|*[!0-9]*) warn "некорректный порт '$port'"; return ;; esac
    local found=1
    if [ "$kind" = udp ]; then
        if have ss; then
            ss -lunp 2>/dev/null | awk -v p="$port" '$4 ~ (":" p "$") { f=1; exit } END { exit !f }'
            found=$?
        elif have netstat; then
            netstat -lunp 2>/dev/null | grep -Eq "[:.]${port}[[:space:]]"
            found=$?
        else
            udp_listening_proc "$port"; found=$?
        fi
    else
        if have ss; then
            ss -lntp 2>/dev/null | awk -v p="$port" '$4 ~ (":" p "$") { f=1; exit } END { exit !f }'
            found=$?
        elif have netstat; then
            netstat -lntp 2>/dev/null | grep -Eq "[:.]${port}[[:space:]]"
            found=$?
        else
            tcp_listening_proc "$port"; found=$?
        fi
    fi
    if [ "$found" -eq 0 ]; then
        pass "$kind/$port слушается"
    else
        fail "$kind/$port НЕ слушается"
    fi
}

section "Сетевые порты"
if have ss; then
    ss -lunp > "$OUT_DIR/ss_lunp_${TS}.txt" 2>/dev/null
    msg "  снимок ss -lunp -> $OUT_DIR/ss_lunp_${TS}.txt"
elif have netstat; then
    netstat -lunp > "$OUT_DIR/netstat_lunp_${TS}.txt" 2>/dev/null
else
    warn "нет ss/netstat — используется /proc/net/udp,/proc/net/tcp"
fi
for p in $UDP_PORTS; do check_port udp "$p"; done
for p in $TCP_PORTS; do check_port tcp "$p"; done

# ---------------------------------------------------------------------------
# Итог
# ---------------------------------------------------------------------------
msg ""
msg "================ СВОДКА ================"
msg "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"
msg "Артефакты: $OUT_DIR"
if [ "$FAIL_CNT" -gt 0 ]; then
    msg "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi
msg "РЕЗУЛЬТАТ: OK"
exit 0
