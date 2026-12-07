# График «ВИРТУАЛЬНАЯ ЦЕЛЬ vs ФАКТИЧЕСКИЙ УГОЛ ДВИГАТЕЛЯ»

Обе версии (HTML и QML) рисуют **_REAL_** `MotionProfile`
(`Software/src/app/gpf/motion_profile.cpp`, 7-фазный S-профиль с ограниченным
джерком) как **виртуальную уставку `pos_deg`** и, поверх неё, **фактический угол
`actual_deg`** из детерминированной модели ГСП, плюс ошибку `err_deg`.
Никаких внешних JS/QML-библиотек, работает из `file://` без сервера.

> ⚠ **модель ГСП host/QEMU, НЕ плата; реальные константы не измерены
> (identify.py ждёт лог)**. `actual_deg` — иллюстративный open-loop stand-in
> привода, а НЕ измеренное железо. Не выдавать за оборудование. Подпись
> продублирована в `motion_profile_dump.json` (`plant.disclaimer`), в заголовках
> обеих JS-фикстур, в видимом красном блоке HTML/QML и в статусе READY.

## 1. Что изменилось в семантике (Фаза 2)

Команда `0x3C` по-прежнему несёт **3 float** (`yaw, pitch, <3-й float>`),
формат пакета и валидация `0.1..5` в `cmd_parser.cpp` не менялись. Но 3-й float
теперь **`jerkScale`** (был `accelScale`):

| | Было (`accelScale`) | Стало (`jerkScale`) |
|---|---|---|
| Что масштабирует | `maxAccel *= k` **И** `maxJerk *= k` | **ТОЛЬКО** `maxJerk *= k` |
| Физический смысл | глобальный масштаб **времени** всего профиля | независимая **крутизна фронта** (джерк-разы) |
| `maxAccel` / `maxSpeed` | тоже менялись | берутся из config, не трогаются |

Три предела задаются **config-only** ключами `SettingsManager` (в AUTOTRACK-пакет
136 байт / version 2 **не** добавляются, по проводу `0x36/0x37` не уходят):

| Ключ | Дефолт | Единицы |
|---|---|---|
| `SetPos.MaxSpeed` | `20.0` (= `MotionProfileConfig::maxSpeed`) | °/s |
| `SetPos.MaxAccel` | `200.0` (= `MotionProfileConfig::maxAccel`) | °/s² |
| `SetPos.MaxJerk`  | `2000.0` (= `MotionProfileConfig::maxJerk`) | °/s³ |

Значения читаются в `loadSettings()` (валидация: **finite и > 0**, иначе дефолт с
`[CFG]` warning), пишутся в `writeAllSettings()` и `saveAutotrackParams()`.
`GyroPlatformHandler::setPosition()` берёт их из `settings_store.setPos` и
умножает на `jerkScale` только `maxJerk`; обратная совместимость
`jerkScale <= 0 → 1.0` сохранена. Лог `[SETPOS]` дополнен
`jerkScale=`, `jerk=`, `acc=`, `vmax=`.

## 2. Как перегенерировать данные

Дамп вшит в юнит-тест `Software/tests/unit/test_motion_profile.cpp`, по
умолчанию **выключен** (`GOEN_PROFILE_DUMP` не задан — обычный `ctest` молчит).

```bash
cd /home/projects/goen-220_firefly/project/goen220_rk3588_daemon
cmake --build /tmp/goen220-tests/unit -j 4 --target motion_profile_tests
GOEN_PROFILE_DUMP=1 /tmp/goen220-tests/unit/motion_profile_tests
```

Тест пишет **три** артефакта (пути можно переопределить
`GOEN_PROFILE_DUMP_PATH` и `GOEN_PROFILE_DUMP_JS_PATH`; путь QML-фикстуры
фиксирован относительно исходника теста):

| Файл | Что это |
|---|---|
| `visualization/fixtures/motion_profile_dump.json` | 8 сценариев, отсчёты `{t_ms, pos_deg, vel_deg_s, acc_deg_s2, jerk_deg_s3, phase, actual_deg, err_deg}`, плюс `phase_times_s`, `annotations`, `phases`, `t_hold_ms`, `plant`, `plant` (верхний уровень) |
| `visualization/motion_profile_fixture.js` | тот же JSON как `var MOTION_PROFILE_DUMP = …;` для HTML |
| `visualization/qml/trapezoid_fixture.js` | тот же JSON как `var TRAPEZOID_FIXTURE = …;` для QML (`.import "trapezoid_fixture.js" as TrapezoidFixture`) |

