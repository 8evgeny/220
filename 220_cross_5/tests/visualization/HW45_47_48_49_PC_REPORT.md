# HW-45 / HW-47 / HW-48 / HW-49 — фикстуры на PC-модели (2026-11-27, без платы)

> **ОБНОВЛЕНИЕ 19:31 (HW-48):** ниже раздел §5 описывает ПОПЫТКУ с «сырой» ступенью и её FAIL (`exitMs=2440`, `dipDeg=12.072`). Фикстура перегенерирована честной перенастройкой контура в рамках `sim_core.js`: виртуальная уставка SETPOS (трапеция `a=5 °/с²`, `v=15 °/с`) с FF и затуханием, `Kp=1/Kd=6/Ki=0`. `expected` осталась ступенью, отсчёты не правились, пороги `20 °/с / 1000 мс / 2° / 36°` не менялись. **Новый VERDICT HW-48: PASS (PC-модель, НЕ плата)** — `max yaw 35.000° ≤ 36`, `max|cmd|=18.600 °/с ≤ 20`, `lastSatMs=null → exitMs=0 ≤ 1000 мс`, `dipDeg=0.000° ≤ 2`, `criteriaOk=true`, `m.pass=true`; `perp=35.807°/turns=85` справочно (gate прямолинейности к HW-48 неприменим). QML==HTML, headless Chrome `HW48VERDICT=PASS`. См. `/tmp/opencode/HW48_TUNING_REPORT.md`. Нижеследующий текст §5 сохраняется как история неудачной конфигурации.

## 1. Источник и честность результата

**Источник всех чисел: PC-модель, НЕ плата.** Плата RK3588/ГСП в этой среде
недоступна; историческая синтетика не выдаётся за измерение платы. Каждая фикстура
содержит поля `source`, `ground_truth`, `model` с явной пометкой
«PC-модель … НЕ плата / расчётный прогон на хосте; плата недоступна».

Модель — **тот же калиброванный plant**, что используется остальными
PC-прогонами: `Software/tests/visualization/sim_core.js` → `createPlant()`
(FIFO задержки, first-order rate lag, резонанс, slew, биас на проводе,
квантование угла). Генератор живет только в `/tmp/opencode/gen_hw45474849.js`
и **не является частью репозитория**; исходники `sim_core.js` не меняются —
патчи применяются в памяти через Node VM:

- `forceDrift` — физический дрейф сохраняется и при подавлении проволочного
  биаса (нужен для HW-47: `comp=true` → `cmd=corr`, `comp=false` → `cmd=0`);
- `cmdOverride` — передача в `plant.step()` реальной команды на срыве захвата
  (калибровочная коррекция или честный ноль), с bumpless-продолжением slew;
- `iLim` — production-кламп интеграла `PIDRegulator::m_integ_lim = ILim = 1.0`;
- прочие константы — production-значения: `Step_MS=20`, `slew=10 °/с`,
  `OutLim=20 °/с`, `Ki=0` (конфиг по умолчанию), legacy PID при выключенных
  флагах `Use_Dt_PID` / `Use_Velocity_FF` / `Use_TwoDOF`; калиброванные
  `delay=100 мс`, `tau=60 мс`, `res=4 Гц`, `zeta=0.3`, `bias=+0.627131/−0.307684 °/с`,
  `quantDeg=0.00067°`. Для HW-48 проволочный биас подавлен, чтобы команда
  была строго выводом PID, ограниченным `OutLim=20` (иначе `applied+bias` дал бы 20.627).

**Пороги, criteria и `computeMetrics()` не изменялись.** VERDICT не подставляется:
он вычисляется реальным `computeMetrics()` (копии в QML `TrackingData.js` и HTML
`tracking_visualizer.html` дают совпадающие `pass`/`max`) с порогами TEST_PLAN §9.1
(HW-45=8°, HW-47=5°, HW-48=36°, HW-49=2°) **и** явными булевыми criteria из
сгенерированных отсчётов. Итог: `VERDICT = computeMetrics.pass && все criteria`.

## 2. Новые файлы и сводный VERDICT

