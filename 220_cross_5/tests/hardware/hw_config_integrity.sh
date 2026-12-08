#!/usr/bin/env bash
# hw_config_integrity.sh — проверка config.ini ПОСЛЕ работы демона (HW-09).
#
# Проверяет:
#   1) дубли ключей (awk), секции, inline-комментарии (QSettings их не понимает);
#   2) наличие и допустимые диапазоны «новых» ключей:
#        Network.Telemetry_Period_MS  10..1000
#        TrackerControl.Tracker_FPS   0..120
#        TrackerControl.Step_MS       5..200
#        MPEG-TS.Encoder_Plugin       mpph265enc | x265enc | openh264enc
#        Telemetry.Angle_Mode         unsigned | signed
#   3) отсутствие «урезанного» файла (size > 0, последний байт — перевод строки);
#   4) сравнение с эталоном Software/prebuild/config.ini (diff -> артефакт).
#
# Переменные окружения:
#   CONFIG_FILE=/path/to/config.ini    проверяемый файл (иначе поиск по списку)
#   REFERENCE_FILE=/path/to/config.ini эталон (по умолчанию Software/prebuild/config.ini)
#   LOG_FILE=/path/to/log              необязательно: строки [CFG]/config из лога демона
#   OUT_DIR=/tmp/hw_config_integrity   артефакты
#
# Код возврата: 0 — FAIL нет; 1 — есть FAIL.

export LC_ALL=C

msg() { printf '%s\n' "$*"; }
have() { command -v "$1" >/dev/null 2>&1; }

CONFIG_FILE="${CONFIG_FILE:-}"
REFERENCE_FILE="${REFERENCE_FILE:-}"
LOG_FILE="${LOG_FILE:-}"
OUT_DIR="${OUT_DIR:-/tmp/hw_config_integrity}"
HERE="$(cd "$(dirname "$0")" 2>/dev/null && pwd)"

PASS_CNT=0; FAIL_CNT=0; WARN_CNT=0
TS="$(date '+%Y%m%d_%H%M%S' 2>/dev/null || echo unknown)"
mkdir -p "$OUT_DIR" 2>/dev/null
REPORT="$OUT_DIR/config_integrity_report_${TS}.txt"
DUPS="$OUT_DIR/duplicate_keys_${TS}.txt"
INLINE="$OUT_DIR/inline_comments_${TS}.txt"
DIFF="$OUT_DIR/config_diff_${TS}.txt"
: > "$REPORT" 2>/dev/null

report() {
    msg "$*"
    printf '%s\n' "$*" >> "$REPORT" 2>/dev/null
}
section() { report ""; report "=== $* ==="; }
pass() { PASS_CNT=$((PASS_CNT + 1)); report "[PASS] $*"; }
fail() { FAIL_CNT=$((FAIL_CNT + 1)); report "[FAIL] $*"; }
warn() { WARN_CNT=$((WARN_CNT + 1)); report "[WARN] $*"; }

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

find_reference() {
    local c
    [ -n "$REFERENCE_FILE" ] && [ -f "$REFERENCE_FILE" ] && return 0
    for c in \
        "$HERE/../../prebuild/config.ini" \
        "$PWD/Software/prebuild/config.ini" \
        ./Software/prebuild/config.ini \
        ./prebuild/config.ini
    do
        if [ -f "$c" ]; then REFERENCE_FILE="$c"; return 0; fi
    done
    return 1
}

