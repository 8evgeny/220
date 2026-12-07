# SIM-02: синхронизация HTML-конфига и сетки ядра с production (2026-11-27)

Параллельная задача, плата **не использовалась**, коммита **нет**. Пороги,
criteria, `computeMetrics()`, VERDICT-логика GUI, QML `TrackingData.js`, C++,
`platform_identifier` — **не трогались**.

## Scope (ровно три файла)

| Файл | Замена |
|---|---|
| `Software/tests/visualization/tracking_visualizer.html` (SIM02_CFG, строки 535–547) | удалены stale-поля `baseKdYaw:0.5`, `baseKdPitch:0`, `candMuls:[0.6,1,1.2]`, `kpCap:6`; комментарий поясняет источник значений |
| `Software/tests/visualization/sim_core.js` (строки 464–468, 724–726) | сетка приведена к production constexpr; обновлены комментарии, которые называли старую сетку «mirrors production» |
| `Software/tests/visualization/SIM02_SYNC_REPORT.md` | этот отчёт (новый) |

Сначала выполнено:
`GRAPHIFY_OUT=Documents/graphify-out graphify query "SIM02_CFG stale candMuls kpCap gridKpMuls auto_tuner constexpr sanitizeAutotune"` →
`SIM02_CFG` (HTML), `sanitizeAutotune()`/`runAutotune()` (`sim_core.js`),
`sim02Cfg()` (QML), `auto_tuner.cpp` / `Autotuner`; затем точечное чтение найденных строк.

## 1. Что и почему исправлено

### HTML `SIM02_CFG`

Старый конфиг переопределял `baseKdYaw=0.5` / `baseKdPitch=0` — эти поля
`sanitizeAutotune()` **не игнорирует** (строки 703/705), поэтому базовый Kd ядра
(`1`/`1`) подменялся. Поля `candMuls` и `kpCap` уже игнорируются ядром, но
оставались обманчивым «muscle memory» GUI. Теперь базовые усиления приходят из
`AUTOTUNE_DEFAULTS` (`baseKp=5`, `baseKd=1`, `kdMax=6`), `kpCap` вычисляется
ядром как `30 / max(0.1, stepDeg)` = `6` при `stepDeg=5`. Параметры модели,
`stepDeg=5`, тайминги шага и `diagonal:false` сохранены.

### Сетка `sim_core.js` ↔ `auto_tuner.cpp`

| | было | стало (production) |
|---|---|---|
| `gridKpMuls` | `[0.4, 0.6, 1.0, 1.2]` | `[0.2, 0.4, 0.6, 1.0]` |
| `gridKdMuls` | `[0.0, 1.0, 6.0]` | `[0.0, 2.0, 6.0]` |
| `kpCap` | `30/stepDeg` (уже верно, строка 722) | без изменений |

Источник: `Software/src/app/gpf/auto_tuner.cpp:37-38`
`kGridKpMul = {0.2f,0.4f,0.6f,1.0f}` (Kp 1/2/3/5) и
`kGridKdMul = {0.0f,2.0f,6.0f}` (Kd ×0/×2/×6); ограничение Kp·stepDeg ≤ 30 °/с
задано комментариями строк 26–29. Комментарий в `sim_core.js` теперь явно
называет обе constexpr-таблицы и кэп вместо голословного «mirrors production».

## 2. VERIFY — цифры ДО / ПОСЛЕ

Прямой прогон: `node /tmp/opencode/sim02_sync/direct.js` — берёт **реальный**
`SIM02_CFG` из HTML (регуляркой), грузит `sim_core.js` через `vm`, считает метрики
теми же функциями HTML (`computeMetrics`, `straightness`, `stats`, `clamp`), `thr=2°`.

| Показатель | ДО | ПОСЛЕ |
|---|---|---|
| stale-поля в HTML cfg | `baseKdYaw=0.5`, `baseKdPitch=0`, `candMuls`, `kpCap` | отсутствуют |
| `autotune.result.valid` | `false` | `true` |
| `passed` / `scenariosDone` / `probesDone` | `0 / 32 / 24` | `15 / 32 / 24` |
| Kp/Kd yaw и pitch | `0/0`, `0/0` | `2/6`, `2/6` |
| отсчётов / длительность | 4014 / 80260 мс | 4661 / 93200 мс |
| max yaw / pitch | 16.73237° / 14.66006° | 13.49761° / 13.49761° |
| perp / turns | 19.67321° / 28 | 15.64183° / 50 |
| `straight.ok` | `false` | `false` |
| `metrics.pass` / **VERDICT (2°)** | `false` / **FAIL** | `false` / **FAIL** (честно) |

