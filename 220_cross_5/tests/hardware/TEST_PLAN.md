# План аппаратных тестов GOEN-220 / RK3588

Версия: 2026-11-24 (расширение: HW-01…HW-34 + блок кейсов автомата сопровождения HW-35…HW-49). Исполняется **только на реальной плате RK3588** (железа в репозитории нет; модель/QEMU описана отдельно в HW-34).
Исходники не изменяются: все действия — через конфиг `config.ini` (см. `README.md`) и скрипты из этого каталога (`hw_smoke.sh`, `measure_latency.sh`). Новые проверки в кейсах используют только однострочные команды оболочки — **новые скрипты и файлы вне `TEST_PLAN.md` не создаются**.

Идентификаторы **HW-01…HW-11 сохранены** из предыдущей версии плана (на них ссылаются `hw_smoke.sh` и `README.md`); HW-12…HW-34 — расширение; **HW-35…HW-48 — отдельный блок по автомату сопровождения** (раздел 9.1).

---

## 1. Общая подготовка стенда

1. Плата RK3588 с прошивкой Khadas Edge / Ubuntu + systemd; подключённые TV FCB-EV9500M (UART `/dev/ttyS9`, `/dev/video0`) и ИК MINI640 (`/dev/video11` — сырой узел, `/dev/video31` — ISP-узел); ГСП на `GyroPlatform.UART_Device` (по умолчанию `/dev/ttyS1`, 115200). Дополнительные UART по конфигу: ИК `/dev/ttyS8`, объектив J200 `/dev/ttyS0`, ЛДЦ-20И `/dev/ttyS7`.
2. Клиент (CorsairTerminal / FFmpeg SRT listener) с адресом из `Network.IP_Telemetry`; SRT-порт = `MPEG-TS.UDP_Port` (по умолчанию 5016), latency 200 мс; UDP-порт демона = `Network.UDP_Port_HostPC` (по умолчанию 52516), порт хоста = `Network.UDP_Port_Edge2` (52515).
3. Конфиг демона: `config.ini` рядом с бинарником `qgst-goen220` (например, `/home/khadas/qt_projects/qgst-goen220/config.ini`), `tracking.ini` рядом с бинарником/в ожидаемом плагином path. Известна проблема «двух писателей» (QSettings + прямой INI-writer): **все правки конфига делать при остановленном демоне**, перед каждым кейсом сохранять бэкап.
4. Скрипты положить на плату в один каталог (например, `/home/khadas/hw_tests/`), `chmod +x *.sh`. Переменные `ISP_SERVICE`, `DAEMON_SERVICE`, `CONFIG_FILE`, `OUT_DIR` переопределять под стенд.
5. Базовые команды: `hw_smoke.sh` (общая проверка), `measure_latency.sh` (замер контура, сам восстанавливает конфиг через `trap EXIT`).
6. Перед прогоном записать «known-good» конфиг и проверить его контрольную сумму: `sha256sum config.ini > /tmp/hw_known_good.sha256`. После каждого кейса — сверка и восстановление из бэкапа.
7. Для кейсов с захватом цели нужна реальная цель в поле зрения; для задержки — `GyroPlatform.Trace_Speed_Cmd=true` (включается только через `measure_latency.sh` при остановленном демоне).

---

## 2. Легенда и сводная таблица

### 2.1. Критичность

| Уровень | Старый эквивалент | Смысл |
|---|---|---|
| **P0** | BLOCKER | Без прохождения нельзя выпускать прошивку: аварийный выход, потеря видео/камеры, порча конфига. |
| **P1** | HIGH | Должно быть исправлено до релиза: деградация контура, нестабильный рестарт, сетевые разрывы. |
| **P2** | MEDIUM / LOW | Исправить в ближайшем спринте / наблюдение: диагностика, parity, длительные сценарии. |

### 2.2. Маркеры в логах

| Маркер | Что означает |
|---|---|
| `[CAM CHECK] TV attempt 1/4`, `[CAM CHECK] IR attempt i/4` | попытка v4l2-ctl-проверки камеры: первая 7000 мс, последующие по `Frame_Retry_Timeout_MS`=2000 |
| `[CAM CHECK] ... FAILED` / `<name> OK` | проверка камеры не пройдена / кадр получен |
| `[GST] video_init timeout IGNORED: camera detection still in progress` | сработал `m_startupInProgress` — медленная детекция не убивает процесс |
| `[GST] video_init timeout IGNORED: synthetic videotestsrc mode (no cameras)` | fallback без камер, таймаут проигнорирован |
| `[MPEG-TS] No cameras → videotestsrc fallback` | обе камеры недоступны, включён синтетический источник |
| `Handling termination event, signal: -100` | аварийный `handleSignal(-100)` — **тест провален** |
| `[Watchdog] Restarting isp-goen220 only`, `[Watchdog] isp-goen220 restart finished`, `[ISP] restart timeout` | рестарт ISP watchdog'ом; узел `/dev/video*` пропадает до ~6 с |
| `[Watchdog] Camera stale ignored: mux still producing TS` | ложный stale при живом mux — ISP **не** рестартится |
| `[Watchdog] Encode pipeline not PLAYING — restart`, `[Transport] Scheduling restart in ... ms (attempt N)` | полный рестарт encode / транспорта |
| `[PLATFORM] updateTrackerObject cx=...`, `[PLATFORM] onTrackerSpeed pitch=...` | замер задержки контура (только при `Trace_Speed_Cmd=true`) |
| `Pipeline parse error`, `no element "..."`, `[CFG] MPEG-TS.Encoder_Plugin=` | ошибка сборки графа / выбранный плагин энкодера |

### 2.3. Сводная таблица ID → критичность

| ID | Название (кратко) | Раздел | Критичность |
|---|---|---|---|
| HW-01 | Старт TV+ИК | 3 | P0 |
| HW-02 | Старт только TV | 3 | P1 |
| HW-03 | Старт только ИК | 3 | P1 |
| HW-04 | Старт без камер (videotestsrc) | 3 | P0 |
| HW-06 | Таймаут первой камеры 7000 мс + 3 ретрая | 3 | P0 |
| HW-12 | Камера появляется через 5/10/20 с | 3 | P1 |
| HW-13 | Разные порядки появления устройств | 3 | P1 |
| HW-14 | Невалидный / битый config.ini | 4 | P1 |
| HW-15 | Отсутствует tracking.ini | 4 | P1 |
| HW-16 | Занятый UART | 4 | P1 |
| HW-17 | Занятый UDP-порт | 4 | P1 |
| HW-18 | Нет прав на /dev/video* | 4 | P1 |
| HW-19 | Ошибка парсинга пайплайна | 4 | P1 |
| HW-05 | Отключение / возврат камеры | 5 | P0 |
| HW-11 | Watchdog в TV-only | 5 | P1 |
| HW-20 | Ручной ISP restart на ходу | 5 | P1 |
| HW-21 | Soak 1 ч / 8 ч | 5 | P1 |
| HW-22 | SRT disconnect / reconnect | 5 | P1 |
| HW-23 | RTP/UDP без клиента | 5 | P2 |
| HW-24 | Смена канала TV↔IR под нагрузкой | 5 | P1 |
| HW-07 | Замер задержки контура | 6 | P1 |
| HW-10 | Частоты кадров и дедупликация | 6 | P2 |
| HW-25 | Дедупликация по frameId, счётчик get_trac | 6 | P1 |
| HW-26 | Сравнение Step_MS=20/10 и Tracker_FPS=25/60 | 6 | P1 |
| HW-27 | Потеря захвата и возврат | 6 | P1 |
| HW-08 | UART ГСП: загрузка и таймауты | 6 | P2 |
| HW-28 | ГСП: нулевые угли, x/y (X/Z), Angle_Mode | 6 | P1 |
| HW-09 | Корректность записи config.ini | 7 | P1 |
| HW-29 | Параллельная запись config.ini | 7 | P1 |
| HW-30 | Комментарии и дубли ключей | 7 | P2 |
| HW-31 | Восстановление после premature kill | 7 | P1 |
| HW-32 | CPU / память при 60 к/с | 8 | P1 |
| HW-33 | Потоки и fd-утечки при рестартах | 8 | P1 |
| HW-34 | Parity с QEMU: модель vs железо | 9 | P2 |
| HW-35 | Время захвата после целеуказания | 9.1 | P1 |
| HW-36 | Точность сопровождения неподвижной цели | 9.1 | P1 |
| HW-37 | Маневрирующая цель: step-реакция контура | 9.1 | P1 |
| HW-38 | Изменение размера цели (scale) | 9.1 | P2 |
| HW-39 | Длительная окклюзия и возврат | 9.1 | P1 |
| HW-40 | Сопровождение на WIDE/TELE (gain scheduling) | 9.1 | P1 |
| HW-41 | TV против ИК: сравнение контуров | 9.1 | P1 |
| HW-42 | VISCA/EV9500M: гейт и NR/Wide-D | 9.1 | P2 |
| HW-43 | SET_ROI_EXT: достижимость команды | 9.1 | P2 |
| HW-44 | Slowdown по prepare score | 9.1 | P2 |
| HW-45 | Невалидные/NaN координаты цели | 9.1 | P1 |
| HW-46 | Сопровождение без подключённой ГСП | 9.1 | P2 |
| HW-47 | Компенсация дрейфа при потере захвата | 9.1 | P1 |
| HW-48 | Насыщение привода и анти-windup | 9.1 | P1 |
| HW-49 | Контроль результата по байтам ГСП UART (TX) | 9.1 | P1 |

Итого: **49 кейсов** (P0 — 4, P1 — 35, P2 — 10).

---

## 3. Матрица старта и детекция камер

Общее для раздела: `startWorker()` вызывается **после** подключения `sig_STREAM_RDY`; пока идёт рестарт ISP + проверка v4l2, `m_startupInProgress=true` и `proc_video_init_timeout()` не должен убивать процесс. Бюджет старта одной камеры: 7000 мс на первый кадр + 3 ретрая × 2000 мс ≈ 13 с детекции + до 6 с на ISP stop/start ⇒ **готовность ≤ 20 с**.

### HW-01 — Старт с TV+ИК (оба потока)