# get_value <key> — ДЕЙСТВУЮЩЕЕ значение ключа (последнее, т.к. QSettings
# при дублях берёт последнее; сами дубли диагностируются отдельно).
get_value() {
    awk -v k="$1" '
        /^[[:space:]]*($|[#;])/ { next }
        /^[[:space:]]*\[/ { next }
        {
            eq = index($0, "=")
            if (eq == 0) next
            key = substr($0, 1, eq-1)
            gsub(/^[[:space:]]+|[[:space:]]+$/, "", key)
            if (key == k) {
                v = substr($0, eq+1)
                gsub(/^[[:space:]]+|[[:space:]]+$/, "", v)
                found = 1
            }
        }
        END { if (found) print v }
    ' "$CONFIG_FILE" 2>/dev/null
}

check_numeric() {
    local key="$1" lo="$2" hi="$3" v
    v="$(get_value "$key")"
    if [ -z "$v" ]; then
        fail "$key: ключ ОТСУТСТВУЕТ (ожидается $lo..$hi)"
        return
    fi
    case "$v" in
        ''|*[!0-9]*) fail "$key=$v: не число (ожидается $lo..$hi)" ;;
        *)
            if [ "$v" -lt "$lo" ] || [ "$v" -gt "$hi" ]; then
                fail "$key=$v: вне диапазона $lo..$hi"
            else
                pass "$key=$v (диапазон $lo..$hi)"
            fi
            ;;
    esac
}

check_enum() {
    local key="$1" allowed="$2" v ok=0 a
    v="$(get_value "$key")"
    if [ -z "$v" ]; then
        fail "$key: ключ ОТСУТСТВУЕТ (ожидается: $allowed)"
        return
    fi
    for a in $allowed; do [ "$v" = "$a" ] && ok=1; done
    if [ "$ok" -eq 1 ]; then
        pass "$key=$v (допустимо: $allowed)"
    else
        fail "$key=$v: недопустимое значение (ожидается: $allowed)"
    fi
}

# ---------------------------------------------------------------------------
section "Файл конфигурации"
if ! find_config; then
    fail "config.ini не найден; задайте CONFIG_FILE=/path/to/config.ini"
    report "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi
report "Проверяемый файл: $CONFIG_FILE"
if ! find_reference; then
    warn "эталон Software/prebuild/config.ini не найден; сравнение пропущено"
    REFERENCE_FILE=""
fi
[ -n "$REFERENCE_FILE" ] && report "Эталон: $REFERENCE_FILE"

SIZE=0
if [ -r "$CONFIG_FILE" ]; then
    SIZE="$(wc -c < "$CONFIG_FILE" 2>/dev/null)"
    case "$SIZE" in ''|*[!0-9]*) SIZE=0 ;; esac
    if [ "$SIZE" -gt 0 ]; then
        pass "размер файла: $SIZE байт"
    else
        fail "файл пуст (size=0)"
    fi
    # Последний байт должен быть \n: tail -c 1 | wc -l даёт 1 только для перевода строки.
    if have tail && have wc; then
        LAST_NL="$(tail -c 1 "$CONFIG_FILE" 2>/dev/null | wc -l 2>/dev/null)"
        case "$LAST_NL" in ''|*[!0-9]*) LAST_NL=0 ;; esac
        if [ "$LAST_NL" -eq 1 ]; then
            pass "файл заканчивается переводом строки"
        else
            fail "файл ОБРЕЗАН: нет завершающего перевода строки"
        fi
    else
        warn "нет tail/wc — проверка завершающего перевода строки пропущена"
    fi
else
    fail "файл $CONFIG_FILE недоступен для чтения"
fi

# ---------------------------------------------------------------------------
section "Структура: секции, дубли, inline-комментарии"
if grep -Eq '^[[:space:]]*\[General\]' "$CONFIG_FILE" 2>/dev/null; then
    pass "секция [General] присутствует"
else
    fail "секция [General] ОТСУТСТВУЕТ"
fi
SECTIONS="$(awk '/^[[:space:]]*\[/ { gsub(/[[:space:]]/, ""); printf "%s ", $0 }' "$CONFIG_FILE" 2>/dev/null)"
report "Найденные секции: ${SECTIONS:-<нет>}"
if [ -z "$SECTIONS" ]; then
    fail "не найдено ни одной секции [..] — QSettings не прочитает ключи"
fi