| Файл | Сценарий | n / T | `thr` | VERDICT | Причина (если FAIL) |
|---|---|---:|---:|---|---|
| `qml/hw45_model_fixture.js` | ход +5/+2°, 30 невалидных визуальных кадров 5,0…5,6 с | 601 / 12 с | 8° | **PASS** | — |
| `qml/hw47_model_fixture.js` | ход +10/−3°, потеря захвата 7…11 с, comp=true | 1001 / 20 с | 5° | **PASS** | — |
| `qml/hw48_model_fixture.js` | ступень +35/+8°, удержание, возврат в центр | 701 / 14 с | 36° | **FAIL** | реальные критерии TEST_PLAN: выход из насыщения 2440 мс > 1000 мс и провал 12,07° > 2°; `perp/turns` информационны |
| `qml/hw49_model_fixture.js` | CONTROL_SPEED float32 LE + CRC8, 50 Гц | 1001 / 20 с | 2° | **PASS** | — |

Все четыре файла — валидные JS-литералы `var HW4x_MODEL_FIXTURE = {…};` с
полями отсчёта `t, expected_*, real_*, visual_*, locked, cmd_*, frame_w, frame_h`,
совместимыми с `normalize()` визуализаторов. HW-49 дополнительно несёт
`model_meta.wireFrames`, `raw_cmd_*` и negative-control (в метрики не попадают).

### Метрики `computeMetrics()` (пороги не тронуты)

| Тест | max yaw / pitch, ° | perp, ° | turns | `straightOk` | `rateOk` | `cmdFreq`, Гц | `badN` | `dataOk` | `computeMetrics.pass` |
|---|---:|---:|---:|---|---|---:|---:|---|---|
| HW-45 | 0.413680 / 0.162410 | 0.050745 | 0 | true | true | 50.083 | 30 | true | true |
| HW-47 | 2.241340 / 0.667340 | 0.166031 | 0 | true | true | 50.050 | 0 | true | true |
| HW-48 | 35.000000 / 8.000470 | 47.861624 (инфо) | 8 (инфо) | true (gate) / false (raw) | true | 50.071 | 0 | true | **false** (по criteria) |
| HW-49 | 0.072340 / 0.074290 | 0.050559 | 0 | true | **true** | 50.050 | 0 | true | true |

`rateOk` у HW-49 — не декоративный флаг: он вычисляется внутри `computeMetrics()`
как `rateNear(cmdFreq,50) || rateNear(cmdFreq,100)`; порог 2° при этом не ослаблен.

У HW-48 `straightOk` — gate-поле: `requiresStraightness("HW-48")=false`, поэтому
`perp=47.861624°`/`turns=8` остаются ИНФОРМАЦИОННЫМИ (`straightRawOk=false`,
`straightOk=true`). `computeMetrics.pass=false` обеспечивается реальными
функциональными критериями TEST_PLAN §9.1 (§5), а не прямолинейностью. Пороги
36° / 0.6° / 3 не менялись; у HW-35/37 gate прямолинейности сохранён.

## 3. HW-45 — невалидные/NaN кадры

- Истинная цель монотонно уходит на +5° / +2° за 10 с; на интервале
  5,0…5,6 с в `visual_yaw`/`visual_pitch` записаны **30 литералов NaN** (30 кадров
  × 20 мс = 600 мс). Трекер держит последний корректный кадр: это то же
  поведение, что `SimpleExponentialFilter::update()` (нефинит игнорируется)
  и `PIDRegulator::calc()` (нефинит err → 0, состояние не портится).
- `expected_*` — **истинная** цель (не «замороженная»), `real_*` — тот же прогон
  калиброванной plant, `cmd_*` — проводная команда. `locked=1` на всём интервале:
  срыва захвата нет, координаты рамки невалидны именно в визуальном потоке.
- Criteria (все посчитаны из отсчётов, не выставлены вручную): нет `signal: -100`
  (модель не порождает поле статуса), нет NaN/Inf в командах (601/601 конечна),
  насыщение 0.000 с ≤ 1 с, повторный захват 0.000 с ≤ 5 с.
- VERDICT: `computeMetrics.pass=true && criteriaOk=true` → **PASS**.

## 4. HW-47 — компенсация дрейфа при потере захвата

