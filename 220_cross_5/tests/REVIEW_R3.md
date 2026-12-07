# REVIEW R3 — повторный аудит трекерной математики и состояния

Дата: 2026-11-23. Ревизор: R3.
Зона: `Software/src/app/gpf/tracker_adapter/*`, `gpf/GyroPlatformHandler.*`,
`gpf/Pid.*`, `app/track/*`, `tests/unit/*`, `tests/tracker_stub/*`, этот отчёт.
Файлы вне зоны не изменялись.

## 1. Таблица находок

| ID | Файл:строка (после исправления) | Симптом | Первопричина | Статус |
|---|---|---|---|---|
| R3-01 | `gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.cpp:25-58` | После выключения slowdown (и при смене канала/stop→start без свежего кадра) регулярный контур работает с коэффициентами, умноженными на последний `squarekoef`: усиление Kp/Ki/Kd и предел выхода остаются приглушёнными (при score=0 — нулевыми), сопровождение деградирует/останавливается | `set_coefs()` вызывался **только** в ветке `if(m_enableSlowdownByPrepareScore)`; `else`-ветка использовала оставшиеся коэффициенты. `setTrackerStatusUpdate()` не восстанавливал их при смене флага, а `step()` к тому же может досрочно вернуться по `newVal*`, поэтому даже смена FOV/dist не гарантировала восстановления | **исправлено**: коэффициенты программируются из `m_interpPidK` перед каждым `calc()` в обеих ветках; `squarekoef=1` в обычном режиме, дополнительное масштабирование скорости по-прежнему только в slowdown. Регрессия: `Adapter: disengaging slowdown restores full gains` |
| R3-02 | `gpf/tracker_adapter/pid_regulator.cpp:7, 30, 60-63` | Отрицательный `output_lim` из конфига/white-box даёт положительную обратную связь: модуль `fabs(output) > (-lim)` всегда истинен, `return m_output_lim` возвращает команду противоположного знака | `set_coefs()` и 4-арг конструктор нормализовали только `integral_lim`, но не `output_lim`; `calc()` сравнивал с «сырым» лимитом и возвращал его напрямую | **исправлено**: оба лимита хранятся как модули, `calc()` использует `fabs(m_output_lim)` и `copysign`. Регрессия: `PID: negative output limit keeps command sign` |
| R3-03 | `gpf/Pid.h:16`, `gpf/Pid.cpp:31-33` | В старом контуре (`UseAdapter=false`) отрицательный предел выхода давал `std::clamp(v, +L, -L)` → константа одного знака вместо ограничения по модулю | `setOutputLimit()` сохранял знак, `std::clamp` требует `lo <= hi` | **исправлено**: `fabs` в сеттере и в `getPidOutput()`. Регрессии: `Old Pid: negative output limit keeps command sign`, `Old Pid: integral and derivative are symmetric` |
| R3-04 | `gpf/tracker_adapter/simple_exponential_filter.hpp:36`, `slewRatelimiter.hpp:12-27`, `pid_regulator.cpp:44`, `vdb_vrt_tracker_adapter_impl.cpp:93,115,130` | Одно NaN/Inf из телеметрии (FOV/размер/положение рамки) навсегда отравляет состояние: `std::clamp(NaN,…)=NaN`, фильтр и slew-лимитер запоминают NaN, все последующие команды нечисловые | В предпрошлый проход была защищена только валидация `alpha`; сами входные измерения/уставки оставались без проверки | **исправлено**: сеттеры адаптера и `calc()` PID отклоняют нечисловые входы; фильтр и лимитер удерживают последнее корректное значение; конструктор лимитера нормализует шаг. Регрессии: `Adapter: non-finite inputs are rejected`, `PID: NaN error keeps regulator state`, `ExpFilter: NaN/Inf measurement is ignored`, `SlewRateLimiter: NaN/Inf input is ignored` |

## 2. Проверено без находок (с аргументами)

1. **Предыдущие 7 исправлений PID/адаптера — корректны, не «подогнаны под тесты».**
   `m_integ_lim=|output_lim|` в 4-арг конструкторе, симметричный clamp через
   `copysign`, slowdown от `m_interpPidK` (но не только он — см. R3-01),
   `recalcFrameDist()` при смене размера, пересчёт при смене канала,
   `unique_ptr` + `=default` move, валидация `alpha` — все соответствуют
   физике контура. PID без `dt` — сознательный tuning, не является багом.
2. **Владение / move.** `TrackerAdapter` move-only; move-функции `= default`
   перемещают два `unique_ptr`, источник остаётся с нулевыми указателями —
   двойного удаления нет. `m_pSpeedSink` — наблюдатель (сырой указатель), не
   владеет. `GyroPlatformHandler` создаёт адаптер через `new` и не перемещает;
   `~GyroPlatformHandler()` удаляет его ровно один раз. Висячих QThread нет:
   `m_pTimerAdapter`/калибровочные таймеры имеют parent, `m_pTimerForUpdateSpeed`
   удаляется в деструкторе.