Headless Chrome SIM-02: копия HTML в `/tmp/opencode/sim02_sync/probe.html` с
абсолютными `file://`-путями к тем же JS-файлам, переключение `#testSelect` на
`SIM-02`, чтение `#verdict` и `#simAutotuneResult`; Chrome
`--headless=new --no-sandbox --disable-gpu --allow-file-access-from-files
--virtual-time-budget=12000 --dump-dom`, `rc=0`.

| Показатель | ДО | ПОСЛЕ |
|---|---|---|
| **VERDICT страницы** | `✗ FAIL` | `✗ FAIL` (неизменно, честно) |
| строка VERDICT | `Порог 2.0° (тест 2°) · max yaw 16.73° / pitch 14.66° · perp=19.67° (>0.6° → FAIL) · знакоперемены=28` | `Порог 2.0° (тест 2°) · max yaw 13.50° / pitch 13.50° · perp=15.64° (>0.6° → FAIL) · знакоперемены=50` |
| панель автотюнера | `Kp/Kd yaw 0.00/0.00 · pitch 0.00/0.00 · passed: нет · valid: нет` | `Kp/Kd yaw 2.00/6.00 · pitch 2.00/6.00 · сеттл 1280/1280 мс · passed: да · valid: да` |
| отсчётов / строк шагов | 4014 / 33 | 4661 / 33 |
| `window.onerror` + `error` + `unhandledrejection` | `errors=[]` | `errors=[]` |
| исключение драйвера | `null` | `null` |

`VERDICT` остаётся FAIL **не из-за сетки**: максимум ошибки 13.50° ≫ порога 2°,
перпендикулярное отклонение 15.64° > 0.6° при 50 знакопеременах. Порог 2°,
`STRAIGHT_TOL_DEG=0.6`, `STRAIGHT_TURNS_MAX=3` и логика `computeMetrics()` не
изменялись; PASS не симулировался.

### Регрессионные проверки ядра (после правки)

- `node --check Software/tests/visualization/sim_core.js` — `rc=0` (и до, и после).
- `GoenSim.selftest()`: `run=201`, `compare=4`, `autotune=32`,
  `check={before:FAIL, after:FAIL}`, `acceptance=ДО 4/5 PASS → ПОСЛЕ 5/5 PASS`,
  `bound=FAIL`.
- SIM-05 (`runAutotuneCheck({})`): settle 2320/1300 мс, оба verdict FAIL —
  совпадает с задокументированным baseline.
- SIM-06 (`acceptanceSuite({}).summary.line`): `ДО 4/5 PASS → ПОСЛЕ 5/5 PASS` —
  без изменений.

## 3. Важное для основного агента (в scope НЕ входило, не менялось)

- `qml/TrackingData.js:207-213` уже содержит правильный `SIM02_CFG` без stale-полей,
  но в его комментарии до сих пор указана старая сетка `[0.4,0.6,1.0,1.2]x[0,1,6]`.
  По заданию QML не трогался; комментарий можно поправить отдельно.
- `SIM02_REPORT.md:17-20` и `R22_TIME_REPORT.md:56-60` описывают старую сетку как
  «mirrors production»; это исторические отчёты, в scope не включены.
- Плата не подключалась, пороги не поднимались, коммит не создавался.

## Команды воспроизведения

```bash
GRAPHIFY_OUT=Documents/graphify-out graphify query "SIM02_CFG stale candMuls kpCap gridKpMuls auto_tuner constexpr sanitizeAutotune"
node --check Software/tests/visualization/sim_core.js
node /tmp/opencode/sim02_sync/direct.js
python3 /tmp/opencode/sim02_sync/make_probe.py after
google-chrome --headless=new --no-sandbox --disable-gpu --allow-file-access-from-files \
  --virtual-time-budget=12000 --dump-dom file:///tmp/opencode/sim02_sync/probe.html \
  > /tmp/opencode/sim02_sync/after_dom.html 2>/tmp/opencode/sim02_sync/after_chrome.err
grep -o '<pre id="__SIM02_PROBE__">[^<]*' /tmp/opencode/sim02_sync/after_dom.html
```
