# Матрица покрытия тестами qgst-goen220 (RK3588)

Дата: 2026-11-23. Автор: агент B1/B2 (фаза B плана `AGENT_PLAN.md`).
Исходники `Software/src/**` и чужие наборы тестов в ходе работы **не изменялись**;
созданы только `Software/tests/integration/**`, этот файл и обновлён `run_all.sh`.

## 1. Наборы тестов

| Набор | Что проверяет | Где запускается | Как запустить | Результат локального прогона |
|---|---|---|---|---|
| `unit/` (35 тестов) | Чистая математика контура: `PIDRegulator`, `SlewRateLimiter`, `SimpleExponentialFilter`, `TrackerAdapter` (реальные исходники через `white_box`) | **host**, g++ 13, без Qt/OpenCV/QEMU | `cmake -S tests/unit -B … && ctest --test-dir …` | PASS, 35/35 |
| `tracker_stub/` (292 проверки) | `TrShWrapper` на подставном трекере: состояние захвата, center-семантика, отсутствие stale-рамок; модель `frameId` | **host**, g++ 13 + OpenCV4, без Qt | `cmake -S tests/tracker_stub -B … && ./test_tracker_stub` (важно: `build-fix`) | PASS, 292/292 |
| `hardware/` (HW-01…HW-11) | Реальные камеры/ISP, MPP, UART ГСП, латентность, watchdog, целостность config.ini | **только плата RK3588**; на хосте проверен только синтаксис `bash -n` | скрипты `hw_*.sh`, `measure_latency.sh` на-device | НЕ запускались (нет железа) |
| `qemu/smoke_expect.sh` + `run_user.sh` | Приложение целиком под `qemu-user`: старт пайплайна, videotestsrc-fallback, отсутствие SIGSEGV, маркеры UART/ISP | **qemu-user**, кросс-собранный aarch64 бинарник с подставным железом | `tests/qemu/run_user.sh`, `smoke_expect.sh` | Инфраструктура подготовлена; в этом прогоне не запускалась (отдельный сценарий) |
| `integration/` **(новый)** | `SettingsManager`, `CMD_Parser`, `Telemetry`, `FrameSlot`, статический guard строки пайплайна | **qemu-user**, кросс-сборка Qt6 Core/SerialPort/DBus из stage | `run_all.sh` или вручную (см. `integration/README.md`) | PASS, 364 проверки, 0 failed |

`run_all.sh` объединяет host-наборы (`unit`, `tracker_stub`) и новый qemu-набор
(`integration`). qemu-smoke приложения и hardware-скрипты остаются отдельными
сценариями: первый requires собранный демон и заглушки железа, вторые — плату.

## 2. Модуль → тест → место запуска → покрыто