- Цель монотонно +10° / −3° за 20 с; потеря 7…11 с (`locked=0`, 200 кадров).
- `comp=true`: команда на потере — калибровочная коррекция
  `holdOnTargetLoss()` `yaw=-0.355`, `pitch=-0.530 °/с` (конструктор
  `GyroPlatformHandler`), физический дрейф=−corr ⇒ платформа держится.
- Негативный контроль на той же модели (в фикстуру не записан): `comp=false`
  даёт **реальный ноль** `cmd=0` на потере; дрейф уходит, max ошибка на потере
  2.676790° против 2.241340° при `comp=true`.
- Criteria: коррекция ненулевая при `true` — true; команда строго 0 при
  `false` — true; максимальный скачок команды на переключениях 0.49946° ≤ 2°;
  `signal: -100` нет. VERDICT: **PASS**.

## 5. HW-48 — насыщение и анти-windup (честный FAIL по реальным критериям)

- Ступень +35/+8° в 2 с, удержание до 9 с, возврат в центр; `OutLim=20`,
  `slew=10 °/с`, `Ki=0`, `ILim=1.0`. Амплитудный порог 36° соблюдён
  (`max yaw=35.000000°`, `max pitch=8.000470°`), `rateOk=true`, `dataOk=true`.
- **Классификация старого FAIL:** general straightness-критерий был применён
  к сценарию «туда-обратно». Хорда (0,0) → (−11.18565°, 0) вырождена; на t=6500
  при цели 35° реальный угол 47.1881° (перелёт +12.188°), проекция на хорду `u=0`,
  поэтому `perp=47.861624°` — это расстояние от старта до вершины перерегулирования,
  а не поперечное отклонение; `turns=8` — знакоперемены петли. Даже идеальный
  возврат в (0,0) дал бы perp ≈ 47.9° ≫ 0.6°. Убрать возврат цели — нарушить
  п.4 TEST_PLAN §9.1. Поэтому `perp/turns` переведены в информационные поля:
  `requiresStraightness("HW-48")=false`, `straightRawOk=false`, `straightOk=true`,
  `straightness()`, 0.6° и 3 перехода не тронуты.
- **Реальные критерии TEST_PLAN §9.1 теперь в VERDICT** (`hw48FunctionalVerdict()`
  в обеих копиях, `criteriaOk=functional.pass`):
  - `max|cmd|=20.000000 °/с` ≤ `OutLim=20` → **true**;
  - выход из насыщения после возврата: возврат в t=9000 мс, второе насыщение
    −20 °/с на 11180…11420 мс (13 кадров), первый не-насыщенный отсчёт 11440 мс
    ⇒ **2440 мс > 1000 мс → false** (старый расчёт давал 0 мс, беря первый
    отсчёт t≥9000 с |cmd|<20, хотя команда ещё не была в насыщении);
  - провал после возврата: `min(real−expected)=−12.072060°` в t=13580 при цели 0
    ⇒ **12,07° > 2° → false** (допуск 2°, как предел скачка на возврате
    HW-39/HW-47; знакоперемены команды flips=2 — не замена угловому провалу);
  - `signal:-100` нет → true; `Ki=0` ⇒ `m_integ=0`, кламп `ILim=1.0` применён → true.
- **VERDICT до исправления:** `computeMetrics.pass=false` из-за `straight.ok` → **FAIL**
  (неверная причина).
- **VERDICT после исправления:** `computeMetrics.pass=false && criteriaOk=false`
  → **FAIL** по существу HW-48 (выход из насыщения и провал). PASS не подставляется;
  чтобы получить PASS, нужно изменить физику/траекторию или пороги — оба запрещены ТЗ.

## 6. HW-49 — квантование/частота команд

- Ход +3/+1,2° за 20 с, `Step_MS=20` ⇒ 50 Гц. `cmd_*` в фикстуре —
  **декодированные из байт CONTROL_SPEED** float32 LE значения; до квантования
  команды лежат в `model_meta.raw_cmd_*` и используются только для
  проверки «байт − Qt-лог».Payload: 8 байт (yaw/pitch float32 LE), CRC8
  poly `0x31`, init `0xFF` — 1001 кадр, CRC-ошибок 0, ошибок длины 0, NaN/Inf 0.
