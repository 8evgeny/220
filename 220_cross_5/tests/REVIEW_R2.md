# REVIEW R2 — повторный аудит `gst_wrapper`

**Дата:** 2026-11-23
**Ревизор:** R2
**Зона владения:** `Software/src/app/gst_wrapper.h`, `Software/src/app/gst_wrapper.cpp`, отчёт `Software/tests/REVIEW_R2.md`
**Метод:** статический разбор кода + сопоставление с git-diff предыдущих правок (A2 / энкодер / RTP) + динамическая проверка сборки строки пайплайна через `gst-launch-1.0` на хосте (GStreamer 1.x, `x265enc`, `openh264enc`).

## 1. Находки

| ID | Файл:строка (после исправления) | Симптом | Причина | Исправление / рекомендация | Статус |
|---|---|---|---|---|---|
| **BUG-R2-1** | `Software/src/app/gst_wrapper.cpp:1641-1655` (IR-ветка `run_GST_StreamMPEG_TS`) | При `MPEG-TS.Encoder_Plugin=x265enc` / `openh264enc` **с реальной ИК-камерой** граф не собирается: `gst-launch` выдаёт `не удалось соединить ir_flip и ir_enc`; IR-ветка молчит, mux ожидает `sink_257`, TV-поток тоже встаёт. В QEMU (IR-videotestsrc с `format=I420`) дефект не проявляется, поэтому весь набор из 691 проверки проходил. | В ИК-encoder-ветке **не было `videoconvert` с привязкой формата**. `encRawFmt` (I420 для x265enc/openh264enc, NV12 для mpph265enc) подставлялся только в TV-ветку (`:1599`). Реальный ISP отдаёт NV12/GREY; `x265enc`/`openh264enc` в sink-caps имеют **только I420** (проверено `gst-inspect-1.0`) → `gst_pad_link` между `videoflip` и энкодером отклоняется. | Добавлен `videoconvert ! video/x-raw,format=%6` в IR-encoder-ветвь сразу после `videorate`, `%6 = encRawFmt`. Для `mpph265enc` это identity-NV12 (без вреда), для софт-кодеков — NV12/GREY→I420. Комментарий с пояснением и конкретной ошибкой добавлен в код. | **исправлено** |
| **BUG-R2-2** | `Software/src/app/gst_wrapper.cpp:962-984, 1005, 1063`; `gst_wrapper.h:178-185` | Cooldown 30 с (A2) действовал только на stale-TV. Если пайплайн после пересоздания **остаётся не в PLAYING** (камера/энкодер ещё не готовы), watchdog вызывал `restartMpegTsPipeline()` **каждые 10 с**. Каждый цикл = `forceStopPipeline` (до 3 с), `serviceIspCtrl("stop")` (до ~10 с + 6 с ожидания узла) в worker-потоке и новый `gst_parse_launch`. Итог: шторм рестартов, голодание bus-poll/watchdog/KLV, повторные захваты `/dev/video*`. | Cooldown проверялся инлайн только в ветви `irStale==false && tvStale==true`; ветвь `current != GST_STATE_PLAYING` и внешние вызовы шли мимо проверки. В логах это выглядело бы как бесконечный `[Watchdog] Encode pipeline not PLAYING — restart`. | Введена единая точка `beginEncodeWatchdogRestart(nowMs)` (проверка + логирование остатка cooldown + установка `m_lastEncodeWatchdogRestartMs`). Через неё проходят **обе watchdog-ветви**. Внешние редкие триггеры (bus ERROR, `sig_GST_RestartMpegTs` от UART) намеренно оставлены немедленными — маскировать их 30 с опасно. Добавлены диагностические логи `[Encode] restart requested (watchdog=…, pipeline=…, encode-cooldown-last=…)`, `scheduled restart firing/cancelled`. | **исправлено** |
| **BUG-R2-3** | `Software/src/app/gst_wrapper.h:123-129`; использование в `gst_wrapper.cpp:231-233, 45, 750, 1239, 1257, 1369, 1407, 1439, 1880, 1925` (номера строк cpp — после правок) | `m_IsActive_MPEG_TS`, `m_IsActiveTV`, `m_IsActiveIR` — обычные `bool`. Их пишет **главный поток** в `shutdownGracefully()` (и в деструкторе), а читает/пишет worker-поток (watchdog, `bus_call`, telemetry, отложенные рестарты). Это data race (UB по C++), плюс конкретный риск: main уже выставил `false`, а worker всё ещё видит `true` и успевает запланировать/поднять конвейер после начала остановки. | Переменные не объявлены `std::atomic` и не защищены мьютексом; `shutdownGracefully()` не дожидается их синхронизации с worker'ом. | Тип заменён на `std::atomic<bool>{false}` (seq_cst по умолчанию, implicit load/store — остальной код без изменений). Вместе с уже атомарными `m_shutdownMode`, `m_captureStopped`, `m_ispWatchdogRestartActive` это убирает кросс-потоковую гонку флагов. | **исправлено** |

