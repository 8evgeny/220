# Ранбук: сопровождение и проверка автомата сопровождения

Цель: за **один сеанс на плате** получить ответы на 4 вопроса — стабильность, скорость,
количество кадров, тайминги выхода координат. Все пороги взяты из `TEST_PLAN.md`
(HW-07, HW-25, HW-26, HW-32/33) и `ANALYSIS.md`.

Расширенный блок кейсов именно по автомату сопровождения — **HW-35…HW-48** в
`TEST_PLAN.md` раздел 9.1: захват, точность, маневр, scale, окклюзия, WIDE/TELE,
TV vs ИК, VISCA, ROI_EXT, prepare score, NaN, ГСП-off, компенсация дрейфа,
насыщение привода. Ранбук ниже описывает базовые замеры; для полного блока
используйте соответствующие кейсы из 9.1.

---

## 0. Подготовка (5 минут)

```bash
cd /home/adlab/goen220/Software/tests/hardware   # или куда скопировали
cp /path/to/config.ini /tmp/hw_known_good.ini
sha256sum /tmp/hw_known_good.ini > /tmp/hw_known_good.sha256
chmod +x *.sh
```

Убедиться, что цель видна в кадре и трекер её держит (иначе метки `[PLATFORM]` не пойдут):

```bash
journalctl -u qgst-goen220 -n 200 | grep -E 'Tracker|TrShWrapper|ok_match'
```

Должны быть `[Tracker] ... enabled`, а в телеметрии — ненулевые `cx/cy`.
Если захвата нет — сначала целеуказание, затем переходить к замерам.

---

## 1. Стабильность и базовые метки (HW-01/HW-04/HW-05)

```bash
AGE_SECONDS=60 ./hw_smoke.sh
journalctl -u qgst-goen220 -n 400 | grep -E 'Watchdog|signal: -100|Segfault|Pipeline parse error'
```

**PASS:** `hw_smoke.sh` rc=0, нет FAIL, нет `signal: -100`, нет Segfault,
`[Watchdog]` не чаще 1 рестарта за 60 с.

---

## 2. Количество кадров и дедупликация (HW-25)

```bash
CAMERA_FPS=60 ./hw_tracking_probe.sh COLLECT_SECONDS=20
CAMERA_FPS=25 ./hw_tracking_probe.sh COLLECT_SECONDS=20
```

Скрипт считает частоту обработок трекера и сравнивает с `CAMERA_FPS`.

| processing/camera | Вердикт | Что делать |
|---|---|---|
| ≤ 1,05 | PASS | — |
| 1,05 … 2 | WARN | проверить `frameId`/videorate, повторить замер |
| > 2 | FAIL | дублирование кадров: вернуться к `TRK-01`, проверить `Tracker_FPS` и `frameId` |

**Ожидаемые числа:** при 25 Гц ≈ 25 обработок/с (не 100–250, как до исправления),
при 60 Гц ≈ 60/с, `frameId` монотонный.

---

## 3. Скорость и задержка выхода координат (HW-07)

```bash
./measure_latency.sh COLLECT_SECONDS=20
cat /tmp/hw_latency/latency_report_*.txt | tail -40
```

| Метрика | Порог | Комментарий |
|---|---|---|
| avg `onTrackerSpeed − updateTrackerObject` | < 80 мс | ориентир 10–60 мс |
| max задержки | < 120 мс | >120 — расследовать main-thread/event loop |
| p95 | < 100 мс | new in runbook |
| частота `onTrackerSpeed` | ≈ 50 Гц при `Step_MS=20` (±15 %) | >80/с — WARN по UART |
| доля нулевых `(cx,cy)` | < 5 % | больше — потеря захвата |
| `max|Δpitch|`, `max|Δyaw|` | фиксируется в отчёт | рывки при смене Step_MS |

---

## 3.1 Контроль результата на выходе ГСП UART (HW-49) — самый важный

Qt-логи показывают, что контур *посчитал* скорость. Байты на UART подтверждают, что она
**ушла на платформу**. Включать оба ключа при остановленном демоне:

```bash
# GyroPlatform.UART_Debug=true   → RAW TX/RX в лог
# GyroPlatform.Trace_Speed_Cmd=true → Qt-метки наTrackerSpeed для сравнения
systemctl restart qgst-goen220
# ... захватить цель, подержать 20 с ...
journalctl -u qgst-goen220 -n 20000 > /tmp/hw_uart/source.log
LOG_FILE=/tmp/hw_uart/source.log EXPECTED_RATE=50 ./hw_uart_bytes.sh
```