| Модуль / функция | Тест (где конкретно) | host / qemu | Покрыто | Комментарий |
|---|---|---|---|---|
| `PIDRegulator::calc()` | `unit/test_pid_regulator.cpp` ("step frequency changes effective Ki/Kd") | host | ✅ | В т.ч. сознательная зависимость от частоты вызовов (без `dt`) |
| `SlewRateLimiter` | `unit/test_slew_rate_limiter.cpp` | host | ✅ | Ограничение дельты, reset, `max_delta=0` |
| `SimpleExponentialFilter` | `unit/test_simple_exponential_filter.cpp` | host | ✅ | Отклонение NaN/Inf, рекуррентная формула |
| `TrackerAdapter` | `unit/test_tracker_adapter.cpp` | host | ✅ | Gain scheduling по FOV, slowdown, переключение каналов, move-only |
| `TrShWrapper` (реальный `.cpp` + stub) | `tracker_stub/test_tracker_stub.cpp` | host | ✅ | 292 проверки; `objectRectF().cx == 0.5` для `{320,240,40,30}` |
| `FrameSlot::write/read` (seqlock) | `integration/test_frame_slot.cpp` | qemu | ✅ | 600 конкурентных записей, 0 рваных чтений; четность `seq` |
| `FrameSlot`: отсутствие лишнего клона в `read()` | `integration/test_frame_slot.cpp` | qemu | ✅ | Два `read()` подряд дают один и тот же `cv::Mat::u`/`data` (refcount) |
| Дедупликация по `frameId` | `integration/test_frame_slot.cpp` + `tracker_stub` ("повтор work_number") | qemu + host | ✅ | Контракт `frameId`: повтор без записи не отличается от нового; `TrackerThread::run()` пропускает `id == lastFrameId` |
| `SettingsManager::loadSettings()` — дефолты/qBound | `integration/test_settings.cpp` | qemu | ✅ | `Telemetry_Period_MS`, `Step_MS`, `Tracker_FPS`, `TS_Packet_Count`, `FEC.Cols`, camera-check; верхняя и нижняя границы |
| `SettingsManager` — режимы `Telemetry.Angle_Mode` / `MPEG-TS.Encoder_Plugin` | `integration/test_settings.cpp` | qemu | ✅ | signed/unsigned, whitelist с fallback на `mpph265enc` |
| `SettingsManager` — новые ключи `Status_Poll_MS` / `Response_Timeout_MS` | `integration/test_settings.cpp` | qemu | ✅ | Defaults 50/30, qBound 10..1000 / 5..500, round-trip через `writeSetting()` → `loadSettings()` |
| `SettingsManager` — round-trip `writeAllSettings()` | `integration/test_settings.cpp` | qemu | ✅ | Временный INI, изменение 7 полей, повторная загрузка, контроль отсутствия дублей ключей |
| `SettingsManager` — сохранение комментариев/inline-комментариев | — | — | ⚠️ частично | Проверяется только то, что комментарии не мешают round-trip; побайтовое сохранение комментариев — критерий A1/HW-09, здесь не assertится |
| `CMD_Parser::proc_checkCmd()` — валидные UDP-пакеты | `integration/test_cmd_parser.cpp` | qemu | ✅ | CH_ENABLE, SET_SPEED_DEG, TRACKING_EN_4, TURN_OFF_MOTORS, MINI640 cooler |
| `CMD_Parser::proc_checkCmd()` — битые пакеты | `integration/test_cmd_parser.cpp` | qemu | ✅ | Размер ≠516, преамбула/флаг, DST, CODE, 200 мусорных пакетов — поток не валится, следующий валидный пакет разбирается |
| TCP-фрагментация `CMD_PACKET_SIZE=516` | `integration/test_cmd_parser.cpp` | qemu | ✅ | Модель `Network::onTcpReadyRead()`: сборка из 5 кусков; само `Network` не инстанцируется (см. пробелы) |
| `Telemetry::setServiceData()` | `integration/test_telemetry.cpp` | qemu | ✅ | Длина = `sizeof(udp_service_pack)` (524), преамбула 0, флаг 0x0100, CMD/SRC/DST/WORD_COUNT, `sizeof(telematic_status)==512` |
| `Telemetry::setData()` / `setVideoServiceData()` | `integration/test_telemetry.cpp` | qemu | ✅ | Длины буферов, флаги 0x0300 / 0x0200, номер фрагмента, геометрия кадра |
| `Telemetry` режимы `Telemetry.Angle_Mode` | `integration/test_telemetry.cpp` | qemu | ✅ | unsigned 179→179 / -179→181; signed 279→-81, 181→-179; нефинитные углы игнорируются |
| `Telemetry::calcIrFov()` | `integration/test_telemetry.cpp` | qemu | ✅ | Границы таблицы J200: 26.99°/21.73° и 2.75°/2.20° |
| Строка GStreamer-пайплайна | `integration/test_pipeline_string_guard.cpp` | qemu | ⚠️ частично | Статический guard: `gst_parse_launch`, три имени плагинов, `mpeg_ts_encoder_plugin`, `video/x-raw,format=I420`. Динамической проверки сборки графа НЕТ |
| `GST_Wrapper` watchdog / TV-only stale (A2) | — | — | ❌ | Требует реального пайплайна/таймеров/сервиса ISP; только hardware HW-02/HW-11 + логи qemu |
| `mpph265enc` / MPP, `x265enc` в графе | qemu smoke (`fake_hw/config.ini`) | qemu | ⚠️ частично | Подмена энкодера и разбор графа проверяются smoke-сценарием; аппаратное кодирование — только плата (HW-01…HW-04) |
| `Network` (UDP/TCP сокеты, телеметрия 25 Гц, KLV) | — | — | ❌ | Класс инстанцируется только с `GST_Wrapper*`; в integration проверяется только контракт пакетов, не сам сокетный код |
| `Main_app` / таймеры опроса, `GyroPlatformHandler` | — | — | ❌ | Интеграция с ГСП требует UART; конфиг-ключи проверены, поведение — только на плате (HW-07/HW-08) |
| `SerialPort` / `DeviceCommunicator` (115200, connection lost) | qemu smoke (заглушки) | qemu | ⚠️ частично | Проверяется отсутствие SIGSEGV и маркеры инициализации; реальный обмен и загрузка линии не моделируются |
| EV9500M / J200 / LDC20I / IRLens (VISCA, UART) | hardware HW-03…HW-06 | плата | ❌ | железа нет, только `bash -n` скриптов |
| ЛЦУ/LFR, ISP stop→detect→restart | hardware HW-05/HW-11 | плата | ❌ | qemu подменяет `sudo/service/v4l2-ctl` |
| Целостность config.ini после рестарта | `integration/test_settings.cpp` + HW-09 | qemu + плата | ⚠️ частично | Round-trip и дубли проверены; атомарность temp+rename при сбое питания — только на плате |

Легенда: ✅ — покрыто; ⚠️ — частично/статически; ❌ — не покрыто автоматическими тестами; «плата» = реальная RK3588.

## 3. Честные пробелы

1. **Строка пайплайна.** `run_GST_StreamMPEG_TS()` собирает строку локальной `QString`, отдельной
   чистой функции нет. Вызвать `gst_parse_launch()` под qemu нельзя (нет `mpph265enc`,
   `/dev/mpp_service`, v4l2-устройств). Поэтому в integration — только статический guard
   по исходнику; реальная сборка графа и caps-согласование остаются за qemu-smoke и плате.
2. **`Network` / `Main_app` / `GyroPlatformHandler`.** Эти классы требуют живой
   `QCoreApplication` с сокетами, `GST_Wrapper` и UART; в integration они не инстанцируются.
   Их поведение покрывается smoke-прогонами демона и hardware HW-07/HW-08.
3. **Реальное железо.** MPP/H.265, ISP, VISCA/UART, гироплатформа, задержка контура и
   тепловое поведение в qemu-user не моделируются — только на плате (HW-01…HW-11).
4. **Комментарии конфига.** Новый writer A1 сохраняет комментарии и делает atomic
   temp+rename; автотест проверяет round-trip значений и отсутствие дублей, но не
   побайтовое совпадение комментариев и не сбой питания посреди записи (HW-09).
5. **Зависимость от параллельных правок.** Интеграционные тесты собраны отдельно от
   `Software/src/build`: кросс-сборка demona A1/A2/A3 на момент прогона не требовалась.
   Тесты используют реальные `.cpp` модулей, поэтому после правок A1/A2/A3 их нужно
   перепрогонять (`run_all.sh`).