## 2. Воспроизведение BUG-R2-1 (до и после)

Точная строка пайплайна собиралась локальным Qt-прототипом (копия `.arg()`-цепочек из `run_GST_StreamMPEG_TS`) для конфига QEMU (`x265enc`, TV/IR videotestsrc, RTP/UDP). Далее строка скармливалась `gst-launch-1.0`.

**До исправления**, IR-источник с NV12 (моделирует реальный ISP; TV-ветка не менялась):

```
$ gst-launch-1.0 <pipe> 
ПРЕДУПРЕЖДЕНИЕ: ошибочный конвейер: не удалось соединить ir_flip и ir_enc
```

Тот же результат для `openh264enc` + `h264parse` + `video/x-h264`.

**После исправления** (добавленный `videoconvert ! video/x-raw,format=I420`):

```
$ gst-launch-1.0 <pipe>
Конвейер подготовлен (PREROLLED)…
Установка конвейера в состояние PLAYING…
New clock: GstSystemClock
```

`x265enc` и `openh264enc` оба проходят. Дополнительно проверено: в собранной строке **нет «утечек `%`»** (`HAS_PERCENT=0`) — `trackerRate` вставляется конкатенацией, а его собственный `%1` уже закрыт `.arg(trackerFps)`.

## 3. Проверено без находок

| Область | Что проверено / почему бага нет |
|---|---|
| **Watchdog A2: выбор ветви** | `irStale` имеет приоритет (`:1050-1056`), при `tvStale && irEn && IR здоров` `irStale=false` → TV-only-ветвь с cooldown. Соответствует таблице решений в комментарии. Отдельно проверен случай `irEn=true`, IR здоров, `tvStale=true`: ISP не дёргается, пересоздаётся encode. |
| **Watchdog: `muxAlive`** | `m_muxOutPkts` — атомарный, обновляется `muxOutProbe` с учётом `GST_PAD_PROBE_TYPE_BUFFER_LIST` (`:481-502`), т.е. счётчик не «молчит» при сгруппированном выводе mpegtsmux. Сравнение `!=` с прошлым тиком и обновление `m_lastWatchdogMuxPkts` делаются в одном месте до ветвления. Ложный stale при живом mux гасится refresh меток (`:1024-1030`). |
| **Watchdog: cooldown ISP и grace** | `restartIspForStaleCameras()` (`:1175-1202`): cooldown 30 с ставится до блокирующего `serviceIspCtrl("restart")`; `m_ispWatchdogRestartActive` выставляется до рестарта и снимается `QTimer::singleShot(ISP_ERROR_GRACE_MS, this, …)` после него — таймер живёт в том же worker-потоке и не может сработать раньше окончания `serviceIspCtrl`. Повторов grace с перекрытием нет: макс. длительность рестарта ~16 с < cooldown 30 с. |
| **Watchdog: не остаётся ли выключенным** | `restartMpegTsPipeline()` останавливает таймер, но `gst_Start_MPEG_TS_Pipeline()` → `run_GST_StreamMPEG_TS()` (`:1861-1870`) всегда перезапускает его при `tvEn||irEn`. При `!tvEn && !irEn && telEn` таймер не нужен (кадровых меток нет). Добавленный лог `restart requested` показывает состояние watchdog до остановки. |
| **Утечка таймера** | `m_mpegTsWatchdog` / `m_busPollTimer` создаются с parent `this`, удаляются в `proc_Thread_Finished()` (`:1460-1462`); `QTimer::singleShot(..., this, ...)` привязаны к контексту `this` и не переживают объект. |
| **`m_lastEncodeWatchdogRestartMs`, `m_lastWatchdogMuxPkts`, `m_ispWatchdogRestartActive` — гонки** | Все модификации/чтения идут в worker-потоке (таймеры и queued-слоты принадлежат тому же event loop); кросс-потоковых читателей нет. Атомарность `m_ispWatchdogRestartActive` избыточна, но безвредна. Единственная реальная кросс-потоковая гонка флагов — BUG-R2-3, исправлена. |
| **Encoder plugin: parser/caps/свойства** | `gst-inspect-1.0`: `x265enc` → `bitrate` (кбит/с) + `key-int-max`; `openh264enc` → `bitrate` (бит/с) + `gop-size`, sink только I420, src `video/x-h264,byte-stream,au`; `h265parse config-interval=-1` = VPS/SPS/PPS на каждом IDR — корректно для TS. Перевод `targetBps/1000` для x265enc верный. |
| **Encoder plugin: невалидное значение конфига** | `SettingsManager::loadSettings()` (`settingsmanager.cpp:471-481`) — whitelist из трёх значений с fallback на `mpph265enc`, поэтому в `gst_wrapper` невалидного значения не бывает. Плюс `trackerFps` ограничен `qBound(0..120)` — `Tracker_FPS=0` даёт пустой `trackerRate` (нативная частота), `%`-замещений не остаётся (проверено Qt-прототипом). |
| **mux sink names 256/257/512** | `mpegtsmux` использует числовой суффикс имени pad как PID (256/257 → 0x100/0x101, 512 → KLV). Имена стабильны при подмене энкодера. Диагностика `mpegtsDiagDump()` (`:529-561`) корректно перебирает sink-pads итератором, `g_value_unset` на каждом шаге есть. |
| **Pipeline strings / `%` / порядок `.arg()`** | Проверено на точной копии цепочек для `x265enc` и `mpph265enc` с `Tracker_FPS=0` и `>0`: `%`-замещений не остаётся, аргументы идут по порядку, `trackerRate` не ломает соседние `.arg()`. IR-v4l2 caps без `framerate` теперь корректны: videorate перенесён в encoder-ветвь, трекер получает нативные кадры. |
| **GST-объекты: parse/unref/владение** | `gst_parse_launch` ошибка обрабатывается везде (`:622-628`, `:1711-1716`): при `err||!pipeline` reference освобождается, `nullptr` возвращается. `m_mpegTsPipeline` имеет ровно одного владельца (устанавливается в `run_GST_StreamMPEG_TS` и тем же указателем в `gst_Start_MPEG_TS_Pipeline`, unref — только в `stopMpegTsPipeline`/`restartMpegTsPipeline`/`proc_Thread_Finished` с обнулением). `transport_src` получает `gst_object_ref` в pump и сбрасывается через `setPumpAppsrc(nullptr)` до unref пайплайна. |
| **Рестарт при shutdown** | `restartMpegTsPipeline()` защищён `m_IsActive_MPEG_TS` (теперь atomic); `shutdownGracefully()` выставляет `m_shutdownMode` и сбрасывает active **до** постановки `proc_shutdownAndQuit` в очередь, поэтому уже запланированные queued-рестарты становятся no-op. Отложенный `gst_Start` дополнительно проверяет active и логирует отмену (`:1403-1412`). |
| **ENCODE_START_RETRY_MS** | `m_encodeStartRetryPending` — worker-only, сбрасывается в начале singleShot-лямбды перед повторным запуском, поэтому повторы раз в 3 с не плодятся; при успехе флаг сбрасывается сразу. На выходе `m_shutdownMode` прерывает цепочку. |
| **RTP/SRT и datapath (60b922b)** | RTP: `mux → queue(7) → rtpmp2tpay(pt=33,mtu=1328) → udpsink`, кольцо/pump/transport не стартуют — smoke-лог QEMU подтверждает `[MPEG-TS] RTP/UDP direct`. SRT: transport отдельный, `muxAlignment = srtTsPacketCount` (settingsmanager.cpp ограничивает 1..7), `wait-for-connection=false`, `appsrc max-bytes` и backpressure через кольцо — изменений не вносилось, регрессий не найдено. `proc_MPEG_TS_Telemetry` по-прежнему защищён `m_telemSrc && m_mpegTsPipeline && active`. |