Скрипт декодирует кадры VDB (`cmd=0x00`, `dst.func=0x03`, 8 Б payload = `float32 yaw` +
`float32 pitch`, CRC8 poly `0x31`/init `0xFF`) и печатает:

| Метрика | Порог |
|---|---|
| CRC8 / длина / NaN | 0 / 0 / 0 |
| Частота CONTROL_SPEED | ≈1000/Step_MS ±15 % (50 или 100 Гц) |
| `max|байт − Qt onTrackerSpeed|` | ≤ 0,01 °/с |

Локальная проверка на синтетике: 100 кадров → CRC 0, частота 50,5/с, расхождение с Qt-логом 0,0000 → **PASS**; при битой CRC/длине → **FAIL** (rc=1).

⚠ `UART_Debug` переопределяет тайминги на 500/1000 мс — это **не штатный** режим,
используйте его только для sniff'инга байт и обязательно верните конфиг.

---

## 4. Матрица частот (HW-26)

```bash
./measure_latency.sh --matrix COLLECT_SECONDS=20
```

Прогон 4 комбинаций при остановленном демоне:

| Step_MS | Tracker_FPS | Частота команд | Задержка | Риск |
|---|---|---|---|---|
| 20 | 25 | ~50 Гц | базовая | — |
| 20 | 60 | ~50 Гц | базовая | кадров больше, PID тот же |
| 10 | 25 | ~100 Гц | не должна ухудшиться | Ki/Kd удваиваются (PID без dt) |
| 10 | 60 | ~100 Гц | не должна ухудшиться | то же + рывки |

**Интерпретация:** `Tracker_FPS` влияет только на частоту кадров трекера, **не** на частоту
PID. Если при `Step_MS=10` выросли `max|Δpitch|` — это подтверждение отсутствия `dt`;
решение — пересчитать Ki/Kd или ввести `dt` (отдельная задача).

---

## 5. Нагрузка (HW-32/33)

```bash
PID=$(pgrep -f qgst-goen220 | head -1)
ps -o rss=,vsz=,nlwp= -p $PID
ls /proc/$PID/fd | wc -l
./hw_uart_load.sh
```

Пороги: CPU+ISP ≤70 % ядра при 60 к/с, RSS ≤+10 % за 30 мин, fd ±5, потоки ±2,
загрузка UART <30 % (сейчас ~12 % при 50 мс/30 мс), `drop=0`.

---

## 6. Сравнение с моделью (HW-34)

```bash
cd ../qemu
TRACKER_STUB_DIR="$PWD/fake_hw/shadow/tracker_stub" USE_FAKE_HW=1 ./run_user.sh
./smoke_expect.sh
# реальная либа под PoCL:
source /tmp/opencode/pocl_verify/env.sh   # или ./fake_hw/setup_pocl_icd.sh
USE_FAKE_HW=1 ./run_user.sh               # БЕЗ TRACKER_STUB_DIR
```

Модель подтверждает логику (старт, конфиг, OpenCL-вызовы), **но не тайминги**.
Любые FPS/латентности из QEMU не принимаются как доказательство для P0/P1.

---

## 7. Итоговая таблица для отчёта

| Кейс | Результат | Ключевое число | Статус |
|---|---|---|---|
| HW-01/04/05 | smoke | — | PASS/FAIL |
| HW-25 | processing/camera | 1.0x | PASS/FAIL |
| HW-49 | UART TX байты | CRC 0, частота __/с, Δ Qt-лог __ | PASS/FAIL |
| HW-07 | avg/max latency | __ / __ мс | PASS/FAIL |
| HW-07 | cmd rate | __ /с | PASS/WARN |
| HW-26 | Step_MS×FPS | 4 отчёта | PASS/FAIL |
| HW-32/33 | CPU/RSS/fd | __ / __ / __ | PASS/FAIL |
| HW-34 | parity | логи совпали, тайминги — нет | PASS |

---

## Эскалация

- `signal: -100` → `CRASH_ANALYSIS.md` + `REVIEW_R1.md` (гонка GSP/UART).
- `processing/camera >2` → `TRK-01` (frameId), `Tracker_FPS`, videorate.
- avg latency >80 мс → проверить main-thread event loop, частоту опроса
  (сейчас `1000/Tracker_FPS`), очередь queued-сигналов (200/с при 100 Гц).
- Рывки при `Step_MS=10` → PID без `dt`, нужна перекалибровка Ki/Kd.
- Перегрузка UART → `GyroPlatform.Status_Poll_MS` (сейчас 50 мс), >30 % — WARN.
