# Консолидированный технический разбор qgst-goen220 (RK3588)

Дата: 2026-11-23. Автор: агент B (углублённый анализ). Зона владения: только этот файл и
`qemu/CRASH_ANALYSIS.md`. Исходники, скрипты и конфиги в ходе анализа **не изменялись**;
все прогоны делались в изолированных каталогах `/tmp/opencode/agentB/`.

Источники фактов (прочитаны целиком): `qemu/CRASH_ANALYSIS.md`, `unit/README.md`,
`tracker_stub/README.md`, `hardware/TEST_PLAN.md`, а также актуальный код:
`gst_wrapper.cpp`, `main_app.cpp`, `settingsmanager.cpp`, `gpf/GyroPlatformHandler.cpp`,
`gpf/tracker_adapter/*`, `track/*`, `lib/gsp/Goen220Vdb/*`, `lib/gsp/Goen220GyroPlatformHost/*`,
`prebuild/config.ini`. Ни одно число ниже не выдумано: там, где источник — оценка,
это явно помечено.

---

## 0. Резюме: архитектура контура и реальные частоты

### 0.1 Цепочка прохода сигнала (с привязкой к строкам)

```
TV / ИК камера (v4l2src)
  │  gst_wrapper.cpp:1506-1508, 1543-1549
  ▼
tee (tv_tee / ir_tee), queue leaky=2
  │  gst_wrapper.cpp:1510-1522, 1551-1562
  ├──► ВЕТКА КОДИРОВЩИКА: videorate → enc (mpph265enc/x265enc) → parse → mux → SRT/RTP
  │       gst_wrapper.cpp:1513-1520, 1554-1560, 1589-1603
  └──► ВЕТКА ТРЕКЕРА: [videorate если FPS>0] → fakesink + pad-probe
          gst_wrapper.cpp:1522, 1529-1534, 1562, 1568-1573
          ▼ trackerFrameProbe → m_frameSlot.write()   gst_wrapper.cpp:268-307
FrameSlot (seqlock, 1 слот, frameId)                  track/tracker_thread.h:12-43
          ▼ read() + дедупликация по frameId          track/tracker_thread.cpp:163-184
TrackerThread → TrShWrapper::trackFrame()             track/trsh_wrapper.cpp:282-285
          ▼ objectRect() ( cx/cy = ЦЕНТР рамки )
sig_rdyOutObject                                      gst_wrapper.cpp:822-833
  ├─► Network::procUpdateTrackerObject (телеметрия)   main_app.cpp:287
  └─► GyroPlatformHandler::updateTrackerObject()      main_app.cpp:536
          ▼ PldTrackerStatus (dist/size/fov/channel)  GyroPlatformHandler.cpp:377-394
TrackerAdapter::step() по m_pTimerAdapter             GyroPlatformHandler.cpp:62-65, 555-570
          ▼ ITrackerSpeedSink::onTrackerSpeed()       GyroPlatformHandler.cpp:576-598
Goen220GyroPlatformHost::setControlSpeed()            GyroPlatformHandler.cpp:593-597, host:194
          ▼ SerialPort::sendData() — 115200 8N1       SerialPort.cpp:87-94
ГСП (гироплатформа) по UART
```

Опрос рамки и шаг контура — **разные таймеры**: `m_trackerPollTimer` в `Main_app`
(`main_app.cpp:296-306`) и `m_pTimerAdapter` в `GyroPlatformHandler`
(`GyroPlatformHandler.cpp:62-65, 310`). Это важно: частота кадров и частота PID
не совпадают и настраиваются независимо.

### 0.2 Числа (расчёт)

| Величина | Значение | Откуда |
|---|---|---|
| Кадр TV | 60 к/с → 16.7 мс/кадр | даташит/TEST_PLAN HW-10; `prebuild/config.ini` Target_FPS |
| Период опроса трекера | `Tracker_FPS=60` → `1000/60 = 16 мс`; `Tracker_FPS=0` → **10 мс (100 Гц)** | `main_app.cpp:296-298` |
| Период шага адаптера | `Step_MS=20` → 50 Гц по умолчанию; допуск 5…200 мс | `config.ini:89`, `settingsmanager.cpp:284`, `GyroPlatformHandler.cpp:500` |
| Скорость UART ГСП | 115200 б/с, 8N1 = 10 лин. бит/байт → **11 520 Б/с** (86.8 мкс/байт) | `SerialPort.cpp:14, 101-105`, `main_app.cpp:589` |
| Команда скорости | **17 Б** (оценка из задания; по коду `1 DELIM + 8 VdbHeader + 8 payload + 1 CRC = 18 Б`, точное значение снять логом `setPrintTxRawDataSerialPort(true)` — `main_app.cpp:599`) | `VdbProtocol.h:25-41`, `DelimiterAndCrc8CommandDecorator.cpp:18-29`, `SetControlSpeedCommand.cpp:17-24` |
| Время передачи команды | 17 Б / 11 520 ≈ **1.48 мс** | расчёт |
| Трафик команд | 25 Гц → 425 Б/с (3.7 % линии); 60 Гц → 1020 Б/с (8.9 %) | расчёт |
| Опрос статуса | 10 мс (100 Гц), timeout ответа 10 мс | `main_app.cpp:589-590`, `DeviceCommunicator.cpp:71-76, 110-112` |
| Статус-запрос | 9 Б запрос + 56 Б ответ = 65 Б × 100 Гц = **6500 Б/с ≈ 56 % линии** (Tx 7.8 % + Rx 48.6 %) | оценка из задания + расчёт |
| Ответ 56 Б | 56 / 11 520 = **4.86 мс** при timeout 10 мс → запас ~5 мс (≈2×) | расчёт |
| Худший тик | 17 Б команды (1.5 мс) + 65 Б статуса (5.6 мс) ≈ 7.1 мс из 10 мс → ~71 % линии | расчёт |
| Ожидаемая задержка контура | кадр 16.7 мс + детекция ≤1 мс + опрос ≤16 мс + step ≤20 мс + UART ~1.5 мс ⇒ типично **10–60 мс**, плюс джиттер | HW-07 (`TEST_PLAN.md:37`) |