## 4. Верификация

| Проверка | Результат |
|---|---|
| `aarch64-linux-gnu-g++-11 -fsyntax-only … gst_wrapper.cpp` (include-флаги из `Software/src/build/build.ninja`) | **OK** (exit 0), после каждой правки |
| `cmake --build Software/src/build -j2` | **OK**, 14/14 целей, линковка `qgst-goen220` выполнена |
| `Software/tests/run_all.sh` | **OK**, `overall rc=0`: unit PASS, tracker_stub PASS, integration PASS (364 проверки в integration, 0 провалов; по всем наборам ~691) |
| Host `gst-launch-1.0` на точной строке пайплайна (NV12 IR + x265enc / openh264enc) | До фикса — `не удалось соединить ir_flip и ir_enc`; после — `PREROLLED → PLAYING` |

## 5. Остаточные риски (в зону не входят, не менялись)

- Статический guard `Software/tests/integration/test_pipeline_string_guard.cpp` проверяет только наличие подстрок и **не ловит** несовместимость caps вроде BUG-R2-1. Рекомендация владельцу тестов: добавить параметризованный тест сборки строки пайплайна с `gst_parse_launch` (хотя бы на хосте с x265enc) для всех трёх плагинов и обоих источников (I420/NV12).
- Для реального железа остаются непроверенными `HW-01…HW-11` из `ANALYSIS.md` (MPP, ISP, задержка, UART). BUG-R2-1 особенно важен для проверки на комбинации `x265enc + реальная ИК-камера`.
- `m_lastEncodeWatchdogRestartMs` / `m_lastIspWatchdogRestartMs` не сбрасываются при успешном старте — это намеренно (cooldown считается от последней *попытки*), но в длительной работе означает минимум 30 с между любыми двумя watchdog-рестартами encode.