- **Цель:** подтвердить одновременный старт обеих ветвей и отсутствие аварийного выхода.
- **Предусловия:** обе камеры подключены; `TVCam.TV_Cam_Enable=true`, `IRCam.IR_Cam_Enable=true`; ISP запущен; конфиг из known-good.
- **Шаги:**
  1. Остановить демон, записать конфиг (`cp config.ini config.ini.bak.$(date +%s)`).
  2. `systemctl restart qgst-goen220`; ждать 30 с.
  3. `AGE_SECONDS=30 ./hw_smoke.sh`.
  4. `journalctl --no-pager -u qgst-goen220 -u isp-goen220 -n 400 | grep -E 'CAM CHECK|videotestsrc|Watchdog|signal: -100|No cameras'`.
  5. `ss -lunp | grep -E ':5016|:52516'`; снять `v4l2-ctl -d /dev/video0 --list-formats-ext | head`.
- **Ожидаемый результат / пороги:** `/dev/video0`, `/dev/video11`, `/dev/video31` на месте; `[CAM CHECK] TV OK` и `[CAM CHECK] IR OK` в течение ≤ 20 с; обе ветки в PLAYING; SRT/UDP слушаются; **нет `signal: -100`**; `FAIL=0`; `drop=0` у клиента за 30 с при 60 к/с.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, `/tmp/hw_smoke/ss_lunp_*.txt`, вывод `v4l2-ctl`.
- **Критичность:** P0 (BLOCKER).
- **Ссылка:** `gst_wrapper.cpp:1447-1457` (детекция TV/IR), `main_app.cpp:267-313` (connect → `startWorker()`), ключи `TVCam.TV_Cam_Enable`, `IRCam.IR_Cam_Enable`, `MPEG-TS.UDP_Port`.

### HW-02 — Старт только TV (ИК отключена)

- **Цель:** проверить TV-ветку без ИК и зафиксировать риск stale watchdog.
- **Предусловия:** ИК физически отключена **или** `IRCam.IR_Cam_Enable=false`.
- **Шаги:**
  1. При остановленном демоне выключить ИК в конфиге, стартовать демон.
  2. `AGE_SECONDS=30 ./hw_smoke.sh`.
  3. `journalctl --no-pager -u qgst-goen220 -n 300 | grep -E 'CAM CHECK|Watchdog|signal: -100'`.
  4. Держать демона 120 с: `AGE_SECONDS=120 ./hw_smoke.sh` (переход к HW-11).
- **Ожидаемый результат / пороги:** `[CAM CHECK] TV OK`, TV в PLAYING; демон жив ≥ 30 с; нет `signal: -100`; **не более 1 рестарта ISP за 30 с при живом TV-потоке** (риск: `Camera stale ignored: mux still producing TS` должен гасить ложный stale); при mux alive рестарта быть не должно.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, счётчик `[Watchdog]`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:982-1007` (stale/mux-probe), `IRCam.IR_Cam_Enable`.

### HW-03 — Старт только ИК (TV отключена)

- **Цель:** проверить ИК-ветку и размещение `videorate` **в ветке кодировщика** (трекер видит нативные кадры).
- **Предусловия:** TV отключена **или** `TVCam.TV_Cam_Enable=false`; ISP поднят.
- **Шаги:**
  1. Выключить TV в конфиге, стартовать демон; ждать ≥ 30 с.
  2. `AGE_SECONDS=30 ./hw_smoke.sh`.
  3. `v4l2-ctl -d /dev/video11 --list-formats-ext | head -n 12` — частота фиксированная, v4l2 её не меняет.
  4. `journalctl --no-pager -u qgst-goen220 -n 300 | grep -E 'CAM CHECK|videorate|signal: -100'`.
  5. `measure_latency.sh COLLECT_SECONDS=20` — метки трекера должны идти с нативной частотой ИК (до 60 Гц).
- **Ожидаемый результат / пороги:** `[CAM CHECK] IR OK`; `/dev/video11`, `/dev/video31` присутствуют; ИК в PLAYING; в графе videorate только после tee в encode-ветви; трекерная ветка получает нативные кадры (≤ 60 к/с, без дублей); нет `signal: -100`.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, `/tmp/hw_latency/latency_report_*.txt`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:1454-1457`, `IRCam.IR_Cam_Device`, `TrackerControl.Tracker_FPS`, `IRCam.IR_Cam_Target_FPS`.

### HW-04 — Старт без камер (videotestsrc fallback)

- **Цель:** убедиться, что отсутствие железа не приводит к аварийному выходу.
- **Предусловия:** обе камеры физически отключены **или** оба `*_Cam_Enable=false`.
- **Шаги:**
  1. Старт демона, ждать 40 с.
  2. `AGE_SECONDS=40 ./hw_smoke.sh`.
  3. `journalctl --no-pager -u qgst-goen220 -n 300 | grep -E 'videotestsrc|video_init timeout|signal: -100'`.
  4. Проверить приём TS клиентом: `ffprobe -v error -show_entries stream=codec_name,width,height -of default=nw=1 <srt://...>` (или визуально в CorsairTerminal).
- **Ожидаемый результат / пороги:** есть `[MPEG-TS] No cameras → videotestsrc fallback` и `[GST] video_init timeout IGNORED: synthetic videotestsrc mode (no cameras)`; **нет `signal: -100`**; SRT-поток идёт с тестового источника ≥ 30 с; ISP не рестартится циклами.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, вывод `ffprobe`.
- **Критичность:** P0 (BLOCKER).
- **Ссылка:** `gst_wrapper.cpp:1461`, `main_app.cpp:681-684`, `MPEG-TS.Encoder_Plugin`.

### HW-06 — Таймаут первой камеры 7000 мс и 3 ретрая по 2000 мс

- **Цель:** проверить защиту `m_startupInProgress` при медленной детекции одной камеры.
- **Предусловия:** подключена только TV (вариант — только ИК); вторая отсутствует.
- **Шаги:**
  1. При остановленном демоне выставить `CameraCheck.TV_First_Frame_Timeout_MS=7000` (вариант ИК: `IR_First_Frame_Timeout_MS=7000`), `CameraCheck.Frame_Retry_Timeout_MS=2000`.
  2. Старт демона; снять метку времени старта; ждать 30 с.
  3. `journalctl --no-pager -u qgst-goen220 -n 400 | grep -E 'CAM CHECK|video_init timeout|signal: -100'`.
  4. Повторить с искусственно задержанным появлением `/dev/video0` (см. HW-12).
- **Ожидаемый результат / пороги:** попытки `[CAM CHECK] attempt 1/4 … 4/4` идут с интервалом ~2 с после первого 7 с; суммарная детекция ≤ 13 с; в логе `[GST] video_init timeout IGNORED: camera detection still in progress`; демон жив ≥ 30 с; **нет `signal: -100`**; доступная камера работает.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log` с таймкодами попыток.
- **Критичность:** P0 (BLOCKER).
- **Ссылка:** `settingsmanager.cpp:388-390`, `gst_wrapper.cpp:944-950`, `main_app.cpp:663-686`, ключи `CameraCheck.*`.

### HW-12 — Камера появляется через 5 / 10 / 20 с после старта

- **Цель:** проверить, что демона не убивает `video_init` timeout при опоздании или hotplug камеры.
- **Предусловия:** стенд с управляемым подключением: одна камера изначально физически отключена; есть возможность подключить её через 5/10/20 с (или эмулировать появление узла).
- **Шаги:**
  1. Для каждого значения `T` из `{5,10,20}` (с): остановить демон, стартовать с одной доступной камерой, через `T` с подключить вторую.
  2. В момент появления снять `ls -l /dev/video*` и `journalctl -u isp-goen220 -n 50`.
  3. Через 30 с после появления: `AGE_SECONDS=30 ./hw_smoke.sh`.
  4. Сравнить время появления с временем `[CAM CHECK] IR OK` (или TV OK).
- **Ожидаемый результат / пороги:** при T=5 и T=10 вторая камера распознаётся **без рестарта демона** (готовность ≤ T+13 с); при T=20 демона уже должен работать на первой камере — повторная детекция не вызывает `signal: -100`; `FAIL=0`, TS у клиента без остановки > 1 с.
- **Артефакты:** три снимка логов `HW-12_T{5,10,20}.log` (копировать из `$OUT_DIR`).
- **Критичность:** P1 (HIGH).
- **Ссылка:** `main_app.cpp:672-675` (`m_startupInProgress`), `gst_wrapper.cpp:944-950`, `gst_wrapper.h:122`.

### HW-13 — Разные порядки появления устройств

- **Цель:** проверить устойчивость к перестановке ISP / TV / ИК в очереди инициализации.
- **Предусловия:** стенд с физическим отключением камер и управляемым `isp-goen220`.
- **Шаги:**
  1. Сценарий А: ISP поднять **до** старта демона, обе камеры уже есть → старт демона.
  2. Сценарий Б: старт демона при выключенном ISP, через 3 с `systemctl start isp-goen220` → ждать появления `/dev/video11`, `/dev/video31`.
  3. Сценарий В: сначала ИК, TV подключить на 5 с позже; сценарий Г: наоборот.
  4. Для каждого: `AGE_SECONDS=30 ./hw_smoke.sh` + `grep -E 'CAM CHECK|Watchdog|signal: -100'`.
- **Ожидаемый результат / пороги:** во всех 4 сценариях демон жив ≥ 30 с; финальное состояние — обе ветви в PLAYING; `[CAM CHECK] OK` для обеих камер; **нет `signal: -100`**; число полных рестартов пайплайна ≤ 1 на сценарий; ISP stop → детекция → restart укладывается в ≤ 6 с на каждой операции.
- **Артефакты:** 4 лога `$OUT_DIR/journal_*.log`, таймлайн появления `/dev/video*`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:1079-1124` (`serviceIspCtrl`), `main_app.cpp:308-313`, ключ `IRCam.IR_Cam_Device`.

---

## 4. Негативные сценарии

Общее: после каждого негативного кейса вернуть known-good конфиг и перезапустить демон; проверить `sha256sum -c /tmp/hw_known_good.sha256`.

### HW-14 — Невалидный / битый config.ini