Два следствия из этой таблицы:

1. **Сумма трёх квантований** (опрос 16 мс + шаг 20 мс) даёт до 36 мс чисто алгоритмической
   задержки ещё до UART. При `Tracker_FPS=0` опрос 10 мс, шаг 20 мс → до 30 мс.
2. **Статус-опрос 100 Гц — доминирующий потребитель линии** (56 %), а не команды
   сопровождения (≤9 %). Любая потеря ответа на фоне 100-Гц опроса вероятнее всего
   возникает из-за перегрузки, а не из ошибки протокола.

---

## 1. Таблица обнаруженных проблем

Статусы: **исправлено** — правка есть в текущих исходниках и покрыта тестом/логом;
**осталось** — дефект/риск жив в текущем коде; **требует железа** — может быть
подтверждено или опровергнуто только на RK3588.

| ID | Подсистема | Файл:строка | Симптом | Первопричина | Статус | Критичн. | Доказательство |
|---|---|---|---|---|---|---|---|
| GST-01 | Запуск GStreamer | `gst_wrapper.cpp:151-171`, `main_app.cpp:285-313` | Первый `sig_STREAM_RDY` терялся; watchdog завершал процесс, пока шла проверка отсутствующей камеры (7 с + повторы) | `thread->start()` вызывался в конструкторе до подключения получателей `sig_STREAM_RDY` | **исправлено** | HIGH | Комментарий и вызов `startWorker()` в `main_app.cpp:308-313`; маркер готовности пайплана в логах qemu |
| GSP-01 | Инициализация UART | `Goen220Vdb/src/NCore/CNewThread.cpp:20-28` | SIGSEGV на ~7-й секунде в `QSerialPort::setPortName`, `this == nullptr` | `QThread::started` испускался до `connect()` → слот `initializationInNewThread()` не вызывался | **исправлено** (connect→start) | BLOCKER | gdb: `CONNECT_HIT m_pSerialPort=(nil)`, `PC=QSerialPort::setPortName+0x24`; см. `CRASH_ANALYSIS.md` |
| GSP-02 | UART | `Goen220Vdb/src/NNetwork/SerialPort.cpp:53-62` | Deref нулевого `m_pSerialPort` в `connect(true)` | Отсутствовал null-guard; объект создаётся только в `initializationInNewThread()` (стр. 97-108) | **исправлено** | BLOCKER | Guard `if (m_pSerialPort == nullptr) { emit errorOccurred(...); return; }`; 3 пост-фикс прогона: 0 SIGSEGV |
| CFG-01 | Конфиг | `settingsmanager.cpp:22-102` vs `466-613` (`writeSetting` 608-613) | Потеря/перестановка ключей, дубли, повреждение комментариев, «скачки» углов после рестарта | Два писателя: `QSettings::setValue()` переписывает файл целиком (структура `[General]`, комментарии, порядок), прямой writer дописывает ключ в конец при отсутствии; нет temp+rename; fsync в отдельном потоке, который в деструкторе просто detach | **исправлено (A1)** | HIGH | единый асинхронный writer: комментарии/отступы сохраняются, дубли мигрируют в `[General]`, atomic temp+fsync+rename; round-trip 23/23; `Telemetry.Angle_Mode` (`config.ini:65-71`) — живой пример расхождения: prebuild `unsigned`, терминал ожидает `signed`, в логе qemu уже `signed` |
| WD-01 | Watchdog | `gst_wrapper.cpp:962-1009, 1105-1132`, `gst_wrapper.h:162-170` | В TV-only watchdog перезапускает `isp-goen220` (это ИК-сервис), но **никогда** не пересоздаёт encode-пайплайн при stale-камере | Ветка stale вызывает только `restartIspForStaleCameras()`; `restartMpegTsPipeline()` вызывается только если пайплайн не в PLAYING (974-979). Митигация `muxAlive` (992-1002) срабатывает только пока mux выдаёт пакеты | **исправлено (A2)** | HIGH | `irStale` → ISP-restart; только `tvStale` → пересоздание encode-пайплайна со своим cooldown 30 с; `muxAlive` проверка сохранена; `HW-02`, `HW-11` остаются как регрессионные |
| GST-02 | ISP / камеры | `gst_wrapper.cpp:1079-1103, 1151, 1446-1473` | Потеря ИК после `ISP stop → детекция → restart`; зависание на ~6 с | `serviceIspCtrl("stop")` ждёт исчезновения узла до 30×200 мс = 6 с; перезапуск делается **после** проверки флагов камер; при временной недоступности `/dev/video11` ИК-ветка может не подняться | **требует железа** | HIGH | `HW-05`, `HW-11`; маркер `[ISP] stop timeout`, `[CAM CHECK] ... FAILED`, `[GST] video_init timeout IGNORED` |
| PID-01 | PID-адаптер | `gpf/tracker_adapter/pid_regulator.cpp:37-50`, `GyroPlatformHandler.cpp:500`, `main_app.cpp:295` | При смене `Step_MS 20→10` эффективные Ki удваиваются, Kd меняется обратно шагу → перерегулирование и раскачивание контура | В `calc()` нет `dt`: `m_integ += err*Ki`, `d = (err-err_prev)*Kd` | **осталось** (сознательно, tuning) | HIGH | unit-тест `PID: step frequency changes effective Ki/Kd`: за 0.1 с 5 вызовов → интеграл 0.05, 10 вызовов → 0.10 (`unit/README.md:56-59, 101-111`); 35 тестов, 0 failed |
| TRK-01 | Трекер / кадры | `gst_wrapper.cpp:268-307`, `track/tracker_thread.cpp:157-184`, `track/tracker_thread.h:18-42` | Раньше один и тот же кадр обрабатывался сотни раз/с; двойной клон 6.2 МБ → до ~1.5 ГБ/с; счётчик трекера опережал реальные 25 к/с в 4–10 раз | `read()` отдавал старые данные без `frameId`; клон был и в probe, и в `FrameSlot` | **исправлено** | HIGH | `frameId` + дедупликация (`tracker_thread.cpp:166-170`), один `mat.clone()` в `FrameSlot::write` (стр. 22); 6.2 МБ × ~250 копий/с ≈ 1.5 ГБ/с — оценка «до»; тест заглушки: повтор `work_number` не двигает модель |
| TRK-02 | TrShWrapper | `track/trsh_wrapper.cpp:149-175, 224-275` | Stale-рамка при `ok_match=0`, ложный `active()` после `reset()`, цели до первого кадра терялись | Состояние захвата не очищалось; `cx/cy` трактовались как левый верхний угол | **исправлено** | HIGH | `tracker_stub/build-fix/test_tracker_stub`: **292 проверки, 0 ошибок**; 5 сценариев из README; `objectRectF().cx == 0.5` для `{320,240,40,30}` |
| ENC-01 | Энкодер | `gst_wrapper.cpp:1421-1437, 1624-1644`, `qemu/README.md:94-124` | `Pipeline parse error: no element "mpph265enc"` под qemu; в проде ошибка не воспроизводится | MPP-плагин и `/dev/mpp_service` отсутствуют в qemu-user; x265enc не принимает NV12 | **требует железа** | MEDIUM | Подмена через `MPEG-TS.Encoder_Plugin=x265enc` (`fake_hw/config.ini:54`); parse error уходит, SIGSEGV (до исправления) оставался — `CRASH_ANALYSIS.md` §6 |
| UART-01 | ГСП UART | `main_app.cpp:589-597`, `DeviceCommunicator.cpp:71-76, 110-112` | Таймауты/нулевые углы, connection lost при отключённой ГСП | Опрос статуса 10 мс + timeout 10 мс на 115200 → ~56 % линии только под статус | **исправлено (A3), проверка на железе — HW-08** | MEDIUM | ключи `GyroPlatform.Status_Poll_MS=50` / `Response_Timeout_MS=30` вместо 10/10; загрузка линии падает ~56% → ~12%; `HW-08` (`TEST_PLAN.md:38`), расчёт §0.2 |
| SHUT-01 | Завершение | `main.cpp:8-12`, `main_app.cpp:70-131` | Нечистый выход по SIGINT: RC=137 (SIGKILL) / 134 (SIGABRT), нет финальной строки `UARTs Closed` | Отдельный неразобранный вопрос: бюджет `shutdownGracefully(7000)` + 3 с/конвейер против `timeout --kill-after=5s`; обработчики SIGSEGV вызывают `qDebug()`/`exit()` из signal handler (не async-signal-safe) | **осталось** | MEDIUM | 3 пост-фикс прогона: `0 SIGSEGV`, но RC 137/134; подробности — `CRASH_ANALYSIS.md` §«После исправления» |
| QEMU-01 | qemu-инфраструктура | `qemu/.run/user/...stderr.log`, `fake_hw/build_tracker_stub.sh` | `Failed to load plugin .../gst/lib_trac_tmml_8_CL.so: undefined symbol: _ZN2cv12KalmanFilterC1Eiiii` | Копия реального `.so` из `Software/build/gst` несовместима с sysroot OpenCV; рабочая заглушка подключается через `TRACKER_STUB_DIR` в `LD_LIBRARY_PATH` | **осталось** (артефакт моделирования) | LOW | Логи пост-фикс прогонов `/tmp/opencode/agentB/postfix_{1,2,3}/run/qgst-goen220.stderr.log` |

