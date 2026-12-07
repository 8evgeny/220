#!/usr/bin/env bash
# run_flags_smoke.sh — автоматический smoke-тест режимов скорости/точности (A1/A2/A3).
#
# Проверяет, что флаги TrackerControl.* применяются и не ломают запуск демона
# под qemu-user: для каждого режима готовится отдельный config.ini, запускается
# run_user.sh + smoke_expect.sh, затем выполняются жёсткие проверки лога.
#
#   ./run_flags_smoke.sh                 # оба режима: default, fast
#   ./run_flags_smoke.sh fast            # только fast
#   OUT_DIR=/tmp/my_flags ./run_flags_smoke.sh default fast
#
# Переменные: OUT_DIR (по умолчанию /tmp/qemu_flags_smoke), RUN_TIMEOUT (20),
# TRACKER_STUB_DIR (fake_hw/shadow/tracker_stub), BASE_CFG, SYSROOT, QT_STAGE,
# QEMU_AARCH64. Код возврата: 0 — все режимы PASS, 1 — есть FAIL, 2 — ошибка
# подготовительного этапа (нет скрипта/конфига/заглушки).
#
# Искомые строки (см. README.md):
#   "TrackerControl flags: useDtPid= ... eventDrivenStep= ..."  (GyroPlatformHandler.cpp)
#   "GSP UART timings applied: statusPollMs= 50 ..."             (main_app.cpp)
#   "Tracker coordinate poll period: 2 ms (config: ...)"        (main_app.cpp)
#   "MPEG-TS: RTP/UDP | TV:Y(test) IR:Y(test) ..."               (gst_wrapper.cpp)

set -uo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

BASE_CFG="${BASE_CFG:-$SCRIPT_DIR/fake_hw/config.ini}"
RUN_USER="$SCRIPT_DIR/run_user.sh"
SMOKE="$SCRIPT_DIR/smoke_expect.sh"
OUT_DIR="${OUT_DIR:-/tmp/qemu_flags_smoke}"
RUN_TIMEOUT="${RUN_TIMEOUT:-20}"
TRACKER_STUB_DIR="${TRACKER_STUB_DIR:-$SCRIPT_DIR/fake_hw/shadow/tracker_stub}"
# Предсобранный GStreamer registry: без него scanner под qemu не успевает
# обойти плагины за RUN_TIMEOUT=20 и приложение не выходит в main().
GST_REGISTRY_SEED="${GST_REGISTRY_SEED:-$SCRIPT_DIR/.run/user/registry/gstreamer-1.0.registry}"

# ВАЖНО: QEMU_LOG — служебная переменная qemu-user (список элементов -d).
# Если передать в ней путь к файлу, qemu печатает help и падает с rc=1.
# Поэтому её НЕ задаём: run_user.sh сам пишет лог в RUN_DIR/<bin>.stderr.log,
# а у каждого режима свой RUN_DIR.
unset QEMU_LOG

usage() {
    sed -n '2,17p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

die() {
    printf '[flags] ПОДГОТОВКА: %s\n' "$*" >&2
    exit 2
}

# ── аргументы ───────────────────────────────────────────────────────────────
MODES=()
for arg in "$@"; do
    case "$arg" in
        -h|--help) usage; exit 0 ;;
        default|fast)
            # убираем повторы, сохраняя порядок
            seen=0
            for m in "${MODES[@]}"; do [[ "$m" == "$arg" ]] && seen=1; done
            (( seen )) || MODES+=("$arg")
            ;;
        *)
            printf '[flags] неизвестный режим: %s (ожидается default|fast)\n' "$arg" >&2
            usage >&2
            exit 2
            ;;
    esac