- **Цель:** проверить поведение при синтаксически сломанном конфиге и отсутствии обязательных ключей.
- **Предусловия:** бэкап known-good конфига; демон остановлен.
- **Шаги:**
  1. `cp config.ini config.ini.good`; сделать три варианта: (а) усечь файл (`head -n 20`), (б) `printf '{{{not an ini\x00\n' >> config.ini`, (в) заменить числовой ключ мусором: `sed -i 's/^TrackerControl.Step_MS=.*/TrackerControl.Step_MS=abc/' config.ini`.
  2. Для каждого варианта: старт демона, ждать 15 с, `journalctl --no-pager -u qgst-goen220 -n 200 | grep -iE 'config|parse|error|signal: -100'`.
  3. Вернуть конфиг: `cp config.ini.good config.ini`; `systemctl restart qgst-goen220`.
- **Ожидаемый результат / пороги:** демон либо запускается с значениями по умолчанию (`Step_MS=20`, `Tracker_FPS=0`, `Encoder_Plugin=mpph265enc`) и living ≥ 15 с, либо завершается **чисто** с внятным диагностическим сообщением — но **без `signal: -100` и без SIGSEGV** (`coredumpctl list | tail` без новых записей); конфиг не перезаписывается мусором при выходе.
- **Артефакты:** 3 лога запуска, `coredumpctl` output, `diff -u config.ini.good config.ini`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp:284-290,388-390`, `Telemetry.Angle_Mode`, `MPEG-TS.Encoder_Plugin`.

### HW-15 — Отсутствует tracking.ini

- **Цель:** проверить поведение при отсутствии файла параметров трекера.
- **Предусловия:** known-good конфиг; демон остановлен; путь к `tracking.ini` известен (например, рядом с бинарником или в `GST_PLUGIN_PATH`).
- **Шаги:**
  1. `mv tracking.ini tracking.ini.bak`; старт демона.
  2. Ждать 20 с; `journalctl --no-pager -u qgst-goen220 -n 300 | grep -iE 'tracking|ini|error|signal: -100'`.
  3. `AGE_SECONDS=20 ./hw_smoke.sh`; вернуть файл и перезапустить демон.
- **Ожидаемый результат / пороги:** демона не убивает `signal: -100`; трекерная ветка либо стартует с встроенными параметрами, либо отключается с диагностикой, но видеотракт TV/ИК и SRT продолжают работать; `FAIL=0`; после возврата `tracking.ini` трекер захватывает цель ≤ 10 с.
- **Артефакты:** лог запуска, `/tmp/hw_smoke/journal_*.log`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `Software/prebuild/gst/tracking.ini`, `TrackerControl.Use_Adapter`, `Software/src/app/track/`.

### HW-16 — Занятый UART (ГСП / VISCA)

- **Цель:** проверить, что `Device busy` на последовательных портах не роняет демона.
- **Предусловия:** демона нет; известны `GyroPlatform.UART_Device=/dev/ttyS1`, `TVCam.TV_UART_Device=/dev/ttyS9`, `IRCam.IR_UART_Device=/dev/ttyS8`, `LDC20I.UART_Device=/dev/ttyS7`, `IRLens.UART_Device=/dev/ttyS0`.
- **Шаги:**
  1. `minicom -s` или `socat - /dev/ttyS1,crnl` (другой процесс) занять `/dev/ttyS1`; альтернатива — `flock -n /dev/ttyS1 -c 'sleep 300' &` не подходит для tty, использовать `screen /dev/ttyS1 115200`.
  2. Старт демона; ждать 30 с.
  3. `journalctl --no-pager -u qgst-goen220 -n 300 | grep -iE 'busy|permission|uart|serial|signal: -100'`.
  4. Повторить для `/dev/ttyS9` (VISCA TV), снять выход `screen`.
- **Ожидаемый результат / пороги:** нет `signal: -100`; `Q_ASSERT`/null-guard в `gpf_qserial.cpp` не срабатывает (нет аварийного аборта); демона жив ≥ 30 с; ошибка открытия логируется и не блокирует видеопоток; после освобождения порта связь ГСП восстанавливается ≤ 5 с без перезапуска демона (или с рестартом — зафиксировать).
- **Артефакты:** лог `journalctl`, вывод `lsof /dev/ttyS1`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gpf/gpf_qserial.cpp:14-16,84,98` (CNewThread: connect до start, null-guard), `settingsmanager.cpp:408`, ключи `GyroPlatform.UART_Device`, `TVCam.TV_UART_Device`.

### HW-17 — Занятый UDP-порт

- **Цель:** проверить обработку конфликта портов 52516 (приём команд) и 5016 (SRT MPEG-TS).
- **Предусловия:** демона нет; доступен `socat`/`nc`.
- **Шаги:**
  1. `socat UDP-RECV:52516 - >/dev/null &` (занять порт); старт демона; ждать 20 с.
  2. `ss -lunp | grep -E ':52516|:5016'`; `journalctl -u qgst-goen220 -n 200 | grep -iE 'bind|address|port|error|signal: -100'`.
  3. Повторить для 5016: `nc -l -u -p 5016 >/dev/null &`.
  4. Убить заглушки (`kill %1`), перезапустить демон, проверить восстановление.
- **Ожидаемый результат / пороги:** при занятом 52516 демона жив ≥ 20 с и логирует ошибку bind (допустимо: телеметрия/команды недоступны), **нет `signal: -100`**; при занятом 5016 — SRT не поднимается, но TV/ИК-кодировщик не падает ( watchdog не зацикливается > 3 рестартов за 20 с); после освобождения портов и рестарта `FAIL=0`, порты слушаются.
- **Артефакты:** `ss -lunp` снимки, `journalctl` логи.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp:183-212`, ключи `Network.UDP_Port_HostPC`, `Network.UDP_Port_Edge2`, `MPEG-TS.UDP_Port`.

### HW-18 — Нет прав на /dev/video*

- **Цель:** проверить деградацию при недоступном V4L2-узле.
- **Предусловия:** демон остановлен; known-good конфиг; пользователь не root (или снято право).
- **Шаги:**
  1. `chmod 000 /dev/video0` (или запустить демона от пользователя без доступа к video-группе); старт демона.
  2. `AGE_SECONDS=20 ./hw_smoke.sh`; `journalctl -u qgst-goen220 -n 200 | grep -iE 'permission denied|cannot open|CAM CHECK|signal: -100'`.
  3. Вернуть права: `chmod 660 /dev/video0`; понаблюдать 30 с, при необходимости перезапустить демон.
- **Ожидаемый результат / пороги:** `[CAM CHECK] TV FAILED` с диагностикой; демона жив ≥ 20 с (fallback на оставшуюся камеру/videotestsrc); **нет `signal: -100`**; после восстановления прав камера подхватывается ≤ 13 с детекции без полного рестарта демона.
- **Артефакты:** лог `hw_smoke.sh`, `ls -l /dev/video*`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:944-950,1447-1461`, ключи `TVCam.TV_Cam_Device`, `IRCam.IR_Cam_Device`.

### HW-19 — Ошибка парсинга пайплайна

- **Цель:** проверить диагностику при недоступном элементе GStreamer и невалидном `Encoder_Plugin`.
- **Предусловия:** демон остановлен; known-good конфиг.
- **Шаги:**
  1. `MPEG-TS.Encoder_Plugin=bogus_enc` → старт демона; `journalctl -u qgst-goen220 -n 200 | grep -iE 'CFG|encoder|parse error|no element|signal: -100'`.
  2. Вернуть `mpph265enc`; временно убрать из `GST_PLUGIN_PATH` каталог с `libgstrockchipmpp.so` (или `GST_PLUGIN_PATH=/nonexistent` в окружении сервиса) → старт; снять лог.
  3. Восстановить окружение и конфиг, `systemctl restart qgst-goen220`.
- **Ожидаемый результат / пороги:** невалидное значение нормализуется в `mpph265enc` (`[CFG] MPEG-TS.Encoder_Plugin=mpph265enc`); при отсутствии плагина — внятный `Pipeline parse error: no element "mpph265enc"`, демона не умирает по `signal: -100`, watchdog не делает > 3 безуспешных рестартов за 30 с; после восстановления graceful restart ≤ 10 с и `FAIL=0`.
- **Артефакты:** `journalctl` логи для обоих вариантов, `gst-inspect-1.0 mpph265enc` output.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp:222-227`, `gst_wrapper.cpp:1421`, `MPEG-TS.Encoder_Plugin` (whitelist: `mpph265enc`/`x265enc`/`openh264enc`).

---

## 5. Runtime и отказоустойчивость

### HW-05 — Отключение камеры на ходу и восстановление

- **Цель:** проверить watchdog, order ISP stop → детекция `/dev/video11` → restart и возврат ИК.
- **Предусловия:** демон работает с TV+ИК ≥ 30 с.
- **Шаги:**
  1. Отсоединить ИК (или TV) на 15–20 с; вести `journalctl -u qgst-goen220 -u isp-goen220 -f | grep -E 'Watchdog|CAM CHECK|ISP|signal: -100'`.
  2. Проследить порядок: `[Watchdog] Restarting isp-goen220 only` → исчезновение `/dev/video11` → `serviceIspCtrl("stop")` → повторная детекция → `[Watchdog] isp-goen220 restart finished`.
  3. Подключить камеру обратно, ждать 30 с; `AGE_SECONDS=60 ./hw_smoke.sh`.
  4. Проверить поток у клиента (SRT/TS), `ss -lunp`.
- **Ожидаемый результат / пороги:** ISP рестартится с кулдауном, `serviceIspCtrl("stop")` ≤ 6 с; после возврата кадры идут ≤ 10 с; **нет потери ИК** из-за порядка stop→детекция→restart; разрыв TS ≤ 8–10 с; демон жив; **нет `signal: -100`**.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log` с таймкодами, клиентский лог SRT.
- **Критичность:** P0 (BLOCKER).
- **Ссылка:** `gst_wrapper.cpp:1079-1124,1151`, ключи `CameraCheck.*`, `IRCam.IR_Cam_Device`.

### HW-11 — Watchdog в TV-only не должен терять ИК-контур

- **Цель:** подтвердить/опровергнуть ложный stale-рестарт ISP при TV-only.
- **Предусловия:** TV работает, ИК отключена в конфиге.
- **Шаги:**
  1. Держать демона TV-only ≥ 2 мин: `AGE_SECONDS=120 ./hw_smoke.sh`.
  2. `journalctl --no-pager -u qgst-goen220 -u isp-goen220 -n 500 | grep -E 'Watchdog|ISP\]|CAM CHECK|signal: -100'`.
  3. Проверить состояние `/dev/video31` до/после; снова включить ИК в конфиге (при остановленном демоне) и стартовать.