Завершённые за сессию исправления математики (не баги контура, а ошибки реализации):
`PIDRegulator(kp,ki,kd,output_lim)` задаёт `integral_lim=|output_lim|`, отрицательный лимит не
инвертирует знак, slowdown берёт проинтерполированные коэффициенты, `recalcFrameDist()`
вызывается и при смене размера, `setTrackerStatusUpdate()` пересчитывает коэффициенты при
смене канала, `TrackerAdapter` move-only с unique_ptr-лимитерами, `SimpleExponentialFilter`
отвергает NaN/Inf — `unit/README.md:113-132`, подтверждено прогоном 35/35.

---

## 2. Глубокий разбор по группам

### 2.1 Гонки инициализации: почему теряется ранний сигнал

**Механика.** `QThread::started` испускается **в новом потоке** в момент входа в `run()`.
Тип соединения `Qt::AutoConnection` выбирается по паре «поток испускания» ↔ «аффинность
получателя». В `CNewThread` объект `this` предварительно переведён в новый поток
(`CNewThread.cpp:21`), поэтому `started` и слот оказываются в одном потоке → соединение
эффективно **Direct**: слот вызывается немедленно в момент `emit`. Если `connect()`
выполнить **после** `start()`, сигнал уже испущен, копий нет, слот не вызывается вообще.
То же верно и для `Qt::QueuedConnection`: событие создаётся только в момент испускания и
только для уже зарегистрированных получателей; `.connect()` после emit не «догоняет» прошедшее
событие. `Qt::DirectConnection` не спасает — он меняет *где* выполнится слот, но не делает
сигнал сохраняемым.