done
if (( ${#MODES[@]} == 0 )); then
    MODES=(default fast)
fi

# ── преflight ───────────────────────────────────────────────────────────────
for f in "$BASE_CFG" "$RUN_USER" "$SMOKE"; do
    [[ -f "$f" ]] || die "нет файла: $f"
done
[[ -r "$BASE_CFG" ]] || die "нет доступа к конфигу: $BASE_CFG"
[[ -d "$TRACKER_STUB_DIR" ]] || die "нет TRACKER_STUB_DIR: $TRACKER_STUB_DIR (сначала fake_hw/build_tracker_stub.sh)"
[[ -f "$TRACKER_STUB_DIR/lib_trac_tmml_8_CL.so" ]] || \
    die "в TRACKER_STUB_DIR нет lib_trac_tmml_8_CL.so: $TRACKER_STUB_DIR"
[[ "$RUN_TIMEOUT" =~ ^[0-9]+$ ]] && (( RUN_TIMEOUT > 0 )) || \
    die "RUN_TIMEOUT должен быть положительным числом, получено: $RUN_TIMEOUT"

mkdir -p "$OUT_DIR" || die "не удалось создать OUT_DIR: $OUT_DIR"
printf '[flags] OUT_DIR     : %s\n' "$OUT_DIR"
printf '[flags] BASE_CFG    : %s\n' "$BASE_CFG"
printf '[flags] STUB_DIR    : %s\n' "$TRACKER_STUB_DIR"
printf '[flags] RUN_TIMEOUT : %s s\n' "$RUN_TIMEOUT"
printf '[flags] режимы      : %s\n' "${MODES[*]}"

# ── подготовка конфига ──────────────────────────────────────────────────────
# Добавить или ЗАМЕНИТЬ ключ в INI (аккуратно к комментариям и пробелам вокруг =).
set_cfg_key() {
    local file="$1" key="$2" val="$3"
    awk -v key="$key" -v val="$val" '
        {
            t = $0
            sub(/^[[:space:]]+/, "", t)
            p = index(t, "=")
            if (p > 0) {
                lhs = substr(t, 1, p - 1)
                sub(/[[:space:]]+$/, "", lhs)
                if (lhs == key) {
                    if (!done) { print key "=" val; done = 1 }
                    next
                }
            }
            print
        }
        END { if (!done) print key "=" val }
    ' "$file" > "$file.tmp" && mv -f "$file.tmp" "$file"
}

prepare_config() {
    local mode="$1" dst="$2"
    cp -f -- "$BASE_CFG" "$dst"
    if [[ "$mode" == "fast" ]]; then
        # Полные имена ключей: SettingsManager читает их с префиксом TrackerControl.
        set_cfg_key "$dst" "TrackerControl.Use_Dt_PID"      "true"
        set_cfg_key "$dst" "TrackerControl.Use_Velocity_FF" "true"
        set_cfg_key "$dst" "TrackerControl.Use_TwoDOF"      "true"
        set_cfg_key "$dst" "TrackerControl.Event_Driven_Step" "true"
        set_cfg_key "$dst" "TrackerControl.Poll_Fast_MS"    "2"
    fi
    # default: конфиг копируется как есть — в fake_hw/config.ini этих ключей нет,
    # значит QSettings даёт false×4 и Poll_Fast_MS=10 (старое поведение).
}

# ── проверки лога ───────────────────────────────────────────────────────────
MODE_FAIL=0
LOG=""

check_present() {
    local name="$1" pattern="$2" out
    if out="$(grep -nE -m1 -- "$pattern" "$LOG" 2>/dev/null)"; then
        printf '  PASS  %-42s %s\n' "$name" "${out:0:170}"
    else
        printf '  FAIL  %-42s нет совпадения: %s\n' "$name" "$pattern"
        MODE_FAIL=1
    fi
}

# Регистронезависимый поиск запрещённых маркеров; EXPECT=0.
check_absent_i() {
    local name="$1" pattern="$2" n
    n="$(grep -ciE -- "$pattern" "$LOG" 2>/dev/null || true)"
    if [[ "$n" =~ ^[0-9]+$ ]] && (( n == 0 )); then
        printf '  PASS  %-42s 0 вхождений\n' "$name"
    else
        printf '  FAIL  %-42s найдено: %s вхождений (%s)\n' "$name" "$n" \
            "$(grep -niE -m1 -- "$pattern" "$LOG" 2>/dev/null | head -c 170)"
        MODE_FAIL=1
    fi
}

# ── прогон режимов ──────────────────────────────────────────────────────────
declare -A RESULT CHECKS

for mode in "${MODES[@]}"; do
    MODE_FAIL=0
    cfg="$OUT_DIR/config_${mode}.ini"
    run_dir="$OUT_DIR/run_${mode}"
    log="$run_dir/qgst-goen220.stderr.log"

    # Горячий registry: копируем в ран-дир до запуска (run_user.sh сам его
    # создаёт, но пустой scanner под qemu не укладывается в 20 с).
    mkdir -p "$run_dir/registry"
    if [[ -r "$GST_REGISTRY_SEED" ]]; then
        cp -f -- "$GST_REGISTRY_SEED" "$run_dir/registry/gstreamer-1.0.registry"
    else
        printf '  ВНИМАНИЕ: нет seed-registry %s — первый запуск может не уложиться в RUN_TIMEOUT\n' \
            "$GST_REGISTRY_SEED"
    fi
    run_out="$OUT_DIR/${mode}.run.out"
    smoke_out="$OUT_DIR/${mode}.smoke.out"
    LOG="$log"

    printf '\n=== [%s] подготовка конфига ===\n' "$mode"
    prepare_config "$mode" "$cfg"
    if [[ "$mode" == "fast" ]]; then
        grep -nE '^TrackerControl\.(Use_Dt_PID|Use_Velocity_FF|Use_TwoDOF|Event_Driven_Step|Poll_Fast_MS)=' "$cfg"
    else
        printf '  (копия fake_hw/config.ini без изменений; флаги QSettings = false, Poll_Fast_MS = 10)\n'
    fi

    printf '\n=== [%s] запуск: run_user.sh, затем smoke_expect.sh ===\n' "$mode"
    CONFIG_INI="$cfg" \
    TRACKER_STUB_DIR="$TRACKER_STUB_DIR" \
    USE_FAKE_HW=1 \
    RUN_TIMEOUT="$RUN_TIMEOUT" \
    RUN_DIR="$run_dir" \
        "$RUN_USER" > "$run_out" 2>&1
    RUN_RC=$?
    printf '  run_user.sh exit=%d (124/130/137 = ожидаемый kill по RUN_TIMEOUT)\n' "$RUN_RC"
    printf '  лог: %s\n' "$log"
    printf '  вывод запуска (первые 6 строк):\n'
    sed -n '1,6p' "$run_out" | sed 's/^/    | /'

    # tee из run_user.sh работает в подпроцессе — даем ему сбросить буфер.
    sleep 1
    if [[ ! -s "$log" ]]; then
        printf '  FAIL  %-42s лог пуст/отсутствует: %s\n' 'лог запуска' "$log"
        MODE_FAIL=1
    fi

    printf '\n=== [%s] smoke_expect.sh ===\n' "$mode"
    if "$SMOKE" "$log" > "$smoke_out" 2>&1; then
        printf '  PASS  %-42s smoke_expect.sh\n' 'smoke'
    else
        printf '  FAIL  %-42s smoke_expect.sh\n' 'smoke'
        MODE_FAIL=1
    fi
    sed 's/^/    | /' "$smoke_out"

    printf '\n=== [%s] жёсткие проверки ===\n' "$mode"
    # 124 — таймаут истёк, 130 — процесс вышел по SIGINT, 137 — timeout добил
    # SIGKILL после --kill-after=5s. 139 (SIGSEGV) и прочие — уже сбой.
    if [[ "$RUN_RC" == 0 || "$RUN_RC" == 124 || "$RUN_RC" == 130 || "$RUN_RC" == 137 ]]; then
        printf '  PASS  %-42s exit=%d\n' 'запуск не сломан (rc)' "$RUN_RC"
    else
        printf '  FAIL  %-42s exit=%d\n' 'запуск не сломан (rc)' "$RUN_RC"
        MODE_FAIL=1
    fi

    case "$mode" in
        default) bv=false ;;
        fast)    bv=true  ;;
    esac
    FLAGS_RE="TrackerControl flags:[[:space:]]+useDtPid=[[:space:]]+${bv}[[:space:]]+useVelocityFF=[[:space:]]+${bv}[[:space:]]+useTwoDof=[[:space:]]+${bv}[[:space:]]+eventDrivenStep=[[:space:]]+${bv}([^[:alnum:]_]|$)"
    check_present "флаги ${bv}×4 в логе" "$FLAGS_RE"

    check_absent_i "нет 'Event_Driven_Step=true but Use_Dt_PID=false'" \
        'Event_Driven_Step=true but Use_Dt_PID=false'
    check_absent_i "нет 'pure virtual'" 'pure virtual'
    check_absent_i "нет 'terminate called'" 'terminate called'
    check_absent_i "нет 'Segfault'" 'segfault|segmentation fault'
    check_absent_i "нет 'Pipeline parse error'" 'pipeline parse error'
    check_absent_i "нет 'signal: -100'" 'signal:[[:space:]]*-100'

    check_present "баннер MPEG-TS (пайплайн поднят)" \
        'MPEG-TS:.*TV:Y\(test\)'

    if [[ "$mode" == "fast" ]]; then
        # main_app.cpp: "GSP UART timings applied: statusPollMs= 50 ..."
        check_present "ГСП statusPollMs=50" \
            'statusPollMs=[[:space:]]*50([^0-9]|$)'
        # main_app.cpp: "Tracker coordinate poll period: 2 ms (config: ...)"
        check_present "период опроса координат = 2 ms" \
            'Tracker coordinate poll period:[[:space:]]*2[[:space:]]*ms'
        CHECKS[$mode]='smoke; rc; flags=true×4; no-warning; forbidden=0; banner; statusPollMs=50; poll=2ms'
    else
        CHECKS[$mode]='smoke; rc; flags=false×4; no-warning; forbidden=0; banner'
    fi

    if (( MODE_FAIL == 0 )); then
        RESULT[$mode]="PASS"
        printf '\n[%s] РЕЗУЛЬТАТ: PASS\n' "$mode"
    else
        RESULT[$mode]="FAIL"
        printf '\n[%s] РЕЗУЛЬТАТ: FAIL\n' "$mode"
    fi
done

# ── итоговая таблица ────────────────────────────────────────────────────────
printf '\n================ ИТОГ ================\n'
printf '| Режим   | Проверки | Результат |\n'
printf '| ------- | -------- | --------- |\n'
TOTAL_FAIL=0
for mode in "${MODES[@]}"; do
    printf '| %-7s | %-95s | %s |\n' "$mode" "${CHECKS[$mode]}" "${RESULT[$mode]}"
    [[ "${RESULT[$mode]}" == "FAIL" ]] && TOTAL_FAIL=1
done

printf '\nАртефакты: %s (config_*.ini, *.smoke.out, run_*/qgst-goen220.stderr.log)\n' "$OUT_DIR"
if (( TOTAL_FAIL == 0 )); then
    printf '[flags] FLAGS SMOKE: PASS\n'
    exit 0
fi
printf '[flags] FLAGS SMOKE: FAIL — см. FAIL-строки выше\n'
exit 1