- **Ожидаемый результат / пороги:** нет циклических `[Watchdog] Restarting isp-goen220` при живом mux — должно быть `Camera stale ignored: mux still producing TS`; `serviceIspCtrl("stop")` не зависает > 6 с; число рестартов ISP за 120 с ≤ 1; после включения ИК кадры идут ≤ 13 с; нет `signal: -100`.
- **Артефакты:** лог за 120 с, счётчик `[Watchdog]`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:982-1007` (area 982–1007), `gst_wrapper.cpp:1122`, ключ `IRCam.IR_Cam_Enable`.

### HW-20 — Ручной ISP restart во время работы

- **Цель:** проверить, что перезапуск ISP внешним оператором не ломает пайплайн.
- **Предусловия:** демон работает с TV+ИК ≥ 30 с, поток у клиента идёт.
- **Шаги:**
  1. `systemctl restart isp-goen220`; засечь время исчезновения/появления `/dev/video11`, `/dev/video31` (`while ...; do ls ...; sleep 0.2; done`).
  2. Наблюдать watchdog 60 с: `journalctl -u qgst-goen220 -u isp-goen220 -f | grep -E 'Watchdog|ISP|CAM CHECK|signal: -100'`.
  3. Повторить 3 раза подряд с интервалом 10 с.
  4. `AGE_SECONDS=30 ./hw_smoke.sh`.
- **Ожидаемый результат / пороги:** ISP поднимается ≤ 6 с; демон не падает и не уходит в цикл рестартов (> 3 за 60 с — провал); TS у клиента восстанавливается ≤ 10 с; кадры обеих камер ≤ 13 с после появления узлов; **нет `signal: -100`**, `drop=0` после восстановления.
- **Артефакты:** таймлайн `/dev/video*`, 3 лога рестартов.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:1079-1124`, `onMpegTsWatchdogTimeout()` (962-1009).

### HW-21 — Долгая работа: soak 1 ч / 8 ч

- **Цель:** выявить накопительные утечки и деградацию под реальным видеопотоком.
- **Предусловия:** демон с TV+ИК, цель в поле зрения, клиент подключён; known-good конфиг; свободный диск для логов.
- **Шаги:**
  1. Снять базовые метрики: `PID=$(pgrep -f qgst-goen220 | head -1)`; `ps -o rss=,vsz=,nlwp= -p $PID`; `ls /proc/$PID/fd | wc -l`; `cat /proc/pressure/memory` (если есть).
  2. Запустить фоновый мониторинг: `for i in $(seq 1 8); do sleep 3600; echo "--- ${i}h ---"; ps -o rss=,nlwp= -p $PID; ls /proc/$PID/fd | wc -l; journalctl --no-pager -u qgst-goen220 -n 100 | grep -cE 'Watchdog|signal: -100|ERROR'; done`.
  3. Через 1 ч и 8 ч: `AGE_SECONDS=30 ./hw_smoke.sh` и замер клиентом dropped frames / SRT stats.
- **Ожидаемый результат / пороги:** демон жив все 8 ч; **нет `signal: -100`**; рост RSS ≤ 10% от базового (или ≤ 50 МБ); счётчик fd стабилен ±5; число потоков стабильно ±2; SRT drop=0 в установившемся режиме; watchdog-рестарты ≤ 2 за 8 ч.
- **Артефакты:** `/tmp/hw_smoke/soak_1h.log`, `/tmp/hw_smoke/soak_8h.log`, таблица метрик по часам.
- **Критичность:** P1 (HIGH).
- **Ссылка:** утечки SlewRateLimiter (исправлены), `gst_wrapper.cpp:962-1009`, ключи `CameraCheck.*`.

### HW-22 — SRT disconnect / reconnect

- **Цель:** проверить переживание обрыва соединения с клиентом.
- **Предусловия:** демон с TV+ИК, SRT-клиент подключён (`MPEG-TS.SRT.Use_SRT=true`, latency 200 мс).
- **Шаги:**
  1. Убить клиента (`pkill -f 'ffmpeg.*srt'`); заметить время; наблюдать демон 30 с.
  2. `journalctl -u qgst-goen220 -n 300 | grep -iE 'srt|transport|disconnect|timeout|restart|signal: -100'`.
  3. Поднять клиента заново, засечь время до первого кадра; `AGE_SECONDS=30 ./hw_smoke.sh`.
  4. Повторить 3 цикла.
- **Ожидаемый результат / пороги:** демон жив, **нет `signal: -100`**; transport не уходит в бесконечный `[Transport] Scheduling restart` (> 5 reconnects за 30 с — провал); после переподключения первый кадр ≤ 5 с; `drop=0` после восстановления; порт 5016 остаётся слушаться.
- **Артефакты:** клиентский SRT-лог, `/tmp/hw_smoke/journal_*.log`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:746` `[Transport] Scheduling restart`, ключи `MPEG-TS.SRT.Use_SRT`, `MPEG-TS.SRT.Latency_MS`, `MPEG-TS.SRT.TLPKTDROP`, `MPEG-TS.UDP_Port`.

### HW-23 — RTP / UDP без клиента

- **Цель:** проверить работу при отсутствии получателя (`Use_SRT=false`).
- **Предусловия:** демон остановлен; known-good конфиг.
- **Шаги:**
  1. Выставить `MPEG-TS.SRT.Use_SRT=false`; старт демона без клиента; ждать 30 с.
  2. `AGE_SECONDS=30 ./hw_smoke.sh`; `ss -lunp | grep ':5016'`; `journalctl -u qgst-goen220 -n 200 | grep -iE 'rtp|udp|error|signal: -100'`.
  3. Поднять клиента, проверить приём TS; вернуть `Use_SRT=true`, перезапустить демон.
- **Ожидаемый результат / пороги:** демон жив ≥ 30 с; **нет `signal: -100`**; watchdog не рестартит пайплайн чаще 1 раза за 30 с; CPU демона < 60% одного ядра в отсутствие клиента; после появления клиента поток идёт ≤ 5 с; после возврата конфига `FAIL=0`.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, `ss -lunp`.
- **Критичность:** P2 (MEDIUM).
- **Ссылка:** `settingsmanager.cpp:248`, ключ `MPEG-TS.SRT.Use_SRT`, `Network.IP_HostPC`.

### HW-24 — Смена канала TV↔IR под нагрузкой

- **Цель:** проверить переключение активного канала трекера при идущем кодировании обоих потоков.
- **Предусловия:** демон с TV+ИК ≥ 30 с; цель в поле зрения; `GyroPlatform.Trace_Speed_Cmd=true` (через `measure_latency.sh`).
- **Шаги:**
  1. Включить trace, дождаться захвата (`measure_latency.sh --collect-only ...` или штатный запуск со сбором).
  2. 10 раз переключить канал TV↔IR через команду терминала/UDP (активный канал трекера), с интервалом 2 с.
  3. В момент переключения снимать `journalctl -f | grep -E 'PLATFORM|channel|frameId|signal: -100'`.
  4. После последнего переключения — `AGE_SECONDS=30 ./hw_smoke.sh`; вернуть конфиг.
- **Ожидаемый результат / пороги:** трекер использует кадры только активного канала (кадры неактивного канала не попадают в обработку); **нет клонов кадра с чужим channel** в `trackFrame`; задержка контура < 80 мс (avg), max < 120 мс; **нет `signal: -100`**; SRT-поток без разрыва > 1 с; `drop=0`.
- **Артефакты:** `/tmp/hw_latency/platform_lines_*.log`, `/tmp/hw_smoke/journal_*.log`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `tracker_thread.cpp:172-177` (фильтр `activeCh`), `tracker_thread.h:14`, ключи `TrackerControl.Tracker_FPS`, `TVCam.TV_Cam_Target_FPS`, `IRCam.IR_Cam_Target_FPS`.

---

## 6. Контур сопровождения, частоты и ГСП

### HW-07 — Замер задержки контура сопровождения

- **Цель:** измерить `onTrackerSpeed − updateTrackerObject` и частоту команд.
- **Предусловия:** демона работает, цель захвачена, ГСП подключена; known-good `Step_MS`, `Tracker_FPS`, `Telemetry_Period_MS`.
- **Шаги:**
  1. `./measure_latency.sh COLLECT_SECONDS=20` (скрипт сам включит `Trace_Speed_Cmd=true`, перезапустит демон, восстановит конфиг через trap).
  2. `cat /tmp/hw_latency/latency_report_*.txt`.
  3. Сверить с ожидаемыми периодами: `Step_MS=20` → 50 Гц; `FPS=0` → нативная частота; `Telemetry_Period_MS=40` → 25 Гц.
  4. `sha256sum -c /tmp/hw_known_good.sha256`.
- **Ожидаемый результат / пороги:** обе метки присутствуют; **avg задержки < 80 мс** (ориентир 10–60 мс), max < 120 мс; частота `onTrackerSpeed` ≤ 80/с при `Step_MS=20` (иначе предупреждение скрипта — риск UART); после скрипта конфиг и демон восстановлены (сумма совпала).
- **Артефакты:** `/tmp/hw_latency/platform_trace_*.log`, `platform_lines_*.log`, `latency_report_*.txt`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gpf/GyroPlatformHandler.cpp:417`, `main_app.cpp:291-295`, ключи `GyroPlatform.Trace_Speed_Cmd`, `TrackerControl.Step_MS`.

### HW-10 — Частоты кадров и дедупликация POLE/MS

- **Цель:** проверить независимость частот кодировщика и трекера, отсутствие дублей.
- **Предусловия:** TV 1080p/60, ИК до 60 Гц; камера отдаёт фиксированную частоту (v4l2 её не меняет).
- **Шаги:**
  1. Для `TrackerControl.Tracker_FPS` = `0`, `25`, `60` (при остановленном демоне) стартовать демон, собрать 20 с меток.
  2. `journalctl -u qgst-goen220 -n 500 | grep -iE 'videorate|frameId|POLE|MS|tracker'`.
  3. `TVCam.TV_Cam_Target_FPS=25`, `IRCam.IR_Cam_Target_FPS=60` — проверить, что кодировщик и трекер не влияют друг на друга.
  4. Вернуть known-good конфиг.