**Всё генерируется из РЕАЛЬНОГО прогона теста, не руками.** `pos_deg` и
производные — `MotionProfile::sample()` на тактах 1 мс; метки фаз выведены из
знака конечно-разностного джерка/ускорения (класс не даёт имени фазы);
границы фаз и подписи `Tj` / `plateau end` / `cruise start/end` — из той же
проверенной таблицы фаз, что и юнит-тесты. Хвост после `t=T` дампится с шагом
5 мс (`holdpos_tail_period_ms`), сам профиль — с шагом 1 мс.

## 3. Что такое `actual_deg` и почему это модель

`actual_deg` — **ФАКТ ДВИГАТЕЛЯ**, но полученный из **детерминированной модели
ГСП host/QEMU** (`HostGspPlant` в тесте), а не с платы. Модель самодостаточна
(эквивалентна подмножеству `delay+lag+clamp+quant` общего фикстурного заголовка
`Software/tests/gsp_plant_sim.h`; resonance/bias намеренно не включены, правки
`CMakeLists.txt` не требуется).

Команда скорости = виртуальная `vel_deg_s(t)` (**open-loop feedforward, БЕЗ
обратной связи и БЕЗ регулятора HoldPos**), далее по тактам 20 мс (50 Гц):

| Параметр | Значение (иллюстративное, НЕ измеренное) |
|---|---|
| задержка команды | 5 тактов = **100 мс** |
| first-order lag скорости | **τ ≈ 60 мс** |
| slew / насыщение команды | **±30 °/s** |
| квант телеметрии | **0.0013°** |

Реальные константы **не измерены** — `identify.py` ждёт лог с платы; числа выше
— допущения для визуализации расхождения «цель vs факт». Реальный HoldPos —
замкнутый контур 1.2, здесь его нет: остаточная ошибка `err@end ≈ 0.0004…0.002°`
на конце хвоста — артефакт дискретного интегрирования и кванта, а не
«недоехавший» привод.

`err_deg = pos_deg - actual_deg`. На графике позиции: **сплошная** = виртуальная
цель, **пунктир/другой цвет** = факт, **заливка между кривыми** и тонкая
**линия `err_deg` на правой шкале** = ошибка.

### Момент `t = T` → HoldPos

`t_hold_ms` = конец виртуального профиля. Отмечен **вертикальной линией
«HoldPos @ t=T»** на всех графиках и на полосе фаз; после него `pos_deg`
замирает на цели (`vel=acc=jerk=0`, фаза `HoldPos`), а `actual_deg` по модели
ещё «доезжает» ~400 мс (хвост `hold_tail_ms`).

## 4. Как читать «успевает / доезжает в HoldPos»

Серия **«крутой фронт → заваливание»** (`front_*`, 10° ход, фиксированные
`v=30`, `a=200`, `j=2000·jerkScale`): меняется **ТОЛЬКО** `maxJerk`. Чем меньше
`jerkScale`, тем мягче фронт, ниже пиковая скорость и меньше отставание модели
(задержка 100 мс + lag 60 мс ≈ `v·(0.1+0.06)`).

| `jerkScale` | `maxJerk` | Tj, с | plateau, с | Tv, с | T, с | vPeak | **err@t=T** | err@конец | чтение |
|---|---|---|---|---|---|---|---|---|---|
| 1.00 | 2000 | 0.100 | 0.050 | 0.083 | 0.583 | 30.0 | **1.641°** | 0.0017° | крутой фронт — двигатель **ДОЕЗЖАЕТ в HoldPos** |
| 0.60 | 1200 | 0.158 | 0.000 | 0.017 | 0.650 | 30.0 | **1.168°** | 0.0017° | ещё отстаёт |
| 0.30 | 600  | 0.203 | 0.000 | 0.000 | 0.811 | 24.7 | **0.644°** | 0.0004° | почти успевает |
| 0.15 | 300  | 0.255 | 0.000 | 0.000 | 1.022 | 19.6 | **0.336°** | 0.0004° | заваленный фронт — **УСПЕВАЕТ за трапецией** |

**Правило чтения:** смотри на зазор между синей сплошной и красным пунктиром
в момент `t=T` (вертикальная линия HoldPos) и на `err@t=T` в инфо-панели.
Большой зазор → уставка «убежала», факт догоняет уже в HoldPos (заполняется
заливка ошибки справа от линии). Малый зазор → кривые идут почти вместе,
двигатель успевает за виртуальной трапецией. `err@конец` у всех ≈ 0 — хвост
показывает, что модель в итоге приходит к цели (без регулятора).

## 5. Открыть график