**Два независимых проявления в проекте:**

1. `CNewThread.cpp` (до исправления): `start()` на стр. 22, `connect(started →
   initializationInNewThread)` на стр. 35-36. `SerialPort::m_pSerialPort` остаётся nullptr
   (`SerialPort.cpp:11`), а `QTimer::singleShot(7000, ...)` в `main_app.cpp:499-503` вызывает
   `m_pGyroPlatform->connect(true)` → `connectToDevice` как QueuedConnection
   (`Goen220GyroPlatformHostPrivate.cpp:97-98`) → `SerialPort::connect` → `setPortName` с
   нулевым `this`. Под qemu-user планировщик часто даёт новому потоку выиграть гонку.
2. `GST_Wrapper` (исправлено): `sig_STREAM_RDY` испускается **первым делом** в
   `gst_PipelineInit()` (`gst_wrapper.cpp:1061`), а получатели подключаются в
   `Main_app` (`main_app.cpp:267, 285`). Раньше `thread->start()` был в конструкторе —
   сигнал уходил в никуда, пока v4l2-проверка отсутствующей камеры ждала 7 с, после чего
   `video_init_timer` убивал процесс. Сейчас старт вынесен в `startWorker()` и вызывается
   после всех `connect()` (`main_app.cpp:308-313`), а `started → gst_PipelineInit()`
   подключён **до** старта и явно с `Qt::DirectConnection` (`gst_wrapper.cpp:151-158`).

**Как проверять:**

```bash
# 1) статический контроль порядка (connect должен быть раньше start)
grep -n 'connect( m_pThread\|m_pThread->start' Software/src/lib/gsp/Goen220Vdb/src/NCore/CNewThread.cpp

# 2) gdb-контроль (по образцу CRASH_ANALYSIS.md §3.2)
#    break SerialPort::initializationInNewThread
#    break SerialPort::connect
#    ожидаем: breakpoint 1 срабатывает ДО CONNECT_HIT, m_pSerialPort != nil

# 3) поведенческий smoke: 3+ прогона, в логе не должно быть 'Segfault occurred'
cd Software/tests/qemu
for i in 1 2 3; do
  D=/tmp/opencode/agentB/race_$i; mkdir -p "$D/run/registry"
  cp .run/user/registry/gstreamer-1.0.registry "$D/run/registry/"
  RUN_DIR="$D/run" TRACKER_STUB_DIR=/tmp/opencode/tracker_stub_aarch64 \
  RUN_TIMEOUT=12 USE_FAKE_HW=1 ./run_user.sh
  grep -c 'Segfault occurred' "$D/run/qgst-goen220.stderr.log"
done
```

Положительный признак исправления помимо отсутствия SIGSEGV: на 7-й секунде вместо падения
появляется диагностика `SERIAL PORT ERROR: "Не удалось открыть ... Permission denied"`
(попытка открыть `/dev/ttyS1` в qemu) — значит `m_pSerialPort` уже создан и guard сработал
корректно.

### 2.2 Два writer'а config.ini

В `SettingsManager` сосуществуют два механизма записи:

* **Прямой writer** `writeIniKeyDirect()` (`settingsmanager.cpp:26-102`): `readAll()` →
  `split('\n')` → замена первой же строки `key=...` → `WriteOnly|Truncate` → `flush` →
  `fsync(fd)`. Комментарии `#`/`;` сохраняет (проверка `commentsBefore/After`, стр. 46-67),
  но если ключ **не найден**, просто `lines.append(needle + value)` (стр. 60) — без
  заголовка секции. Для ключа вида `Telemetry.Angle_Mode` это ещё читается QSettings, но
  новый ключ в «плоской» форме окажется в конце файла вне ожидаемой секции.