- **Ожидаемый результат / пороги:** при `0` — все нативные кадры, videorate не дублирует; при `25/60` — понижение только в ветке трекера (`1000/FPS` → 40/16.7 мс), кодировщик работает на `*_Target_FPS`; frameId трекера растёт монотонно без повторов; **`drop=0` при 60 к/с**; `videorate` не повышает частоту выше нативной.
- **Артефакты:** 3 отчёта `measure_latency`, `journalctl` срезы.
- **Критичность:** P2 (MEDIUM).
- **Ссылка:** `main_app.cpp:291-295`, `settingsmanager.cpp:350,383`, ключи `TVCam.TV_Cam_Target_FPS`, `IRCam.IR_Cam_Target_FPS`, `TrackerControl.Tracker_FPS`.

### HW-25 — Дедупликация по frameId и счётчик get_trac

- **Цель:** доказать, что трекер не обрабатывает один и тот же кадр многократно.
- **Предусловия:** демон с TV+ИК, цель в поле зрения, trace включён.
- **Шаги:**
  1. Снять baseline частоты меток `[PLATFORM]` за 20 с (`measure_latency.sh --collect-only`).
  2. Подсчитать число кадров трекера по логу/счётчику: `grep -c 'get_trac' platform_lines_*.log` (если счётчик не логируется — использовать частоту `[PLATFORM] updateTrackerObject` как прокси) и сравнить с реальной частотой камеры (`v4l2-ctl --list-formats-ext` / метки кодировщика).
  3. Повторить с `Tracker_FPS=0` и `Tracker_FPS=25`; проверить, что при простое (цель не двигается) счётчик не «закручивается» в 4–10 раз быстрее реальных 25 к/с.
- **Ожидаемый результат / пороги:** счётчик обработок ≤ частоты кадров камеры + 5% (допускается 1–2 кадра на рассинхрон); повтор с тем же `frameId` не вызывает `trackFrame()`; при 25 Гц счётчик ≈ 25/с (не 100–250/с, как до исправления); **нет `signal: -100`**.
- **Артефакты:** `platform_lines_*.log`, таблица «кадра/с камера vs трекер».
- **Критичность:** P1 (HIGH).
- **Ссылка:** `tracker_thread.cpp:157-170` (`frameId == lastFrameId → msleep(1)`), `tracker_thread.h:14-24`, `tracshats.cpp:199,210` (`get_trac`).

### HW-26 — Сравнение Step_MS=20/10 и Tracker_FPS=25/60

- **Цель:** измерить влияние раздельных частот и отсутствия dt в PID.
- **Предусловия:** демон с ГСП и целью; known-good конфиг.
- **Шаги:**
  1. Матрица 2×2 при остановленном демоне: (`Step_MS=20`, `Tracker_FPS=25`), (`20`, `60`), (`10`, `25`), (`10`, `60`). Для каждой комбинации — старт, `measure_latency.sh COLLECT_SECONDS=20`, сохранить отчёт.
  2. Для каждой комбинации записать: частоту `onTrackerSpeed`, avg/min/max задержки, амплитуду рывков commands (по `pitch=...` из лога).
  3. Подсчитать произведение `усиление × частота`: при `Step_MS` 20→10 без перенастройки коэффициентов максимальная скорость контура растёт ~в 2 раза.
- **Ожидаемый результат / пороги:** частота команд ≈ `1000/Step_MS` (50 Гц и 100 Гц) с отклонением ≤ 15%; задержка при `Step_MS=10` **не ухудшается** (> 80 мс — провал); `Tracker_FPS` влияет только на частоту кадров трекера (40 мс / 16.7 мс), не на частоту PID; при смене Step_MS с 20 на 10 без dt-члена возможен рост рывков — зафиксировать количественно (max|Δpitch|) в отчёте; **нет `signal: -100`**.
- **Артефакты:** 4× `latency_report_*.txt`, сводная таблица комбинаций.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `main_app.cpp:291-295` (Step_MS отдельно, PID без dt), `settingsmanager.cpp:284-290`, `unit/test_pid_regulator.cpp:127`, ключи `TrackerControl.Step_MS`, `TrackerControl.Tracker_FPS`.

### HW-27 — Потеря захвата и возврат цели

- **Цель:** проверить чистку `m_obj`/`m_roi`, `reset()` и применение цели до первого кадра.
- **Предусловия:** демон с трекером, цель захвачена; trace включён.
- **Шаги:**
  1. `./measure_latency.sh --collect-only` — убедиться, что `[PLATFORM] updateTrackerObject` идёт.
  2. Скрыть цель на 10 с; вести лог `grep -E 'zahvat|ok_match|reset|PLATFORM|obj|roi'`.
  3. Вернуть цель в поле зрения, ждать 10 с; повторить 3 цикла.
  4. Отдельно: подать команду целеуказания **до** появления первого кадра (сразу после старта демона) и проверить, что она применяется на первом кадре.
- **Ожидаемый результат / пороги:** при потере захвата `m_obj`/`m_roi` очищаются (не отдаётся старая рамка — `zahvat=0`), ГСП не продолжает компенсацию по старой цели; после возврата захват ≤ 5 с; `reset()` сбрасывает `zahvat/key` (omitempty в телеметрии); цель, заданная до первого кадра, применяется на первом же кадре; **нет `signal: -100`**, задержка < 80 мс.
- **Артефакты:** `platform_lines_*.log`, лог ldap трекера.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `tracker_thread.cpp:186-189`, `tracshats.cpp:39-49,191-195`, `trsh_wrapper.cpp:181-182` (чистка `m_obj`/`m_roi`), `tracshats/trac_struct.hpp:53`, `main_app.cpp` (reset).

### HW-08 — UART ГСП: загрузка линии и таймауты

- **Цель:** оценить перегрузку lines при опросе статуса 10 мс (100 Гц) и timeout 10 мс на 115200.
- **Предусловия:** ГСП подключена к `/dev/ttyS1` (115200); демона нет.
- **Шаги:**
  1. Проверить порт: `stty -F /dev/ttyS1 -a | grep speed`; `lsof /dev/ttyS1` (должен быть свободен до старта).
  2. Старт демона, 30 с работы; `journalctl --no-pager -u qgst-goen220 -n 500 | grep -iE 'gsp|gyro|uart|serial|timeout'`.
  3. Из `measure_latency` отчёта взять частоту команд: при > 80/с — риск подтверждён.
  4. Повторить с физически отключённой ГСП на 30 с; снять число таймаутов; вернуть кабель.
- **Ожидаемый результат / пороги:** порт открывается без `Permission denied`/`Device busy`; при отключённой ГСП демона не падает, таймауты логируются и **не** дают `signal: -100`; доля потерянных ответов < 1% при штатной работе; частота команд ≤ 80/с при `Step_MS=20`; при подтверждённой перегрузке — зафиксировать рекомендацию увеличить период опроса/таймаут.
- **Артефакты:** `/tmp/hw_smoke/journal_*.log`, `latency_report_*.txt`, `stty -a` снимок.
- **Критичность:** P2 (MEDIUM).
- **Ссылка:** `gpf/gpf_controller.cpp:84,134-139`, `gpf/gpf_qserial.cpp:14-16,84,98`, `settingsmanager.cpp:408`, ключ `GyroPlatform.UART_Device`.

### HW-28 — ГСП: нулевые углы, совместимость x/y (X/Z), Angle_Mode

- **Цель:** проверить кодирование углов и ось совместимости терминала.
- **Предусловия:** ГСП подключена, демона работает; known-good калибровка (`ZeroXOffset`, `ZeroZOffset`); клиент CorsairTerminal понимает `x_angle`/`z_angle`.
- **Шаги:**
  1. При остановленном демоне выставить `GyroPlatform.ZeroXOffset=0`, `ZeroZOffset=0`, `Telemetry.Angle_Mode=signed`; старт; снять 20 с телеметрии (tcpdump/лог терминала).
  2. Проверить диапазон `ANGLE_Y`/`ANGLE_Z`: signed → [-180; 180], нулевое положение → 0 ± 2°.
  3. Повторить с `Telemetry.Angle_Mode=unsigned` → [0; 360); убедиться, что терминал не клипует (> 180).
  4. Сравнить семантику осей: `x` демона ↔ `X` терминала, `z` ↔ `Z` (compat), подать известный угол ±30° по ГСП и сверить в терминале.
- **Ожидаемый результат / пороги:** нулевые углы 0 ± 2°; при signed нет значений > 180 или < -180; при unsigned нет отрицательных; рассогласование демона и терминала ≤ 2° (или ≤ 1LSBpack); смена режима не вызывает `signal: -100`; **compat x/y ↔ X/Z соблюдён** (угол по X не попадает в Z).
- **Артефакты:** лог телеметрии 2×20 с, снимок экрана терминала.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp:414-415,591-598`, `Telemetry.Angle_Mode` (signed/unsigned), ключи `GyroPlatform.ZeroXOffset`, `GyroPlatform.ZeroZOffset`.

---

## 7. Конфигурация и целостность config.ini

### HW-09 — Корректность записи config.ini

- **Цель:** проверить, что демон не теряет чужие ключи и комментарии при сохранении.
- **Предусловия:** бэкап конфига; демон остановлен перед правкой (два писателя!).
- **Шаги:**
  1. `cp config.ini config.ini.bak`; старт/стоп демона с сохранением настроек (калибровка, телеметрия).
  2. `diff -u config.ini.bak config.ini`.
  3. Проверить применение ключей: `Network.Telemetry_Period_MS`, `TrackerControl.Tracker_FPS`, `TrackerControl.Step_MS`, `GyroPlatform.Trace_Speed_Cmd`, `CameraCheck.TV_First_Frame_Timeout_MS`.
  4. После `measure_latency.sh` — `grep '^GyroPlatform.Trace_Speed_Cmd=' config.ini` (должно быть `false`).
- **Ожидаемый результат / пороги:** нет потери/перезаписи чужих ключей, нет дублей секций и «скачков» углов; период PID = `Step_MS`, период кадров = `1000/FPS`; комментарии не повреждены; trace восстановлен в `false`; **нет `signal: -100`**.
- **Артефакты:** `diff -u`, `journalctl -u qgst-goen220 -n 300 | grep -E 'config|settings|save'`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp:473-598` (writeSetting/enqueueSave), `HW-07`, `README.md` §5.

### HW-29 — Параллельная запись config.ini (два писателя)