HTML (из `file://`, сервер не нужен):

```bash
google-chrome "file://$PWD/Software/tests/visualization/trapezoid_profile_graph.html"
```

QML: в `qml/main.qml` кнопка **«График трапеции»** открывает отдельное окно
`TrapezoidGraph.qml`. Напрямую:

```bash
cd Software/tests/visualization/qml
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  /CADs/Qt/6.10.3/gcc_64/bin/qml TrapezoidGraph.qml
```

Переключатель сценариев (8 вкладок / ComboBox) включает 4 базовых формы и
серию «фронт→завал». Три основных согласованных графика **pos / vel / acc**
(плюс диагностический jerk) на общей шкале времени, полоса фаз, вертикальные
границы с временем в мс и подписями `Tj` / `plateau` / `cruise`, линия
`HoldPos @ t=T`, легенда и подпись источника данных.

## 6. Что должно получиться (4 базовых сценария)

| Сценарий | Tj, с | plateau, с | Tv, с | T, с | t_hold, мс | отсчётов | Фазы (+ HoldPos) |
|---|---|---|---|---|---|---|---|
| 10°, v=20 | 0.100 | 0 | 0.300 | 0.700 | 700 | 781 | jerk+ → jerk− → cruise → jerk− → jerk+ → HoldPos |
| 10°, v=30 | 0.100 | 0.050 | 0.0833 | 0.5833 | 584 | 665 | jerk+ → const accel → jerk− → cruise → jerk− → const decel → jerk+ → HoldPos (**7 фаз**) |
| 5°, v=30  | 0.100 | 0.0158 | 0 | 0.4317 | 432 | 513 | jerk+ → const accel → jerk− (через середину) → const decel → jerk+ → HoldPos |
| 2°, v=30  | 0.0794 | 0 | 0 | 0.3175 | 318 | 399 | jerk+ → jerk− → jerk+ → HoldPos |

Последний отсчёт каждого сценария и отсчёт ровно в `t_hold_ms`:
`pos == target`, `vel == 0`, `acc == 0`.

## 7. Проверка (выполнено)

```bash
# Сборка + обычный прогон (дамп выключен по умолчанию)
cmake --build /tmp/goen220-tests/unit --target motion_profile_tests
/tmp/goen220-tests/unit/motion_profile_tests          # 61997 passed, 0 failed

# Регенерация трёх фикстур из РЕАЛЬНОГО прогона
GOEN_PROFILE_DUMP=1 /tmp/goen220-tests/unit/motion_profile_tests   # 78655 passed, 0 failed

# JSON: 8 сценариев, 5749 отсчётов, все конечны, err_deg=pos-actual,
# точная посадка, цепочка 7 фаз для v30, монотонность err@T по серии
python3 -m json.tool Software/tests/visualization/fixtures/motion_profile_dump.json >/dev/null
# (доп. скрипт валидации: finite / landing / HoldPos-полоса / лимиты)

# JS-фикстуры
node --check Software/tests/visualization/motion_profile_fixture.js
node --check Software/tests/visualization/qml/trapezoid_fixture.js

# HTML: headless Chrome, status READY, переключены ВСЕ 8 сценариев
google-chrome --headless=new --no-sandbox --disable-gpu --virtual-time-budget=3000 \
  --dump-dom "file://$PWD/Software/tests/visualization/trapezoid_profile_graph.html"

# QML: линтер + headless-драйвер (вне репозитория), переключены все 8 сценариев
/CADs/Qt/6.10.3/gcc_64/bin/qmllint \
  Software/tests/visualization/qml/TrapezoidGraph.qml \
  Software/tests/visualization/qml/main.qml
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  /CADs/Qt/6.10.3/gcc_64/bin/qml /tmp/opencode/probe_trapezoid.qml
# PROBE_VERDICT=OK (8/8), stderr без QML-ошибок; скриншот 1320×1010 непустой

# Кросс-сборка демона (aarch64) — см. отчёт агента
cmake --build Software/runtime/Khadas_Edge_Qt_6_7_0_ARM64-Debug --target qgst-goen220

# Полный прогон run_all.sh делает владелец контрольной точки
```

**Примечание R26 (аддитивно):** квант угла `0.0013°` в этом графике/дампе —
явное допущение **иллюстративной** модели юнит-теста, самодостаточной и не
являющейся измеренной константой платы. На плате валидно измерено `0.00067°`
(n=428) и применено в `sim_core.js` / `gsp_plant_sim.h`. Фикстуры и дамп намеренно
НЕ перегенерируются: график остаётся иллюстративным.