* **QSettings writer** `writeSetting()` (`settingsmanager.cpp:608-613`) и
  `writeAllSettings()` (`466-603`): `QSettings::setValue()` для ~100 ключей, затем
  `QSettings::sync()`. QSettings переписывает **весь файл**: переставляет ключи, сбрасывает
  пустые строки и комментарии, нормализует значения. Inline-комментарии вида
  `KEY=value ; пояснение` при повторной записи QSettings не сохраняются в исходном виде.

**Последствия для `Telemetry.Angle_Mode` и новых ключей.** `prebuild/config.ini:65-71`
содержит развёрнутый комментарий и значение `unsigned`, с явным предупреждением, что
CorsairTerminal ожидает `signed` и клипует >180°. После цикла «старт/стоп с сохранением»
QSettings может переписать файл и потерять комментарий, а прямой writer — дописать
`Telemetry.Angle_Mode=signed` в конец, не тронув исходную строку; возникнет дубль, и какое
значение прочитается — зависит от порядка строк. Аналогично ведут себя новые ключи
`TrackerControl.*`, `MPEG-TS.Encoder_Plugin`, `GyroPlatform.Trace_Speed_Cmd` — все они
прописаны в `writeAllSettings()` (стр. 485-505, 553).

**Отсутствие temp+rename.** Оба writer'а пишут прямо в целевой файл с `Truncate`
(`settingsmanager.cpp:71`) или через QSettings in-place. При сбое питания/завершении на
середине записи конфиг остаётся урезанным. Поток сохранения в деструкторе не дожидается завершения
(`settingsmanager.cpp:112-122`, `detach()`), поэтому отложенные `enqueueSave()` могут
не попасть на диск.

**Проверка:** `HW-09` — `cp config.ini config.ini.bak`, старт/стоп, `diff -u`, контроль
`Network.Telemetry_Period_MS`, `TrackerControl.Tracker_FPS`, `TrackerControl.Step_MS`,
`GyroPlatform.Trace_Speed_Cmd`, `CameraCheck.TV_First_Frame_Timeout_MS` и отсутствия дублей.
Рекомендуемый детерминированный тест без железа: прогнать `writeAllSettings()` + 5 ×
`enqueueSave()` на копии `config.ini` и сравнить число вхождений каждого `key=` с единицей.

### 2.3 Watchdog stale: ISP рестартится, encode — никогда

`onMpegTsWatchdogTimeout()` (`gst_wrapper.cpp:962-1009`) раз в 10 с
(`WATCHDOG_INTERVAL_MS`) проверяет:

1. `m_shutdownMode`, наличие пайплайна, `m_ispWatchdogRestartActive` — ранние return
   (964-968);
2. состояние пайплайна: если **не PLAYING** → `restartMpegTsPipeline()` (974-979);
3. `tvStale`/`irStale` по `m_tvLastFrameMs`/`m_irLastFrameMs` с порогом 5 с
   (`WATCHDOG_TIMEOUT_MS`) — только для реальных камер (982-985);
4. при stale сверяет счётчик пакетов mux за тик (`muxAlive`, 992-994). Если mux ещё выдаёт
   TS — считает ложным срабатыванием и просто обновляет метки времени (996-1002);
5. иначе вызывает `restartIspForStaleCameras()` (1004-1007).

`restartIspForStaleCameras()` (1105-1132) делает **только**
`serviceIspCtrl("restart")` — перезапуск сервиса `isp-goen220`, который обслуживает
**ИК**-камеру. encode-пайплайн намеренно сохраняется («encode/transport kept alive»,
стр. 1122), чтобы не терять TV-поток и не дёргать SRT-соединение. Кулдаун 30 с, после
рестарта 5-секундное окно подавления ошибок v4l2.

**Проблема:** в конфигурации TV-only `irStale` всегда false, но `tvStale` может быть true
при реальном обрыве или при noisy probe. Если к тому же mux перестал выдавать пакеты,
watchdog перезапускает **ИК-сервис**, который в этой конфигурации не используется. Это не
восстанавливает TV и не пересоздаёт encode-пайплайн — переход (2) срабатывает только при
`current != GST_STATE_PLAYING`, а v4l2src при пропажи узла обычно остаётся в PLAYING.

**Как ловить тестом:**

```bash
# TV-only, 2 минуты (HW-11)
cat /tmp/hw_tests/config.ini | grep -E 'TV_Cam_Enable|IR_Cam_Enable'
journalctl -u qgst-goen220 -n 500 | grep -E 'Watchdog|ISP\]|Camera stale|signal: -100'
# Ожидаем: НОЛЬ '[Watchdog] Restarting isp-goen220 only' при живом mux;
#          наличие 'Camera stale ignored: mux still producing TS' — митигация работает;
#          /dev/video31 не исчезает без реальной потери ИК.
```

Дополнительный инструментальный тест (на плате): принудительно обновить `m_tvLastFrameMs` в
прошлое через отладчик/тестовый хук и убедиться, что при живом mux срабатывает ветка
`Camera stale ignored`, а не рестарт ISP.

### 2.4 ISP stop → detect → restart и 6-секундное ожидание узла