- **Цель:** подтвердить/опровергнуть потерю правок при simultaneous QSettings + INI-writer.
- **Предусловия:** демон остановлен; known-good конфиг; бэкап.
- **Шаги:**
  1. Сценарий А (эталон): правка при остановленном демоне → старт → стоп → `diff` (ожидается только легитимное обновление калибровки).
  2. Сценарий Б (риск): демон **работает**, параллельно `sed -i 's/^Network.Telemetry_Period_MS=.*/Network.Telemetry_Period_MS=60/' config.ini`, затем инициировать сохранение калибровки из терминала → стоп демона → `diff`.
  3. Сравнить, выжила ли правка `Telemetry_Period_MS=60`; повторить 5 раз.
  4. Восстановить known-good конфиг, перезапустить демон.
- **Ожидаемый результат / пороги:** в сценарии А правки не теряются; в сценарии Б фиксируется факт потери (риск подтверждён) либо правка сохраняется — результат заносится в отчёт; при любом исходе конфиг остаётся синтаксически корректным, демона не падает; рекомендация: единый writer или файловая блокировка.
- **Артефакты:** 5× `diff -u`, лог сохранений.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `settingsmanager.cpp` (QSettings + прямой INI-writer), `README.md` §5, `measure_latency.sh:169-181`.

### HW-30 — Сохранение комментариев и отсутствие дублей ключей

- **Цель:** проверить целостность текста конфига после цикла старт/стоп.
- **Предусловия:** known-good конфиг с inline-комментариями (строки 2–100 `config.ini`).
- **Шаги:**
  1. `grep -c '#' config.ini > /tmp/comments_before`; старт/стоп демона 3 раза.
  2. `grep -c '#' config.ini > /tmp/comments_after`; `diff /tmp/comments_before /tmp/comments_after`.
  3. Поиск дублей: `grep -vE '^\s*(#|$)' config.ini | cut -d= -f1 | sort | uniq -d` (должно быть пусто).
  4. `awk -F= 'NF<2 && $0 !~ /^\s*(\[|#|$)/ {print NR": "$0}' config.ini` — нет строк без '='.
- **Ожидаемый результат / пороги:** число комментариев не уменьшилось (потеря inline-комментариев — известный риск, зафиксировать); `uniq -d` пуст; все секции `[General]` и ключи уникальны; демон стартует с тем же набором параметров.
- **Артефакты:** `diff` комментариев, вывод `uniq -d`.
- **Критичность:** P2 (MEDIUM).
- **Ссылка:** `Software/prebuild/config.ini` (комментарии к ключам), `settingsmanager.cpp:473-598`.

### HW-31 — Восстановление после premature kill

- **Цель:** проверить состояние конфига и демона после SIGKILL во время работы/сохранения.
- **Предусловия:** демон работает; known-good конфиг; бэкап.
- **Шаги:**
  1. `PID=$(pgrep -f qgst-goen220 | head -1); kill -9 $PID` (в момент сохранения калибровки — повторить 3 раза с разной фазы).
  2. Проверить `config.ini`: `sha256sum`, `grep -c '#'`, `grep -v '#' | cut -d= -f1 | sort | uniq -d`.
  3. `systemctl restart qgst-goen220`; `AGE_SECONDS=30 ./hw_smoke.sh`.
  4. Восстановить конфиг из бэкапа; повторить сценарий с SIGINT (`systemctl stop`) для сравнения чистоты shutdown.
- **Ожидаемый результат / пороги:** конфиг не становится битым/пустым после SIGKILL (или восстанавливается из бэкапа за ≤ 1 минуту); после рестарта демон стартует ≤ 13 с, `FAIL=0`, **нет `signal: -100` в новых логах** (старый лог с -100 от SIGKILL нужно отфильтровать по времени); при SIGINT зафиксировать в отчёте известный риск «shutdown не совсем чистый» (недождавшиеся потоки/deleteLater).
- **Артефакты:** 3× `sha256sum` конфига, comparison SIGKILL vs SIGINT, `/tmp/hw_smoke/journal_*.log`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `main_app.cpp:119` (`shutdownGracefully(7000)`), `deinitGyroPlatform()` (642-661), `settingsmanager.cpp` (enqueueSave).

---

## 8. Стресс и производительность

### HW-32 — CPU / память при 60 к/с (утечки SlewRateLimiter)

- **Цель:** измерить нагрузку и подтвердить отсутствие утечек при максимальной частоте кадров.
- **Предусловия:** TV 1080p/60 + ИК 60 Гц, `mpph265enc`; демон работает ≥ 5 мин; клиент подключён.
- **Шаги:**
  1. `PID=$(pgrep -f qgst-goen220 | head -1)`; `top -b -n 60 -d 1 -p $PID | tail -n 60` (или `pidstat -u -r -p $PID 1 60`).
  2. `ps -o rss=,vsz= -p $PID` в начале и через 30 мин; `cat /proc/$PID/status | grep -E 'VmRSS|Threads'`.
  3. Проверить drop-счётчики: снять их в клиенте (SRT stats) и из `[Bridge]`/`[Diag]`-логов (`MPEG-TS.Diag_Logs=true` на время замера, затем вернуть `false`).
  4. Повторить замер с `Tracker_FPS=60` и `Step_MS=10`.
- **Ожидаемый результат / пороги:** суммарная CPU демона + ISP ≤ 70% одного ядра при 60 к/с (ориентир); **drop=0 при 60 к/с**; RSS растёт ≤ 10% за 30 мин (утечки SlewRateLimiter устранены); нет внятного роста `VmSize`; **нет `signal: -100`**.
- **Артефакты:** `top`/`pidstat` логи, таблица RSS, `[Bridge]/[Diag]` срез.
- **Критичность:** P1 (HIGH).
- **Ссылка:** SlewRateLimiter (утечки устранены), `gst_wrapper.cpp:398` (diag каждые 2 с), ключи `MPEG-TS.Diag_Logs`, `MPEG-TS.Encoder_Plugin`, `TrackerControl.Step_MS`.

### HW-33 — Потоки и fd-утечки при рестартах

- **Цель:** проверить, что циклы рестарта ISP/encode не оставляют потоки и дескрипторы.
- **Предусловия:** демон с TV+ИК; клиент подключён.
- **Шаги:**
  1. `PID=$(pgrep -f qgst-goen220 | head -1)`; снять baseline: `ls /proc/$PID/fd | wc -l`, `ps -o nlwp= -p $PID`, `cat /proc/$PID/status | grep Threads`.
  2. 20 раз: `systemctl restart isp-goen220` (или вызвать watchdog через отключение камеры на 2 с), пауза 5 с; после каждого цикла записать fd/threads.
  3. Дополнительно 10 раз `systemctl restart qgst-goen220` и снять те же метрики.
  4. Построить график/таблицу «номер рестарта → fd, threads».
- **Ожидаемый результат / пороги:** fd-счётчик после 20 рестартов отличается от baseline **не более чем на ±5**; число потоков стабильно ±2; в `/proc/$PID/fd` нет растущего числа `socket:`/`anon_inode:`; **нет `signal: -100`**; `[Watchdog] Encode pipeline not PLAYING` не появляется более 3 раз.
- **Артефакты:** таблица 30 замеров, `/tmp/hw_smoke/journal_*.log`.
- **Критичность:** P1 (HIGH).
- **Ссылка:** `gst_wrapper.cpp:1144-1176` (защита от гонки retry/restart), `deinitGyroPlatform()` (deleteLater), `main_app.cpp:119`.

---

## 9. Parity с QEMU (HW-34)

### HW-34 — Что проверяется в модели, а что только на железе

- **Цель:** разделить сценарии между qemu-user/qemu-system (см. `Software/tests/qemu/README.md`) и аппаратным стендом, чтобы не выдавать модельные результаты за железные.
- **Предусловия:** доступен `Software/build/qgst-goen220` (aarch64), sysroot, `fake_hw/config.ini` с `MPEG-TS.Encoder_Plugin=x265enc`; QEMU при наличии.
- **Шаги:**
  1. В qemu-user (`QEMU_LD_PREFIX=<sysroot> QT_QPA_PLATFORM=offscreen`) прогнать: старт без камер → `videotestsrc fallback` + `video_init timeout IGNORED`, разбор графа с `x265enc`/`openh264enc`, старт с невалидным `Encoder_Plugin` (HW-19), чтение/сохранение конфига (HW-14, HW-29, HW-30), парсинг `tracking.ini` (HW-15), CRASH-сценарий из `CRASH_ANALYSIS.md`.
  2. Сверить, что модельные маркеры совпадают с HW-04/HW-19 по тексту, **но не по таймингам**.
  3. Отметить в отчёте, что в qemu-user/QEMU недоступны: v4l2-кадры, `mpph265enc`/MPP, VISCA EV9500M, КСП/ГСП UART, I²C/GPIO, `isp-goen220`, реальные FPS/латентность/тепло — эти пункты переносятся в HW-01…HW-33.
  4. Для сетевых сценариев (HW-22/HW-23) при наличии qemu-system с hostfwd проверить только факт bind/close портов, не потери SRT под нагрузкой.
- **Ожидаемый результат / пороги:** каждый из HW-01…HW-33 помечен как «only HW» или «HW + QEMU (логика)»; **никакой модельный замер FPS/латентности не принимается как доказательство** для P0/P1-кейсов; расхождения логов между моделью и железом занесены в отчёт; **нет `signal: -100` в модельном прогоне** (если есть — это отдельный crash-баг, см. `CRASH_ANALYSIS.md`).
- **Артефакты:** таблица parity в отчёте прогона, логи qemu-user, `CRASH_ANALYSIS.md`.
- **Критичность:** P2 (MEDIUM).
- **Ссылка:** `Software/tests/qemu/README.md` §1, §1.1, `CRASH_ANALYSIS.md`, ключ `MPEG-TS.Encoder_Plugin`.

---

## 9.1. Дополнительные кейсы автомата сопровождения (HW-35…HW-48)

Общее для раздела: все кейсы требуют **реальную цель в поле зрения** и включённый
`GyroPlatform.Trace_Speed_Cmd=true` (только через `measure_latency.sh`, с восстановлением
конфига через `trap`). Метрики снимаются из `[PLATFORM] updateTrackerObject` /
`onTrackerSpeed` и из телеметрии терминала. Перед каждым кейсом — known-good конфиг.

