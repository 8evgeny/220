# График больших ходов: «спираль» и перерегулирование (модель GoenSim, host/QEMU)

## Что это и зачем

Пользователь сообщил, что на плате при больших перемещениях наблюдается «большая спираль»
и перерегулирование. Этот график позволяет **подтвердить и сравнить до/после исправления**,
не трогая production-код и плату.

> ⚠ **ДАННЫЕ ИЗ МОДЕЛИ GoenSim (host/QEMU), НЕ ДАННЫЕ ПЛАТЫ.**
> Все кривые — детерминированный прогон `GoenSim.run(cfg)` из `sim_core.js`
> (PID + трапеция + калиброванная модель ГСП): Kp=2/Kd=6, kffV=0.3, slew/TV 30 °/с,
> задержка 100 мс, τ=60 мс, резонанс 4 Гц. Константы те же, что в хостовых/QEMU-тестах.
> Модель воспроизводит перерегулирование и петлю траектории у цели, но **не измеряет железо**.
> «До» = текущий production-совместимый закон `ff`; «после» = кандидат `ff_lead_pred`
> (опция R25 с упреждением 300 мс, **не утверждённое исправление**).
> Отдельный стресс-сценарий с Kp=8/Kd=3 — **не production**, нужен только для наглядного
> полного витка.

Ось **X = pitch** (угол места), ось **Z = yaw** (азимут) — то же соглашение, что в
`tracking_visualizer.html` («азимут yaw / ось Z», «угол места pitch / ось X»).

## Файлы

| Файл | Роль |
|---|---|
| `large_move_trajectory.html` | HTML-просмотрщик, работает из `file://`, без сервера и внешних библиотек |
| `fixtures/large_move_trajectory.json` | Дамп 10 сценариев, сгенерирован из `GoenSim.run()` |
| `qml/large_move_fixture.js` | Тот же дамп в виде `var LARGE_MOVE_FIXTURE = {...}` для `.import` |
| `qml/LargeMoveTrajectory.qml` | QML-окно с теми же графиками и таблицами |
| `qml/main.qml` | Минимальная правка: кнопка «Большие ходы (спираль)» → `openLargeMoveGraph()` |
| `LARGE_MOVE_GRAPH.md` | Эта инструкция |

`sim_core.js`, `run_acceptance.js`, `tracking_visualizer.html`, `qml/TrackingData.js`,
`trapezoid_profile_graph.html`, `qml/TrapezoidGraph.qml`, фикстуры SIM-03/04 и трапеции,
`Software/src/**`, `Software/tests/platform_id/**`, `Software/tests/unit/**`,
`Software/tests/integration/**`, `run_all.sh` — **не изменены**.

## Как открыть

**HTML:** открыть `Software/tests/visualization/large_move_trajectory.html` в браузере
(двойной клик / `file:///...`). Данные подключаются тегом `<script src="qml/large_move_fixture.js">`,
поэтому `fetch`/сервер не нужны.

**QML:** из `Software/tests/visualization/qml` запустить
```bash
./run_qml.sh
```
и нажать кнопку «Большие ходы (спираль)» (соседняя с «График трапеции»).
Или напрямую:
```bash
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  /CADs/Qt/6.10.3/gcc_64/bin/qml /tmp/opencode/probe_large_move.qml
```

## Что показано

1. **2D-траектория X–Z** (Canvas, слева): старт (зелёная точка), виртуальная уставка
   `expected` (сплошная голубая), фактический путь `real` (оранжевая), прямая
   «старт→финиш» (белый пунктир), заливка между уставкой и фактом, отрезок и подпись
   максимального перпендикулярного отклонения `maxDeviationFromLine`, линия `|target|`
   (перерегулирование). Справа внизу — **лупа у цели**, где видна петля/виток;
   переключатели «Лупа» и «Заливка». Именно здесь видна «спираль»: у 80° в сценариях
   `ff_lead_pred` траектория переходит через уставку, делает дугу и возвращается —
   число `numberOfZSignChanges` фиксирует развороты по Z.
2. **Два согласованных временных графика** (общая шкала времени): expected vs real
   по Z (yaw) и по X (pitch), закрашенная зона перерегулирования выше `|target|`,
   линия пика, вертикальная отметка `T_Z` / `T_X` (если времена завершения различны —
   обе отметки видны; для одноосных сценариев X помечен как пассивная ось).
3. **Таблица метрик сценария:** `overshootX`, `overshootZ`, `finalErrX`, `finalErrZ`,
   `cmdFlip`, `TV`, `maxDeviationFromLine`, `numberOfZSignChanges`, `settleMs`,
   `T_phys` (информационно; теоретический минимум для RK3588+Mali).
4. **Переключатель сценариев** (10 кнопок / ComboBox): 30°/50°/80°, диагональ и
   одноосный ход для сравнения; для каждого — текущий `ff`, кандидат `ff_lead_pred`
   и один стресс-сценарий с не-production Kp=8/Kd=3.
5. **Таблица «ДО / ПОСЛЕ»**: `overshootZ`, `settleMs`, `maxDeviationFromLine` —
   `ff → ff_lead_pred` для 30°/50°/80°.

## Перегенерация данных

Генератор живёт вне репозитория (`/tmp/opencode/gen_large_move.js`) и **только читает**
`sim_core.js`. Он вызывает `GoenSim.run(cfg)` для каждого сценария, проецирует сэмплы
на нужные поля (`t`, `expected_yaw/pitch`, `real_yaw/pitch`, `cmd_yaw/pitch`), считает
метрики и пишет оба файла. Два последовательных прогона байт-идентичны.

```bash
node /tmp/opencode/gen_large_move.js
node --check Software/tests/visualization/qml/large_move_fixture.js
python3 -c "import json; json.load(open('Software/tests/visualization/fixtures/large_move_trajectory.json'))"
```