awk '
    /^[[:space:]]*($|[#;])/ { next }
    /^[[:space:]]*\[/ { next }
    {
        eq = index($0, "=")
        if (eq == 0) { printf "NOEQ|%d|%s\n", NR, $0; next }
        key = substr($0, 1, eq-1)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", key)
        n[key]++
        lines[key] = lines[key] " " NR
    }
    END { for (k in n) if (n[k] > 1) printf "DUP|%s|%s\n", k, lines[k] }
' "$CONFIG_FILE" > "$DUPS" 2>/dev/null

if [ -s "$DUPS" ]; then
    while IFS='|' read -r kind key lines; do
        case "$kind" in
            DUP)  fail "дубли ключа '$key' в строках:$lines (QSettings возьмёт последний)" ;;
            NOEQ) fail "строка $key без '=' (возможно, повреждение файла): $lines" ;;
        esac
    done < "$DUPS"
else
    pass "дубли ключей не найдены"
fi

awk '
    /^[[:space:]]*($|[#;])/ { next }
    /^[[:space:]]*\[/ { next }
    {
        eq = index($0, "=")
        if (eq == 0) next
        tail = substr($0, eq+1)
        if (match(tail, /[#;]/)) printf "%d|%s\n", NR, $0
    }
' "$CONFIG_FILE" > "$INLINE" 2>/dev/null

if [ -s "$INLINE" ]; then
    while IFS='|' read -r ln text; do
        fail "inline-комментарий в строке $ln: $text (QSettings включит '#'/';' в значение)"
    done < "$INLINE"
else
    pass "inline-комментариев нет (полнострочные '#'/';' допустимы)"
fi

# ---------------------------------------------------------------------------
section "Обязательные ключи и диапазоны"
check_numeric "Network.Telemetry_Period_MS" 10 1000
check_numeric "TrackerControl.Tracker_FPS" 0 120
check_numeric "TrackerControl.Step_MS" 5 200
check_enum "MPEG-TS.Encoder_Plugin" "mpph265enc x265enc openh264enc"
check_enum "Telemetry.Angle_Mode" "unsigned signed"

# ---------------------------------------------------------------------------
section "Сравнение с эталоном"
if [ -n "$REFERENCE_FILE" ] && [ -r "$REFERENCE_FILE" ]; then
    if have diff; then
        diff -u "$REFERENCE_FILE" "$CONFIG_FILE" > "$DIFF" 2>/dev/null
        diff_rc=$?
        if [ "$diff_rc" -eq 0 ]; then
            pass "config.ini идентичен эталону"
        else
            changed="$(grep -Ec '^[+-][^+-]' "$DIFF" 2>/dev/null)"
            case "$changed" in ''|*[!0-9]*) changed=0 ;; esac
            warn "config.ini отличается от эталона: $changed изменённых строк (калибровка/IP — норма) -> $DIFF"
            ref_size="$(wc -c < "$REFERENCE_FILE" 2>/dev/null)"
            case "$ref_size" in ''|*[!0-9]*) ref_size=0 ;; esac
            if [ "$ref_size" -gt 0 ] && [ "$SIZE" -gt 0 ] && [ "$SIZE" -lt $((ref_size / 2)) ]; then
                fail "размер $SIZE байт < 50% эталона ($ref_size) — похоже на обрезанный файл"
            fi
        fi
    else
        warn "diff отсутствует — сравнение с эталоном пропущено"
    fi
    # Все ключи эталона должны присутствовать в проверяемом конфиге.
    missing=0
    for k in $(awk '
        /^[[:space:]]*($|[#;])/ { next }
        /^[[:space:]]*\[/ { next }
        { eq=index($0,"="); if (!eq) next; key=substr($0,1,eq-1); gsub(/^[[:space:]]+|[[:space:]]+$/,"",key); print key }
    ' "$REFERENCE_FILE" 2>/dev/null | sort -u); do
        [ -z "$(get_value "$k")" ] && { warn "ключ эталона отсутствует в config.ini: $k"; missing=$((missing + 1)); }
    done
    [ "$missing" -eq 0 ] && pass "все ключи эталона присутствуют"
fi

# ---------------------------------------------------------------------------
section "Следы записи конфига демоном (необязательно)"
if [ -n "$LOG_FILE" ] && [ -r "$LOG_FILE" ]; then
    hits="$(grep -Ec '\[CFG\]|config.ini|saveSettings|writeSetting' "$LOG_FILE" 2>/dev/null)"
    case "$hits" in ''|*[!0-9]*) hits=0 ;; esac
    report "Строк о записи настроек в логе: $hits"
    [ "$hits" -gt 0 ] && grep -E '\[CFG\]|config.ini|saveSettings|writeSetting' "$LOG_FILE" | tail -n 10 >> "$REPORT" 2>/dev/null
else
    report "LOG_FILE не задан — раздел информационный"
fi

# ---------------------------------------------------------------------------
report ""
report "PASS=$PASS_CNT FAIL=$FAIL_CNT WARN=$WARN_CNT"
report "Артефакты: $OUT_DIR (отчёт: $REPORT)"
if [ "$FAIL_CNT" -gt 0 ]; then
    report "РЕЗУЛЬТАТ: FAIL"
    exit 1
fi
report "РЕЗУЛЬТАТ: OK"
exit 0