### HW-35 — Время захвата после целеуказания
- **Цель:** измерить задержку от команды целеуказания до устойчивого `ok_match=1`.
- **Шаги:** 1) старт демона, дождаться захвата; 2) подать целевую рамку в новый участок кадра; 3) `journalctl -f | grep -E 'SET_TARGET|ok_match|updateTrackerObject'`; 4) засечь время до первой ненулевой рамки; 5) повторить 5 раз, разные удаления от центра.
- **Пороги:** захват ≤ 5 с в 5/5 попытках; после захвата `cx/cy` соответствуют заданной цели ±2 % кадра; нет `signal: -100`.
- **Артефакты:** 5× лог с таймкодами, сводная таблица времен.
- **Критичность:** P1. **Ссылка:** `tracker_thread.cpp:123-133` (SET_TARGET), `trsh_wrapper.cpp:195-218`.

### HW-36 — Точность сопровождения неподвижной цели
- **Цель:** измерить установившуюся ошибку и дрейф центра рамки.
- **Шаги:** 1) захватить неподвижную цель; 2) 60 с собирать `updateTrackerObject cx/cy`; 3) сравнить с эталонным центром (терминал/разметка); 4) посчитать среднюю и максимальную ошибку, тренд (дрейф).
- **Пороги:** средняя ошибка ≤ 1 % кадра, max ≤ 2 %; дрейф за 60 с ≤ 0,5 %; доля нулевых координат < 5 %.
- **Артефакты:** `/tmp/hw_latency/tracking_accuracy_*.txt`.
- **Критичность:** P1. **Ссылка:** `GyroPlatformHandler.cpp:315-395`, `tracker_adapter/pid_regulator.cpp:30-51`.

### HW-37 — Маневрирующая цель: step-реакция контура
- **Цель:** оценить быстродействие и перерегулирование при резком смещении цели.
- **Шаги:** 1) захватить цель; 2) сместить её на 10 % ширины кадра за ~0,2 с (ступень); 3) писать `onTrackerSpeed pitch/yaw` 10 с; 4) измерить время выхода в ±5 % нового положения и max|Δpitch|.
- **Пороги:** время выхода ≤ 1,0 с; перерегулирование ≤ 20 %; задержка avg < 80 мс; нет раскачивания (>3 знакопеременных выбросов — FAIL).
- **Артефакты:** график/таблица pitch(t), отчёт `measure_latency.sh`.
- **Критичность:** P1. **Ссылка:** `TrackerAdapter::step()`, slew limiter 10.0f, `Pid` без dt.

### HW-38 — Изменение размера цели (scale)
- **Цель:** проверить пересчёт `distX/distY` при смене `sizeX/sizeY`.
- **Шаги:** 1) захватить цель; 2) изменить её проекционный размер на ±30 % (дальше/ближе илиZoom); 3) снять `updateTrackerObject w/h` и команды скорости.
- **Пороги:** `sizeX/sizeY` в адаптере меняются следом; `dist` пересчитан (регрессия `recalcFrameDist`); рывок скорости ≤ 20 % от предыдущего значения; нет `-100`.
- **Артефакты:** лог пар «размер → скорость».
- **Критичность:** P2. **Ссылка:** `vdb_vrt_tracker_adapter_impl.cpp` (`recalcFrameDist`, `setCurTrackerFrameSize`).

### HW-39 — Длительная окклюзия и возврат
- **Цель:** проверить удержание компенсации дрейфа при долгой потере захвата.
- **Шаги:** 1) захватить цель; 2) скрыть её на 30 с; 3) вести `[PLATFORM]` и углы ГСП; 4) вернуть цель, засечь повторный захват; 5) повторить 3 цикла.
- **Пороги:** при `zahvat=0` координаты обнуляются, ГСП держит компенсацию (не уходит в 0/старую рамку); повторный захват ≤ 5 с; углы не «прыгают» > 2° в момент возврата.
- **Артефакты:** 3× лог окклюзии, таблица углов.
- **Критичность:** P1. **Ссылка:** `tracker_thread.cpp:176-189`, `GyroPlatformHandler.cpp:327-339`.

### HW-40 — Сопровождение на WIDE/TELE (gain scheduling)
- **Цель:** проверить интерполяцию коэффициентов по FOV (Wide↔Tele).
- **Шаги:** 1) TV-камера на широком FOV, захват; 2) плавно перейти к максимальному зуму; 3) снять частоту и амплитуду команд; 4) вернуться на Wide; 5) повторить для ИК.
- **Пороги:** коэффициенты пересчитываются при смене FOV (нет «залипшего» Kp с Wide); задержка < 80 мс на обоих концах; на Tele нет автоколебаний; `max|Δpitch|` не растёт > 2 раз.
- **Артефакты:** 2× отчёт по TV/ИК.
- **Критичность:** P1. **Ссылка:** `interpolateAndpreparePIDKoefs()`, `setTrackerStatusUpdate()` (смена канала).

### HW-41 — TV против ИК: сравнение контуров
- **Цель:** сравнить задержку, точность и частоту команд на двух каналах.
- **Шаги:** 1) один и тот же сценарий маневра на TV и на ИК; 2) `measure_latency.sh COLLECT_SECONDS=20` для каждого; 3) сравнить частоту кадров, avg/max latency, max|Δpitch|.
- **Пороги:** оба канала < 80 мс avg; ИК (до 60 Гц) не должен давать больше дублей, чем TV; частота команд ≈ 1000/Step_MS на обоих; расхождения зафиксировать в таблице.
- **Артефакты:** 2× `latency_report_*.txt`, сводная таблица.
- **Критичность:** P1. **Ссылка:** `TrackerControl.Tracker_FPS`, `IRCam.IR_Cam_Target_FPS`, `gst_wrapper.cpp` (videorate в encode-ветви).

### HW-42 — VISCA/EV9500M: гейт и NR/Wide-D
- **Цель:** проверить, что VISCA подключается только при реальной TV-камере и NR из конфига.
- **Шаги:** 1) старт с TV+ИК, снять `[EV9500M] real TV camera pipeline up`; 2) проверить `TV_Cam_2DNR=3`, `3DNR=3`, `WideD=false`; 3) выставить `WideD=true` → ожидаемый 3DNR=0; 4) старт без TV (только ИК) — VISCA подключаться не должен.
- **Пороги:** гейт срабатывает 1 раз; значения NR/Wide-D соответствуют конфигу (inquiry); при WideD=true 3DNR=0; в ИК-only нет VISCA-команд; нет `-100`.
- **Артефакты:** VISCA inquiry-лог, 2 конфига.
- **Критичность:** P2. **Ссылка:** `main_app.cpp:296-320`, `camera_ev9500m_worker.cpp` (NR/Wide-D).

### HW-43 — SET_ROI_EXT: достижимость команды
- **Цель:** подтвердить/опровергнуть, что команда изменения ROI доходит до трекера (известный риск: слот есть, подключения нет).
- **Шаги:** 1) старт, захват; 2) подать `SET_ROI_EXT` со значением 4; 3) `journalctl | grep -E 'SET_ROI_EXT|ROI_EXT='`; 4) повторить со значением 12.
- **Пороги:** ожидается лог `[TrackerThread] ROI_EXT=` и изменение размера/search-рамки; если лога нет — зафиксировать дефект «команда недостижима» (из аудита: `proc_setRoiExt` не подключён).
- **Артефакты:** лог команды, снимок ROI до/после.
- **Критичность:** P2. **Ссылка:** `gst_wrapper.cpp:proc_setRoiExt`, `tracker_thread.cpp:135-137` (SET_ROI_EXT).

### HW-44 — Slowdown по prepare score
- **Цель:** проверить, что ветка `m_enableSlowdownByPrepareScore` не влияет на контур (в бою поле выставляется в 0).
- **Шаги:** 1) штатный прогон с `_prepareScore=0`; 2) если терминал умеет подавать score — подать 0.5 и 0.1; 3) сравнить частоту/амплитуду команд.
- **Пороги:** при score=0 поведение как в базовом кейсе; при ненулевом — замедление пропорционально score² без рывков; если score недоступен — зафиксировать как «непроверено на стенде».
- **Артефакты:** 2–3 отчёта, пометка о доступности score.
- **Критичность:** P2. **Ссылка:** `GyroPlatformHandler.cpp:389-390`, `TrackerAdapter::step()` (slowdown-ветка).

### HW-45 — Невалидные/NaN координаты цели
- **Цель:** проверить устойчивость контура к мусорным координатам из телеметрии.
- **Шаги:** 1) во время сопровождения подать последовательно `cx=0xffff`, `cy=0xffff`, затем большие значения; 2) вести `[PLATFORM]`, `onTrackerSpeed`; 3) вернуть корректную цель.
- **Пороги:** нет `signal: -100`, нет NaN/Inf в командах (`pitch/nan` в логе — FAIL), платформа не уходит в насыщение > 1 с; после корректных координат захват ≤ 5 с.
- **Артефакты:** лог с мусорными пакетами.
- **Критичность:** P1. **Ссылка:** `PIDRegulator::calc()`, `SlewRateLimiter::limit()`, `SimpleExponentialFilter::update()` (фильтры NaN).

### HW-46 — Сопровождение без подключённой ГСП
- **Цель:** проверить, что нулевой/lost-интерфейс платформы не роняет контур.
- **Шаги:** 1) физически отключить ГСП; 2) старт, захват цели; 3) 30 с наблюдения; 4) подключить кабель, не перезапуская демона.
- **Пороги:** демона жив, нет `-100`/SIGABRT; ошибки UART логируются; после подключения команды идут ≤ 5 с; трекер продолжает считать кадры всё это время.
- **Артефакты:** лог UART-ошибок, счётчик кадров до/после.
- **Критичность:** P2. **Ссылка:** `SerialPort.cpp` (null-guard), `GyroPlatformHandler::onTrackerSpeed`.

### HW-47 — Компенсация дрейфа при потере захвата
- **Цель:** проверить `m_compensateGyroDrift` при включённой/выключенной компенсации.
- **Шаги:** 1) `enableCompensateGyroDrift(true)`, захват, затем скрыть цель на 10 с; 2) снять углы/скорости; 3) повторить с `false`; 4) сравнить.
- **Пороги:** при `true` ГСП держит `m_yawCorr/m_pitchCorr` (не ноль); при `false` команда обнуляется; переключение не вызывает скачок > 2°; нет `-100`.
- **Артефакты:** 2× лог углов.
- **Критичность:** P1. **Ссылка:** `GyroPlatformHandler.cpp:327-339, 588-605`.

