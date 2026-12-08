# SIM-02: причина FAIL, честное исправление (2026-11-27)

## Scope
Только `qml/TrackingData.js` (ветка SIM-02 / `SIM02_CFG` / `sim02Cfg()`).
`sim_core.js`, пороги, criteria, `computeMetrics()` и VERDICT-логика НЕ менялись.
HTML (`tracking_visualizer.html`) вне scope; коммита нет.

## Сначала — graphify
`GRAPHIFY_OUT=Documents/graphify-out graphify query "SIM-02 sim02Cfg autotune verdict FAIL cause"`
→ `sim02Cfg()` и `sim01Cfg()` в `qml/TrackingData.js`; `runAutotune()` и
`AutotuneConfig/AutotuneResult` в `sim_core.js` / `auto_tuner.h`;
`generateDemo()` вызывает `sim02Cfg()` и `GoenSim.runAutotune()`.

## Причина FAIL (два разных слоя)

### 1. Настоящая регрессия (исправлена)
`sim_core.js` сейчас mirrors production `auto_tuner.cpp`:
- `sanitizeAutotune()` перезаписывает `kpCap = 30/stepDeg` и таблицы
  `gridKpMuls=[0.4,0.6,1.0,1.2]`, `gridKdMuls=[0,1,6]` из constexpr — старые
  GUI-поля `candMuls` / `kpCap` игнорируются;
- обновлён quality-hook / early rejection (`chatter`, `modeAmp`).

Старый `SIM02_CFG` в `TrackingData.js` всё ещё передавал
`baseKdYaw=0.5, baseKdPitch=0, candMuls:[0.6,1,1.2], kpCap:6`.
С новой сеткой ни одна пара не проходила: **все кандидаты отклонены**,
`autotune.result.valid=false`, `passed=0`, `Kp=Kd=0` по всем осям.

### 2. Честный FAIL по порогу (не «баг», не трогался)
Даже с валидным автотюнером траектория демо имеет максимум ~13.5° при
пороге 2°, а новая метрика прямолинейности даёт perp ~17° / turns 62
при `STRAIGHT_TOL_DEG=0.6` / `STRAIGHT_TURNS_MAX=3`. VERDICT `FAIL` корректен:
порог, criteria и `straight.ok` не ослаблены. Сделать PASS можно только
подменой метрик/порогов — запрещено (impossibility).

## Что исправлено
Из `SIM02_CFG` удалены устаревшие поля тюнера `baseKpYaw/baseKdYaw/
baseKpPitch/baseKdPitch`, `candMuls`, `kpCap` и строка `c.candMuls = …slice()`.
Они больше не совместимы с production-сеткой; значения теперь берутся из
`AUTOTUNE_DEFAULTS` ядра. Параметры модели, `stepDeg=5`, `maxApproachMs`,
`holdMs`, `bandDeg`, `settleDwellMs` сохранены.

## VERDICT до / после

| | ДО (stale cfg) | ПОСЛЕ (fix) |
|---|---|---|
| `autotune.result.valid` | `false` | `true` |
| `passed` | `0` | `10` |
| `scenariosDone` | `32` | `32` |
| Kp/Kd (yaw,pitch) | `0/0, 0/0` | `2/6, 2/6` |
| отсчётов | 4014 | 4601 |
| max yaw / pitch | 16.732° / 14.660° | 13.498° / 13.498° |
| perp / turns | — | 17.0187° / 62 |
| **VERDICT (thr=2°)** | **FAIL** | **FAIL** (неизменно, честно) |

## VERIFY
- Headless Qt6 `QQmlEngine` (`/tmp/opencode/absent_verify/qml_engine`, читает
  текущие JS-файлы): SIM-02 `FAIL`, `n=4601`, `perp=17.0187`, `turns=62`,
  `thr=2.0`; остальные пункты не изменились; `qml_engine` rc=0.
- `node -e` прогон `GoenSim.runAutotune()` до/после — таблица выше.
- HTML не пересобирался: `tracking_visualizer.html` вне scope и имеет свою
  встроенную копию `SIM02_CFG` (тоже stale) — отдельная задача.
- Коммита нет.