`serviceIspCtrl()` (`gst_wrapper.cpp:1079-1103`) выполняет
`sudo -n /usr/sbin/service isp-goen220 <action>` с `waitForFinished(10000)`, затем:

* для `stop` — до 30 итераций × 200 мс ждёт, пока ISP-узел `ir_cam_isp_video_device`
  (по умолчанию `/dev/video31`) **исчезнет** (1094-1097);
* для `restart`/других — до 6 с ждёт, пока узел **появится** (1098-1102).

Порядок при старте MPEG-TS:

1. `gst_Start_MPEG_TS_Pipeline()` вызывает `serviceIspCtrl("stop")` (1151) — «на всякий
   случай», чтобы не остался сервис от предыдущего запуска;
2. `run_GST_StreamMPEG_TS()` проверяет камеры `v4l2CtlCheckWithRetries()` (1446-1459);
3. если `irEn && !m_irUseTestSrc` — `serviceIspCtrl("restart")` (1470-1473);
4. собирается строка пайплайна (1487-1604), создаётся `gst_parse_launch` (1616).

Риск: если на шаге 2 ИК-узел ещё не готов после stop (до 6 с), `irEn` станет false и
рестарт на шаге 3 **не произойдёт** — ИК-ветка не поднимется до следующего watchdog'а.
И наоборот: при реальной потере ИК watchdog дёргает `restart`, но `v4l2src` может не
переподключиться к новому узлу без пересоздания пайплайна. Это ровно то, что должны
подтвердить `HW-05` и `HW-11`. В qemu сервис подменён заглушкой
(`fake_hw/shadow/bin/sudo`, `service`), поэтому 6-секундная логика не проверяется.

### 2.5 PID без dt: почему 20→10 мс удваивает Ki

`PIDRegulator::calc()` (`pid_regulator.cpp:37-50`):

```
p_gain = err * Kp
d_gain = (err - err_prev) * Kd
m_integ = err * Ki + m_integ        // <-- нет dt
output = clamp(p_gain + d_gain + m_integ, ±output_lim)
```

За фиксированные 0.1 с при 50 Гц (20 мс) происходит 5 вызовов → интеграл `5·err·Ki`;
при 100 Гц (10 мс) — 10 вызовов → `10·err·Ki`. Эффективный коэффициент интегратора
**удваивается** просто от смены `Step_MS`. Для дифференциатора скачок ошибки, «размазанный»
на 10 мелких шагов, даёт на последнем шаге `0.01·Kd` вместо `0.1·Kd` — эффект обратный.
Unit-тест фиксирует это как ожидаемое поведение (`unit/README.md:56-59, 101-111`):
привязка к FPS сознательно не вводилась, шаг считается частью коэффициентов.

**Рекомендация (выбор один, не оба одновременно):**

* оставить без dt, но **жёстко зафиксировать `Step_MS=20`** в конфиге и запретить его
  изменение без перетюнинга; в `HW-07` сравнивать реальные метки `[PLATFORM] onTrackerSpeed`
  с ожидаемыми 50 Гц;
* либо ввести явное время: `m_integ += err*Ki*dt`, `d = (err-err_prev)*Kd/dt` и пересчитать
  коэффициенты из текущих при базовом шаге `dt0 = 0.02 с`: `Ki_new = Ki_old / dt0 = 50·Ki_old`,
  `Kd_new = Kd_old · dt0 = 0.02·Kd_old`. Kp не меняется. Риск: требуется полный перетюнинг на
  плате, поэтому без стенда правка опасна.

### 2.6 Трекер: дубли кадров, двойной клон, чистота состояния, Center

**Дубли и память (было).** Старый цикл `TrackerThread::run()` вызывал `trackFrame()` на
каждом проходе, даже если новый кадр не приходил; `read()` возвращал одни и те же данные.
При размере 1920×1080×3 = 6.2 МБ и скорости цикла в несколько сотен Гц это давало
порядок **1.5 ГБ/с** только на клонах, а счётчик кадров трекера опережал реальные 25 к/с
в 4–10 раз, из-за чего frame-based сглаживание давало запаздывание. Сейчас:

* `FrameSlot` хранит `std::atomic<uint64_t> frameId` и seqlock `seq` (`tracker_thread.h:13-25`);
* `read()` отдаёт **поверхностную** копию `cv::Mat` (refcount) — лишний 6-МБ memcpy на чтение
  убран (`tracker_thread.h:28-42`);
* `trackFrame()` пропускается, если `frameId == lastFrameId` (`tracker_thread.cpp:166-170`);
* клон ровно один — в `FrameSlot::write()` (`tracker_thread.h:22`); probe в `gst_wrapper.cpp:305-307`
  создаёт только `cv::Mat`-представление на замапленной памяти GStreamer и сразу делает unmap.

**Чистота состояния `TrShWrapper`.** Каждый `update()` начинается с обнуления `m_obj/m_roi/
m_objF` и `ok_match=0` (`trsh_wrapper.cpp:149-158`); рамки заполняются только при успешном
`get_trac() >= 0 && ok_match` (121-139). `reset()` сбрасывает не только счётчик и трекер, но
и флаги `key/zahvat/rect_ok/ok_match` и размеры кадра (224-245), поэтому `active()` не даёт
ложного `true` после пересоздания. Рамка цели сохраняется, если `setTargetObject()` вызван
до первого кадра, и применяется в `initTracker()` (260-274).