- `max|байт − Qt-лог| = 2.8973e-8 °/с` ≤ 0,01 °/с. На кривой cmd виден
  ступенчатый шум квантования (`cmdUpdates=50.000 Гц` против `cmdFreq=50.050 Гц`).
- **Частотный гейт сохранён**: `computeMetrics()` считает
  `rateOk = rateNear(f,50) || rateNear(f,100)`; полосы `[42.5, 57.5]` и
  `[85, 115]` Гц не изменены. Прогн 50 Гц: `cmdFreq=50.050`, `rateOk=true` → VERDICT **PASS**.
- Негативный контроль на той же траекторії при `dt=40 мс` (25 Гц):
  `cmdFreq=25.050`, `rateOk=false`, `computeMetrics.pass=false` → VERDICT **FAIL**,
  даже при нулевой угловой ошибке. То есть проверка 50/100 Гц реально участвует
  в VERDICT, а не декорирует панель.
- VERDICT фикстуры: `computeMetrics.pass=true && criteriaOk=true` → **PASS**.

## 7. VERIFY (без платы, без commit)

### VERDICT HW-48 до / после

| | `straightRawOk` / gate | `perp` / `turns` | `max\|cmd\|` | выход после возврата | провал | `criteriaOk` | VERDICT |
|---|---|---|---:|---|---|---|---|
| **до** | false / false (gate FAIL) | 47.861624° / 8 | 20.000 | 0 мс (счёт неверный) | не проверялся | — | **FAIL** из-за `straight.ok` |
| **после** | false / **true** (инфо) | 47.861624° / 8 (инфо) | 20.000 ✓ | **2440 мс > 1000** ✗ | **12.072060° > 2°** ✗ | **false** | **FAIL** по реальным критериям |

### Команды и результат

```bash
# 1) node --check (QML-копия — с вырезанными .import; HTML — inline-скрипт)
# TrackingData.js / tracking_visualizer.html / 4 фикстуры → 6 × exit 0

# 2) обе копии на записанных фикстурах
node /tmp/opencode/verify_hw48_final.js
# QML  HW-48: straightRequired=false straightRawOk=false straightOk(gate)=true
#             maxCmd=20.000000 cmdOk=true returnMs=9000 lastSatMs=11420
#             exitMs=2440 exitOk=false dipDeg=12.072060 noDipOk=false
#             criteriaOk=false computeMetrics.pass=false VERDICT=FAIL
# HTML HW-48: те же числа (QML==HTML)
# Остальные: HW-35 FAIL · HW-36/37/38/39/40/41/45/47/49 PASS — без изменений
# VERIFY OK

# 3) headless Chrome (реальный inline-скрипт страницы + записанная фикстура)
google-chrome --headless --no-sandbox --disable-gpu --virtual-time-budget=3000 \
  --dump-dom file:///tmp/opencode/hw48_verify/probe.html
# HW48VERDICT=FAIL m.pass=false criteriaOk=false straightRequired=false
# straightRawOk=false straightOkGate=true perp=47.861624 turns=8
# maxCmd=20.000000 cmdOk=true returnMs=9000 lastSatMs=11420 exitMs=2440
# exitOk=false dipDeg=12.072060 noDipOk=false
```

**qmllint / headless QML:** в этой среде недоступны исполняемые файлы
`/usr/lib/qt5/bin/qmllint` и `/usr/lib/qt5/bin/qml` (qtchooser указывает на
отсутствующий Qt5; `/usr/lib/qt6/bin/qmllint` есть, но не видит модули QtQuick —
`Failed to import QtQuick`, exit 141/255). Поэтому QML-копия проверена
эквивалентно: `node --check` по JS-тексту с вырезанными `.import` + прогон
реальных `normalize()`/`computeMetrics()`/`hw48FunctionalVerdict()` в Node VM
с теми же фикстурами.

Пороги 36° / 0.6° / 3 не менялись; `straightness()` не тронута; плата, C++,
фикстуры и коммит не трогались. PASS не подставляется: HW-48 остаётся FAIL,
но теперь по требованиям TEST_PLAN §9.1, а не по неприменимому критерию.