## Проверка (команды и ожидаемый результат)

```bash
cd /home/projects/goen-220_firefly/project/goen220_rk3588_daemon/Software/tests/visualization

# Детерминизм: два прогона дают один и тот же байтовый дамп
node /tmp/opencode/gen_large_move.js                 # determinism: two runs byte-identical
sha256sum fixtures/large_move_trajectory.json qml/large_move_fixture.js

# Синтаксис
node --check qml/large_move_fixture.js
python3 -c "import json; d=json.load(open('fixtures/large_move_trajectory.json')); assert d['scenarioCount']==10"

# QML lint
CADS=/CADs/Qt/6.10.3/gcc_64/bin
$CADS/qmllint qml/LargeMoveTrajectory.qml qml/main.qml      # 0 ошибок, 0 предупреждений

# Headless QML-проба (вне репозитория)
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  $CADS/qml /tmp/opencode/probe_large_move.qml              # PROBE_VERDICT=OK, 0 QML-ошибок

# Headless Chrome: window.onerror пуст, все 10 сценариев переключаются.
# Проба — копия HTML с встроенным хуком (iframe с file:// cross-origin, поэтому
# вставка делается в сам документ). Генератор копии:
node /tmp/opencode/make_large_move_html_probe.js
google-chrome --headless --no-sandbox --disable-gpu --virtual-time-budget=10000 \
  --dump-dom file:///tmp/opencode/large_move_html_probe2.html | grep -o '<title>[^<]*</title>'
# → PROBE count=10 viewerErrs=0 jsErrs=0 | d30_diag_current:6.2805/0.106596 | ... | d80_diag_stress:16.26292/1.126605

# Скриншоты HTML (по умолчанию и со «спиралью» — сценарий 9)
node /tmp/opencode/make_large_move_shot.js 0 /tmp/opencode/large_move_html_default.html
node /tmp/opencode/make_large_move_shot.js 9 /tmp/opencode/large_move_html_spiral.html
google-chrome --headless --no-sandbox --disable-gpu --window-size=1500,1220 --virtual-time-budget=6000 \
  --screenshot=/tmp/opencode/large_move_html_default.png file:///tmp/opencode/large_move_html_default.html
google-chrome --headless --no-sandbox --disable-gpu --window-size=1500,1220 --virtual-time-budget=6000 \
  --screenshot=/tmp/opencode/large_move_html_spiral.png file:///tmp/opencode/large_move_html_spiral.html
# → /tmp/opencode/large_move_html_default.png, /tmp/opencode/large_move_html_spiral.png
```

`./Software/tests/run_all.sh` намеренно **не запускается** (его прогоняет заказчик).

## Результаты (метрики всех сценариев)

Значения воспроизводятся из дампа; `overshoot` в градусах, `Δ⊥` = `maxDeviationFromLine`.
Все сценарии `diagonal:true`, кроме помеченных «одна ось Z».

| Сценарий | overshoot X / Z, ° | finalErr X / Z, ° | cmdFlip | TV, °/с | Δ⊥, ° | Z-разворотов | settle, мс | T_phys, мс |
|---|---|---|---|---|---|---|---|---|
| 30° диагональ, `ff` | 6.289 / 6.281 | −0.0006 / −0.0006 | 3 | 163.44 | 0.1066 | 2 | 3820 | 1331.0 |
| 50° диагональ, `ff` | 6.239 / 6.247 | −0.0034 / −0.0034 | 3 | 162.83 | 0.1066 | 2 | 4500 | 1997.7 |
| 80° диагональ, `ff` | 6.240 / 6.248 | −0.0550 / −0.0556 | 3 | 162.48 | 0.1066 | 2 | 5500 | 2997.7 |
| 30° одна ось Z, `ff` | 0 / 6.281 | 0 / −0.0006 | 0 | 0 | 0 | 2 | 3820 | 1331.0 |
| 50° одна ось Z, `ff` | 0 / 6.247 | 0 / −0.0034 | 0 | 0 | 0 | 2 | 4500 | 1997.7 |
| 80° одна ось Z, `ff` | 0 / 6.248 | 0 / −0.0556 | 0 | 0 | 0 | 2 | 5500 | 2997.7 |
| 30° диагональ, `ff_lead_pred` | 1.502 / 1.019 | +0.00008 / +0.00008 | 3 | 126.28 | 0.6078 | 2 | 3140 | 1331.0 |
| 50° диагональ, `ff_lead_pred` | 1.475 / 0.836 | −0.00076 / −0.00009 | 3 | 137.26 | 0.7419 | 2 | 3800 | 1997.7 |
| 80° диагональ, `ff_lead_pred` | 1.475 / 0.835 | −0.00805 / −0.00403 | 3 | 137.11 | 0.7419 | 2 | 4800 | 2997.7 |
| 80° диагональ, стресс Kp8/Kd3 | 15.980 / 16.263 | −10.599 / −10.776 | 5 | 334.13 | 1.1266 | 3 | не уложился | 2997.7 |

Ключевое для сравнения: у текущего `ff` перерегулирование ~6.25° при любом ходе,
`settle` растёт с амплитудой (3820→5500 мс); у кандидата `ff_lead_pred` перерегулирование
падает до ~0.8–1.5°, а `settle` — до 3140/3800/4800 мс. Петля у цели (виток на
2D-траектории) у `ff_lead_pred` **больше**, чем у `ff` (Δ⊥ 0.61–0.74° против 0.11°),
а в стресс-сценарии разворотов по Z становится 3 и Δ⊥ ≈ 1.13° — это и есть модельный
аналог замеченной на плате «спирали». Ни один из порогов/констант `sim_core.js` не менялся.