3. **Гонки GyroPlatformHandler.** `updateTrackerObject`, `adapterStep`,
   `setActiveLockTracking`, `onTrackerSpeed`, `procSetTrackerChannel` живут в
   одном потоке хендлера (все подключения в `main_app.cpp` — QueuedConnection с
   приёмником-хендлером); `onTrackerSpeed()` вызывается синхронно из `step()`.
   Гонки по `m_yawCorr/m_pitchCorr` и `m_tracking/m_useAdapter` в текущей схеме
   нет. `m_tvFieldWGrad/HGrad/m_irField*` защищены `m_tvFieldMutex`.
4. **initTrackerAdapter / повторный старт.** Ленивое создание и `stopTrackerAdapter()`
   без обнуления `m_pTrackerAdapter` означают повторное использование того же
   адаптера: `stopTracking()` сбрасывает PID/фильтры/лимитер и шлёт (0,0),
   двойного удаления нет. Если настройки меняются «на ходу», пересборки
   коэффициентов не происходит — это **рекомендация**, не баг текущего потока
   управления (см. §3).
5. **FrameSlot / дедупликация.** Seqlock корректен (один писатель, release/acquire
   по `seq`; shallow `cv::Mat`-копия защищена refcount). `frameId` начинается с 1,
   `lastFrameId` с 0 — первый кадр не теряется. SWITCH/REINIT сбрасывают
   трекер и результаты; `frameId` монотонен, поэтому первый кадр нового канала
   обрабатывается. `m_frameWidth/Height` читаются и пишутся только в `run()`.
6. **TrShWrapper.** Обнуление в `update()` не стирает валидный результат между
   кадрами, потому что результат читается сразу после `trackFrame()`; при
   `ok_match==0` обнуление корректно (анти-stale). Цель до первого кадра
   применяется в `initTracker()` после `createTracker()`, валидация по
   `fr_w0/fr_h0 > 0` и полуразмерам корректна. `reset()` очищает флаги захвата.
7. **PID `Pid.cpp` (до R3-03).** Анти-windup ±50 и точная формула P+I+D
   ведут себя симметрично; R3-03 — единственная найденная там ошибка.
8. **Интеграционные тесты** (364 проверки, включая `test_frame_slot.cpp`)
   проходят без изменений — контракт FrameSlot не нарушен.

## 3. Рекомендации (не исправлялись: нет регрессионного стенда в зоне)

| ID | Файл | Что и почему |
|---|---|---|
| R3-R1 | `gpf/GyroPlatformHandler.cpp:86-129, 270-276` | `setDrivePositionMode()` / `turnOffMotors()` останавливают адаптер, но оставляют `m_tracking == true` и `m_lockCompensateGyroDrift == true`. Если трекер продолжает держать захват, последующий `setActiveLockTracking(true,true)` будет проигнорирован (`m_tracking != tracking` ложна) — автосопровождение не возобновится. Нужно: сбрасывать `m_tracking=false` и lock при принудительном выходе из режима трекинга. Для Qt-хендлера нет host-стенда в зоне (integration трогать нельзя), поэтому правка не вносилась. |
| R3-R2 | `gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.cpp:157` | При смене канала сбрасываются только PID, но не экспоненциальные фильтры и slew-лимитеры. На TV→TPV меняется масштаб ошибки (FOV/кадр), поэтому «протухшее» состояние фильтров даёт переходный выброс. Требует решения по tuning, не чисто логический баг. |
| R3-R3 | `gpf/GyroPlatformHandler.cpp:499-505` | `initTrackerAdapter()` не перечитывает настройки у существующего адаптера после изменения конфига во время работы; `setNewKoefs()` есть, но не вызывается. Актуально только при hot-reload конфигурации. |

## 4. Результаты прогонов

```
cmake -S Software/tests/unit -B /tmp/review-unit
cmake --build /tmp/review-unit -j
ctest --test-dir /tmp/review-unit --output-on-failure
  -> tracker_math PASS; /tmp/review-unit/tracker_math_tests: 43 теста, 0 ошибок

cmake -S Software/tests/tracker_stub -B /tmp/review-stub
cmake --build /tmp/review-stub -j
ctest --test-dir /tmp/review-stub --output-on-failure
  -> tracker_stub PASS; 292 проверки, 0 ошибок

Software/tests/run_all.sh /tmp/review-all-full
  -> unit PASS, tracker_stub PASS, integration PASS
  -> integration summary: 364 проверки, 0 ошибок; overall rc=0
```

Итого: 43 + 292 + 364 = **699 проверок, 0 ошибок**.