### HW-48 — Насыщение привода и анти-windup
- **Цель:** проверить поведение при длительном большом рассогласовании (цель за пределами скорости привода).
- **Шаги:** 1) задать цель на краю кадра, платформа на limits; 2) держать 10 с; 3) снять `onTrackerSpeed` (должно упереться в `OutLim=20`), `pitch/yaw`, интеграл; 4) вернуть цель в центр, измерить время выхода.
- **Пороги:** команда не превышает `outLim` (20 °/s); после возврата — выход из насыщения ≤ 1 с без «провала»/раскачивания (анти-windup); `m_integ` не растёт неограниченно; нет `-100`.
- **Артефакты:** лог насыщения и выхода.
- **Критичность:** P1. **Ссылка:** `PIDRegulator::calc()` (clamp + integral_lim), `SlewRateLimiter`.

### HW-49 — Контроль результата по байтам ГСП UART (TX)
- **Цель:** подтвердить, что результат автомата сопровождения доходит **до провода** — декодировать реальные кадры CONTROL_SPEED, а не только Qt-логи.
- **Предусловия:** демон остановлен; known-good конфиг; ГСП подключена (`/dev/ttyS1`, 115200); цель захвачена. Включить **оба** ключа: `GyroPlatform.UART_Debug=true` (RAW TX/RX в лог, debug-переопределение таймингов 500/1000 мс) и `GyroPlatform.Trace_Speed_Cmd=true` (Qt-метки для сравнения). Старт демона.
- **Шаги:**
  1. Держать захват ≥ 20 с; снять лог: `journalctl -u qgst-goen220 -n 20000 > /tmp/hw_uart/source.log`.
  2. `LOG_FILE=/tmp/hw_uart/source.log EXPECTED_RATE=50 ./hw_uart_bytes.sh`.
  3. Сверить: число кадров CONTROL_SPEED, CRC8, частоту, `yaw/pitch` из байт против `[PLATFORM] onTrackerSpeed pitch=… yaw=…`.
  4. Повторить с `Step_MS=10` (`EXPECTED_RATE=100`) и на ИК-канале.
  5. Восстановить конфиг (UART_Debug и Trace=false), перезапустить демон.
- **Формат кадра (VDB):** 8 Б заголовка (`cmd=0x00`, `status`, `src.func/dev`, `dst.func=0x03`, `dst.dev`, `byteCount=8` LE) + payload `float32 yaw` + `float32 pitch` (LE) + CRC8 (poly `0x31`, init `0xFF`).
- **Пороги:** CRC-ошибок = 0, ошибок длины = 0, NaN/Inf = 0; частота ≈ `1000/Step_MS` ±15 % (50/100 Гц); `max|байт − Qt-лог| ≤ 0,01 °/с`; при debug-режиме дополнительно учесть, что опрос статуса 1000 мс (не 50) — итоговая загрузка линии ниже штатной.
- **Артефакты:** `/tmp/hw_uart_bytes/gsp_tx.raw.txt`, `uart_bytes_report.txt`, копия лога.
- **Критичность:** P1. **Ссылка:** `Goen220GyroPlatformHostPrivate.cpp:167-177` (RAW TX), `GyroPlatformProtocol.h` (`ControlSpeed`), `Goen220Crc.cpp` (CRC8), `main_app.cpp:640-658` (UART_Debug), `hw_uart_bytes.sh`.

---

## 10. Критерии приёма (общие)

- `hw_smoke.sh` возвращает 0, в выводе нет `FAIL`, процесс демона жив ≥ заданного `AGE_SECONDS`.
- В логах **отсутствует** `Handling termination event, signal: -100` (кроме специально проверенного HW-31 сценария SIGKILL, где строка относится к старому процессу).
- Все измеримые пороги из кейсов соблюдены: задержка < 80 мс (avg), drop=0 при 60 к/с, fd ±5, RSS ≤ +10%, ISP stop ≤ 6 с, восстановление камеры ≤ 10 с.
- После каждого теста демон и конфиг приведены в исходное состояние (`measure_latency.sh` делает это через `trap`; для остальных — вручную из бэкапа + `sha256sum -c`).
- Все несоответствия заносятся в отчёт с копией лога из `$OUT_DIR`, временем проявления и ID кейса.

---

## 11. Матрица покрытия рисков

| Риск (из аудита) | Закрывающие кейсы |
|---|---|
| Медленная детекция / `m_startupInProgress` не защищает от `handleSignal(-100)` | HW-01, HW-04, HW-06, HW-12, HW-13 |
| Запуск `startWorker()` до подключения `sig_STREAM_RDY` | HW-01, HW-13, HW-34 (логика в модели) |
| Watchdog stale рестартит ISP даже при TV-only (area 982–1007) | HW-02, HW-05, HW-11, HW-20, HW-33 |
| `serviceIspCtrl("stop")` ждёт до 6 с; порядок stop → детекция `/dev/video11` → restart теряет ИК | HW-05, HW-11, HW-13, HW-20 |
| Гонка encode-retry/restart/watchdog (второй пайплайн/fdsink) | HW-20, HW-22, HW-33 |
| Раздельные частоты: `*_Target_FPS` (кодировщик) vs `Tracker_FPS` (трекер); videorate только понижает; videorate в ветке кодировщика | HW-03, HW-10, HW-24, HW-25, HW-26, HW-32 |
| Дедупликация по frameId, чистка `m_obj`/`m_roi`, `reset()`, цель до первого кадра | HW-24, HW-25, HW-27 |
| PID без dt: `Step_MS` — часть коэффициентов, смена усиливает контур | HW-07, HW-26, HW-32 |
| ГСП: UART 115200, опрос 10 мс (100 Гц), timeout 10 мс — перегрузка линии; гонка CNewThread (connect до start); null-guard SerialPort | HW-08, HW-16, HW-26, HW-28 |
| Углы: нулевые значения, compat x/y (X/Z), `Angle_Mode` signed/unsigned | HW-28 |
| Энкодер: ключ `MPEG-TS.Encoder_Plugin` и parse error | HW-04, HW-14, HW-19, HW-34 |
| Два писателя `config.ini`, потеря inline-комментариев, дубли ключей | HW-07, HW-09, HW-14, HW-29, HW-30, HW-31 |
| Shutdown по SIGINT не совсем чистый | HW-31, HW-33 |
| Утечки SlewRateLimiter, fd/потоки при рестартах | HW-21, HW-32, HW-33 |
| SRT/RTP без клиента, обрывы соединения | HW-17, HW-22, HW-23 |
| Отсутствующий/битый конфиг, занятый UART/порт, нет прав на `/dev/video*` | HW-14, HW-15, HW-16, HW-17, HW-18 |
| Parity: что нельзя проверить в QEMU | HW-34 |
| Время захвата и точность сопровождения | HW-35, HW-36 |
| Маневр цели, перерегулирование, рывки (PID без dt) | HW-37, HW-26, HW-48 |
| Изменение размера/FOV, gain scheduling | HW-38, HW-40 |
| Длительная окклюзия, компенсация дрейфа | HW-39, HW-47 |
| Различия TV/ИК-контуров | HW-41, HW-03 |
| VISCA-гейт и NR/Wide-D | HW-42 |
| SET_ROI_EXT недостижим (известный дефект) | HW-43 |
| Slowdown по prepare score | HW-44 |
| Мусорные/NaN координаты | HW-45 |
| ГСП отключена во время сопровождения | HW-46 |
| Результат контура не доходит до UART (байты/CRC/частота) | HW-49, HW-08 |

---

## 12. НЕ покрыто (честно)

1. **Реальная тепловая стабилизация** ИК (кулер, `IRCam.IR_Cam_Thermo_Enable`) иповедение при перегреве/продолжительной работе в термокамере — нет термокамеры и датчиков в стенде.
2. **Точность VISCA-команд EV9500M** (зум/фокус, Wide-D ↔ 3DNR exclusivity, уровни 2DNR/3DNR) на живом объективе — нужна оптическая мишень и измеритель; проверяется только факт приёма команд.
3. **Абсолютная точность углов ГСП** — нет эталонного поворотного стенда/гироскопа; HW-28 проверяет только согласованность Demon ↔ терминал и диапазоны, а не физическую истинность.
4. **Сетевые повреждения SRT** (потеря пакетов 1–10%, reordering, дубли, jitter > 200 мс) — нужен `tc netem` на выделенном сегменте; HW-22 проверяет только disconnect/reconnect.
5. **Полный 8-часовой прогон под реальной операторской нагрузкой** — HW-21 задаёт 8 ч в автоматизированном режиме с целью в поле зрения, но без человека/реальной тактической нагрузки; возможны сценарии, не воспроизводимые в автоматизме.
6. **Взаимодействие с ЛДЦ-20И и объективом J200 по UART** как отдельные устройства — HW-16 проверяет только конфликт портов, не протокол дальномера/объектива.
7. **Внутренние гонки CNewThread / SerialPort** на уровне кода — на железе наблюдаются только косвенные признаки (нет SIGABRT/Q_ASSERT); детерминированная проверка требует unit-инструментация (см. `Software/tests/unit`), что выходит за зону этого плана.
8. **Электрические/аппаратные отказы** (обрыв UART/ISP, скачки питания, просадка 12 В, EMI) — нет управляемой аппаратной комиссии.
9. **QEMU как замена железа** — в qemu-user нет драйверов RK3588, MPP, ISP и реальных таймингов (HW-34); любые модельные FPS/латентности не переносятся на P0/P1-кейсы.
10. **Прошивка/загрузчик** (uboot, DTB, обновление rootfs) — план начинается после загрузки демона.
11. **Абсолютная точность сопровождения (HW-36/HW-37)** — нужна калиброванная оптическая мишень и эталон положения; на стенде измеряется только рассогласование Demon ↔ терминал и относительные метрики (дрейф, перерегулирование), а не физическая ошибка наведения.
12. **Поддержка prepare score (HW-44)** — если CorsairTerminal не передаёт `trackerPrepareScoreNorm`, slowdown-ветка остаётся непроверенной на железе (в коде поле выставляется в 0).