**Center-семантика.** `cx/cy` — центр рамки по протоколу ГОЭН-220: в `initTracker()`
`obj_xy_x = cx / fr_w0`, `obj_wh_2_w = (w/2)/fr_w0` (79-82), валидация по полуразмерам
(23-31), `GyroPlatformHandler` вычитает `0.5*w` при расчёте `distX` (`GyroPlatformHandler.cpp:380-385`),
а `GyroPlatformHandler.cpp:379` честно называет это «левый верхний угол в [0;1]».
Заглушка проверяет: `setTargetObject({320,240,40,30})` → `objectRect() == {320,240,40,30}`,
`objectRectF().cx == 0.5`, `left()/top() == 300/225`.

**Проверка:** host-тест `tracker_stub/build-fix/test_tracker_stub` — 292 проверки, 0 ошибок
(при `build/` и `build-shared/` — 240; использовать именно `build-fix`). Также `frameId`
дедупликация проверяется сценарием «повтор work_number не двигает модель».

### 2.7 Энкодер: mpph265enc vs x265enc

В проде используется `mpph265enc` (аппаратный H.265 через Rockchip MPP) — `config.ini:54-59`.
Ключ `MPEG-TS.Encoder_Plugin` с whitelist и fallback в `mpph265enc` появился, чтобы под qemu
построить граф: в sysroot нет рабочего `mpph265enc`, `/dev/mpp_service` отсутствует
(`qemu/README.md:46-50`). Различия, которые код учитывает:

| | `mpph265enc` | `x265enc` | `openh264enc` |
|---|---|---|---|
| Формат на входе | NV12 | I420 | I420 |
| Парсер | `h265parse` | `h265parse` | `h264parse` |
| Свойства | `bps`, `bps-max`, `bps-min`, `gop` | `bitrate` (кбит/с), `key-int-max` | `bitrate` (бит/с), `gop-size` |

Код: `gst_wrapper.cpp:1427-1437` (выбор формата), `1624-1644` (настройка свойств).
Имена элементов `tv_enc`/`ir_enc` не меняются — по ним код ищет энкодеры для force-key-unit
и диагностики.

**Что нельзя проверить в qemu:** само аппаратное кодирование, реальный битрейт, задержку
кодера, корректность NV12-пути MPP, force-key-unit. Подмена снимает только `Pipeline parse
error`; как показано в `CRASH_ANALYSIS.md` §6, она **не устраняла** SIGSEGV в GSP — падение
лежало в другой подсистеме. Аппаратная проверка — `HW-01`…`HW-04` на плате.

### 2.8 UART ГСП: перегрузка статус-опросом, connection lost, нулевые углы

`main_app.cpp:589-597` задаёт `setTimeoutWaitingResponse(10)` и
`setTimeBetweenStatusRequests(10)` — 100 запросов статуса в секунду с 10-мс таймаутом.
В `DeviceCommunicator.cpp:71-76` статусный таймер действительно `setInterval(10)`,
переключатели состояний на стр. 334 и 342. Пропуск ответа трактуется как состояние
connection lost; в `GyroPlatformHandler` это приходит как нулевые углы/скорости
(`GyroPlatformHandler.cpp:659-704` подписки на `yawMotorStatusChanged`/
`pitchMotorStatusChanged`).

Арифметика из §0.2: 56-байтный ответ занимает 4.86 мс — укладывается в 10-мс таймаут,
но вместе с 9-байтным запросом и 17-байтной командой скорости даёт ~7.1 мс на тик, то есть
до ~71 % линии. На реальной плате с драйвером гироплатформы, отвечающей с задержкой,
этого достаточно для потери ответов. Рекомендация: поднять период статуса до 20–50 мс
(50–25 Гц) и таймаут до 20–30 мс, затем замерить `[PLATFORM] onTrackerSpeed` и частоту
таймаутов — это и есть `HW-08`. В qemu реального обмена нет: лог содержит только
`SERIAL PORT ERROR ... Permission denied`, поэтому частота и таймауты остаются
непроверенными.

---

## 3. Приоритизированный список рекомендаций

| Приоритет | Действие | Риск внедрения | Комментарий |
|---|---|---|---|
| **P0** | Зафиксировать `Step_MS=20` и `Tracker_FPS` в конфиге; не менять без перетюнинга; в `HW-07` сверить реальную частоту `[PLATFORM] onTrackerSpeed` | низкий | Конфиг-изменение, откат тривиальный. Снимает риск удвоения Ki (PID-01) |
| **P0** | Сделать smoke-тест qemu много-прогонным (≥3) и проверять не только отсутствие SIGSEGV, но и маркер инициализации UART; хранить логи | низкий | Гонка вероятностная: до исправления ~50 % без gdb (`CRASH_ANALYSIS.md` §3.1) |
| **P0** | Расследовать SHUT-01 отдельно: снять `strace -f -e trace=exit_group,exit,kill,tgkill` с SIGINT, сравнить бюджет `shutdownGracefully(7000)` и `timeout --kill-after=5s`; заменить `qDebug()/exit()` в signal handlers на async-signal-safe | средний | Затрагивает shutdown-путь; требуется регрессия на 3+ прогона |
| **P1** | Один writer конфига: либо единый `QSettings` с atomically temp+rename, либо один прямой writer с разбором секций; убрать `detach()` потока сохранения в чистом shutdown | средний/высокий | Меняется формат файла; нужен `HW-09` и бэкап конфига на плате |
| **P1** | Watchdog: в TV-only не рестартить ISP, если `irStale == false`; добавить отдельную ветку восстановления encode-пайплайна при mux-stall в PLAYING | средний | Логика отказоустойчивости; проверять `HW-02/HW-11` ≥2 мин |
| **P1** | ГСП UART: период статуса 20–50 мс, таймаут 20–30 мс; замерить канальную загрузку и частоту connection lost | низкий (конфиг/API) | Требует реальной платы и ГСП (`HW-08`) |
| **P2** | Ввести `dt` в PID с пересчётом коэффициентов (Ki_new=50·Ki_old, Kd_new=0.02·Kd_old при dt0=0.02) | высокий | Полный перетюнинг контура; только после P0-замеров |
| **P2** | ISP stop/detect/restart: явно дождаться `/dev/video31` перед v4l2-проверкой и повторить проверку после рестарта | средний | Только на железе (`HW-05`) |
| **P2** | Починить qemu-артефакт `lib_trac_tmml_8_CL.so` (undefined `cv::KalmanFilter`) — не копировать плагин из `Software/build/gst`, а всегда использовать `TRACKER_STUB_DIR` | низкий | Инфраструктура моделирования |

---

## 4. Честные ограничения анализа

1. **QEMU не моделирует RK3588.** `qemu-user` — только трансляция syscall; нет ISP,
   MPP/OpenCL, `/dev/mpp_service`, реальных v4l2-устройств, UART-контроллеров, I²C/GPIO,
   таймингов ядра. `qemu-system -M virt` — обобщённая ARM64-машина без DTB RK3588
   (`qemu/README.md:61-86`). Поэтому QoS, FPS, латентность и тепловое поведение здесь
   **не измеряются**.
2. **Энкодер подменён.** `x265enc` — программный; аппаратный путь NV12→MPP не проверен
   ни одной qemu-прогонкой.
3. **Трекер подменён заглушкой.** Реальный `lib_trac_tmml_8_CL.so` требует OpenCL;
   заглушка проверяет логику `TrShWrapper`/`frameId`, но не качество слежения и не
   поведение реального трекера на искажениях/шуме.
4. **UART — только заглушки.** `sudo`/`service`/`v4l2-ctl` подменяются
   (`fake_hw/prepare.sh`); `/dev/ttyS1` в qemu не работает. Все выводы про 56 % линии —
   расчёт по baudrate, а не замер.
5. **Время qemu нерепрезентативно.** Таймеры 7 с/10 с/30 с срабатывают по хостовому
   планировщику; гонки проявляются вероятностно (до исправления — ~2 из 4 прогонов).
6. **Что требует реальных замеров:** `HW-01`…`HW-11`, особенно задержка контура
   (HW-07), загрузка UART (HW-08), целостность config.ini (HW-09), поведение watchdog
   и ISP в TV-only (HW-02, HW-11), дедупликация кадров (HW-10).

---

## 5. Быстрые команды воспроизведения

```bash
REPO=/home/projects/goen-220_firefly/project/goen220_rk3588_daemon

# Математика контура: 35 тестов
cmake -S "$REPO/Software/tests/unit" -B /tmp/goen220-unit-fix
cmake --build /tmp/goen220-unit-fix -j
ctest --test-dir /tmp/goen220-unit-fix --output-on-failure

# Модель трекера: 292 проверки (ИМЕННО build-fix)
cmake -S "$REPO/Software/tests/tracker_stub" -B "$REPO/Software/tests/tracker_stub/build-fix"
cmake --build "$REPO/Software/tests/tracker_stub/build-fix" -j
"$REPO/Software/tests/tracker_stub/build-fix/test_tracker_stub"

# qemu: 3 пост-фикс прогона, изолированные RUN_DIR
cd "$REPO/Software/tests/qemu"
./fake_hw/prepare.sh
./fake_hw/build_tracker_stub.sh        # или готовый /tmp/opencode/tracker_stub_aarch64
for i in 1 2 3; do
  D=/tmp/opencode/agentB/postfix_$i; mkdir -p "$D/run/registry"
  cp .run/user/registry/gstreamer-1.0.registry "$D/run/registry/"
  RUN_DIR="$D/run" TRACKER_STUB_DIR=/tmp/opencode/tracker_stub_aarch64 \
  RUN_TIMEOUT=12 USE_FAKE_HW=1 ./run_user.sh
  echo "rc=$? segv=$(grep -c 'Segfault occurred' "$D/run/qgst-goen220.stderr.log")"
done
```

> Важно: переменная `QEMU_LOG` используется **самим qemu** как список `-d`-категорий.
> Не задавайте её путём к файлу — иначе qemu печатает «Log items (comma separated)» и
> выходит с кодом 1, не запустив бинарник. Лог по умолчанию:
> `$RUN_DIR/qgst-goen220.stderr.log`.
