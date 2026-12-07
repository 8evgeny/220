# Аппаратные smoke-тесты GOEN-220 на RK3588

Каталог содержит только тестовые артефакты — исходники демона не меняются.
Железа в репозитории нет, поэтому скрипты предназначены для запуска **непосредственно на плате**.

| Файл | Назначение |
|---|---|
| `TEST_PLAN.md` | таблица тест-кейсов HW-01…HW-11 (цели, шаги, критерии, критичность) |
| `hw_smoke.sh` | быстрая проверка: `/dev/video*`, сервисы, PID, время жизни, логи, порты |
| `measure_latency.sh` | включение `GyroPlatform.Trace_Speed_Cmd`, сбор меток и расчёт задержки контура |
| `hw_camera_matrix.sh` | матрица старта TV+ИК / TV / ИК / без камер, таблица PASS/FAIL (HW-01…HW-04) |
| `hw_config_integrity.sh` | целостность `config.ini` после работы демона: дубли, диапазоны, эталон (HW-09) |
| `hw_uart_load.sh` | оценка загрузки UART ГСП по логу `[PLATFORM]` и трафику протокола (HW-08) |

## 1. Установка на плату

Скопировать каталог на плату (пример — в домашний каталог пользователя `khadas`):

```sh
scp -r Software/tests/hardware khadas@<IP_ПЛАТЫ>:/home/khadas/hw_tests
ssh khadas@<IP_ПЛАТЫ>
cd /home/khadas/hw_tests
chmod +x *.sh
```

Скрипты используют только bash, coreutils, grep/sed/awk и, при наличии, `journalctl`,
`ss`/`netstat`, `pgrep`, `v4l2-ctl`. Отсутствие любого из необязательных инструментов
не приводит к падению: соответствующий пункт выдаёт `WARN`.

Обязательно уточнить имена сервисов под конкретный стенд (по умолчанию
`ISP_SERVICE=isp-goen220`, `DAEMON_SERVICE=qgst-goen220`, бинарник `qgst-goen220`).
Если демон запускается не через systemd, а напрямую, проверка сервиса даст FAIL —
в этом случае запустите скрипт с пустым/другим `DAEMON_SERVICE` и ориентируйтесь на
проверку PID (`pgrep`/`/proc`) и лог.

## 2. `hw_smoke.sh` — быстрая проверка

```sh
./hw_smoke.sh
AGE_SECONDS=30 ./hw_smoke.sh                    # жёстче: процесс должен жить 30 с
DAEMON_SERVICE=qgst-goen220-daemon ./hw_smoke.sh
LOG_FILE=/tmp/goen220.log ./hw_smoke.sh         # если journalctl недоступен
TV_DEV=/dev/video0 IR_DEV=/dev/video11 ISP_DEV=/dev/video31 ./hw_smoke.sh
UDP_PORTS="52516 5016" TCP_PORTS="52516" ./hw_smoke.sh
OUT_DIR=/tmp/my_smoke ./hw_smoke.sh
```

Что проверяет (по порядку секций в выводе):

1. **V4L2-устройства** — листинг `/dev/video*`, ожидаемые `/dev/video0` (TV), `/dev/video11` (ИК),
   `/dev/video31` (ISP). Отсутствие камер — `WARN`, не FAIL: тесты HW-02…HW-04 могут
   выполняться с отключённой камерой. При наличии `v4l2-ctl` печатает первые строки
   `--list-formats-ext` (проверка, что v4l2 не «меняет» частоту камеры).
2. **Сервисы** — `is-active` через `systemctl`, fallback на `/usr/sbin/service`.
3. **Процесс демона** — PID через `pgrep -f` (fallback — обход `/proc`), затем цикл
   `kill -0` в течение `AGE_SECONDS` (по умолчанию 10 с). Если процесс умер раньше — FAIL.
4. **Логи** — `journalctl -u <демон> -u <ISP> -n 200`; при пустом выводе — `LOG_FILE`,
   затем `/var/log/syslog`. Ищет `signal: -100` (FAIL), считает маркеры
   `CAM CHECK`, `videotestsrc`, `video_init timeout`, `Watchdog`, `PLATFORM`.
5. **Порты** — `ss -lunp` / `netstat -lunp` / `/proc/net/udp`; UDP 52516 (приём команд
   с хоста) и 5016 (SRT MPEG-TS), TCP 52516. По умолчанию проверяются именно они;
   список переопределяется `UDP_PORTS` / `TCP_PORTS`.

Артефакты (по умолчанию `/tmp/hw_smoke`):

- `journal_<время>.log` — срез лога;
- `ss_lunp_<время>.txt` — снимок слушающих UDP-портов.

**Интерпретация:** `FAIL=0` и `РЕЗУЛЬТАТ: OK` — smoke пройден. Код возврата `1` означает
наличие FAIL. `WARN` — повод проверить вручную, но не блокирует. Если в логе найдено
`Handling termination event, signal: -100` — это аварийный выход `handleSignal(-100)`,
тест считается проваленным независимо от остальных пунктов (см. HW-01…HW-06).

## 3. `measure_latency.sh` — замер задержки сопровождения

Полный цикл (рекомендуемый):

```sh
COLLECT_SECONDS=20 ./measure_latency.sh
```

Скрипт:

1. находит `config.ini` (переопределяется `CONFIG_FILE=/путь/config.ini`) и делает
   бэкап `<config>.bak.<timestamp>`;
2. **останавливает демон**, ставит `GyroPlatform.Trace_Speed_Cmd=true`, запускает демон;
   (порядок важен: в проекте известна проблема «два писателя config.ini»);
3. ждёт `SETTLE_SECONDS` (по умолчанию 5 с), затем `COLLECT_SECONDS` (по умолчанию 20 с) —
   в это время нужно, чтобы цель была захвачена и сопровождалась;
4. собирает `journalctl -o short-iso -u <демон> --since <старт>` и awk-ом считает:
   - задержку `onTrackerSpeed − updateTrackerObject` (min/avg/max, мс);
   - период между `onTrackerSpeed` (min/avg/max, мс и Гц);
   - частоту `[PLATFORM]`-меток;
5. **через `trap EXIT` всегда восстанавливает исходный конфиг и перезапускает демон**.

Опции:

```sh
# уже включили Trace вручную и перезапустили демон — только собрать лог:
LOG_FILE=/tmp/goen220.log ./measure_latency.sh --collect-only

# не трогать демон (например, он под управлением другого оператора):
NO_RESTART=1 ./measure_latency.sh COLLECT_SECONDS=20

# другой каталог результатов:
OUT_DIR=/tmp/my_lat ./measure_latency.sh
```

Артефакты (по умолчанию `/tmp/hw_latency`):

- `platform_trace_<время>.log` — сырой лог демона за окно;
- `platform_lines_<время>.log` — только строки `[PLATFORM]`;
- `latency_report_<время>.txt` — сводка и предупреждения.

**Интерпретация отчёта:**

- `updateTrackerObject` и `onTrackerSpeed` должны быть > 0. Если `НЕТ пар…` — trace не
  включился либо цель не захвачена; код возврата `2`.
- Задержка `onTrackerSpeed − updateTrackerObject` ориентировочно равна одному шагу
  контура + джиттер: при `TrackerControl.Step_MS=20` это порядок 10–60 мс.
  Систематическое превышение (>100 мс) — повод проверить PID без dt и загрузку CPU.
- `Период onTrackerSpeed` должен соответствовать частоте адаптера (~50 Гц при
  `Step_MS=20`). Если скрипт пишет `ВНИМАНИЕ: частота onTrackerSpeed > 80/с` —
  сверьтесь с риском по UART ГСП: 115200, опрос статуса 10 мс (100 Гц) и timeout 10 мс
  перегружают линию.
- Метки `[PLATFORM]` печатаются **только** при `GyroPlatform.Trace_Speed_Cmd=true`; без
  этого флага `onTrackerSpeed` гейтится и в логе пусто — это не ошибка демона.

Код возврата: `0` — отчёт получен, `1` — критическая ошибка (нет конфига/лога),
`2` — лог есть, но пар меток нет.

## 4. `hw_camera_matrix.sh` — матрица старта (HW-01…HW-04)

Скрипт прогоняет четыре сценария: **TV+ИК**, **только TV**, **только ИК**, **без камер**
(videotestsrc fallback). Для каждого сценария из исходного `config.ini` делается отдельная
**копия** в `$OUT_DIR/cfg_<время>/`, в которой правятся три ключа:

- `TVCam.TV_Cam_Enable` / `IRCam.IR_Cam_Enable` — включают/выключают каналы;
- `MPEG-TS.Encoder_Plugin` — плагин энкодера (по умолчанию `mpph265enc`, переопределяется
  `ENCODER_PLUGIN=x265enc` для QEMU/моделирования).

**Рабочий `config.ini` не трогается**, пока явно не задан `--apply`. Есть четыре режима:

```sh
# 0) Черновой прогон: только подготовить копии конфигов и напечатать план
DRY_RUN=1 CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini ./hw_camera_matrix.sh

# 1) Полуавтоматический (по умолчанию): скрипт печатает путь к готовому конфигу,
#    оператор копирует его в рабочий при ОСТАНОВЛЕННОМ демоне, стартует демон и жмёт Enter.
CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini WAIT_SECONDS=30 ./hw_camera_matrix.sh

# 2) Автоматический со своим лаунчером: %CONFIG% заменяется путём к копии конфига сценария,
#    дополнительно экспортируется HW_CONFIG_FILE.
DAEMON_CMD='QT_PLUGIN_PATH=/home/khadas/qt-projects/plugins ./qgst-goen220 --config %CONFIG%' \
WAIT_SECONDS=30 CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini ./hw_camera_matrix.sh

# 3) Автоматический с подменой рабочего конфига (только на стенде, где это допустимо!):
sudo env CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini WAIT_SECONDS=30 \
    ./hw_camera_matrix.sh --apply
```

В `--apply` режиме скрипт требует root/`sudo -n`, делает бэкап
`<config>.bak.matrix.<timestamp>`, на каждый сценарий останавливает демон, записывает копию
конфига, стартует сервис, а через `trap EXIT` **всегда** возвращает исходный конфиг и (если
`RESTART_AFTER=1`, по умолчанию) перезапускает демон.

Что проверяется в логе каждого сценария (после выдержки `WAIT_SECONDS`, по умолчанию 30 с):

| Сценарий | TV_Cam_Enable | IR_Cam_Enable | Ожидаемый маркер |
|---|---|---|---|
| `TV_IR` | true | true | баннер `MPEG-TS: … TV:Y IR:Y`, без `(test)`, без fallback |
| `TV_ONLY` | true | false | баннер `… TV:Y IR:N`, без `(test)` |
| `IR_ONLY` | false | true | баннер `… TV:N IR:Y`, без `(test)` |
| `NO_CAM` | false | false | `[MPEG-TS] No cameras → videotestsrc fallback`, в баннере `TV:Y(test) IR:Y(test)` |

Для всех сценариев FAIL дают `signal: -100`, `Segfault`/`SIGSEGV`, `Pipeline parse error`
и отсутствие баннера `MPEG-TS:`. Для `NO_CAM` дополнительно ищется
`[GST] video_init timeout IGNORED: synthetic videotestsrc mode` (его отсутствие — WARN,
зависит от тайминга). Лог берётся из `journalctl -u $DAEMON_SERVICE --since <T0>`, затем из
stdout запущенного процесса и, если ничего нет, из `LOG_FILE`.

Артефакты (по умолчанию `/tmp/hw_camera_matrix`):

- `cfg_<время>/{TV_IR,TV_ONLY,IR_ONLY,NO_CAM}.ini` — готовые конфиги сценариев;
- `config_original_<время>.ini` — снимок исходного конфига;
- `matrix_<сценарий>_<время>.log`, `stdout_<сценарий>_<время>.log` — логи;
- `matrix_report_<время>.txt` — итоговая таблица.

**Интерпретация:** статусы `PASS` / `FAIL` / `DRY` (план без запуска) / `SKIP` (нужен
интерактивный оператор: stdin не терминал). `SKIP` и `DRY` не портят код возврата;
`FAIL` → код `1`. `PASS` означает только корректность маркеров в логе — саму картинку у
клиента (SRT/UDP) всё равно нужно посмотреть вручную.

## 5. `hw_config_integrity.sh` — целостность `config.ini` (HW-09)

Запускать **после** работы демона (в т.ч. после `measure_latency.sh` и матрицы), чтобы
поймать потерю/перезапись ключей «двумя писателями». Эталон —
`Software/prebuild/config.ini` (переопределяется `REFERENCE_FILE=`).

Что проверяет:

- размер файла > 0 и завершающий перевод строки (обнаружение обрезанного файла);
- секцию `[General]`, отсутствие дублей ключей (awk) и inline-комментариев (`#`/`;` после
  `=` — QSettings включит их в значение);
- обязательные ключи и диапазоны:

  | Ключ | Допустимые значения |
  |---|---|
  | `Network.Telemetry_Period_MS` | 10…1000 |
  | `TrackerControl.Tracker_FPS` | 0…120 |
  | `TrackerControl.Step_MS` | 5…200 |
  | `MPEG-TS.Encoder_Plugin` | `mpph265enc`, `x265enc`, `openh264enc` |
  | `Telemetry.Angle_Mode` | `unsigned`, `signed` |

  Диапазоны совпадают с `qBound()` в `settingsmanager.cpp`. При дублях проверяется
  **последнее** значение (именно его возьмёт QSettings);
- сравнение с эталоном через `diff -u` (различия — WARN: калибровка/IP Hierarchy
  могут меняться; файл меньше 50 % эталона — FAIL);
- необязательно: строки про запись настроек в логе (`LOG_FILE=`).

```sh
CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini ./hw_config_integrity.sh
LOG_FILE=/tmp/goen220.log CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini ./hw_config_integrity.sh
OUT_DIR=/tmp/my_cfg_check CONFIG_FILE=/opt/goen220/config.ini ./hw_config_integrity.sh
```

Артефакты (по умолчанию `/tmp/hw_config_integrity`): `config_integrity_report_<время>.txt`,
`duplicate_keys_<время>.txt`, `inline_comments_<время>.txt`, `config_diff_<время>.txt`.

**Интерпретация:** `РЕЗУЛЬТАТ: OK` / код `0` — конфиг цел; `FAIL` / код `1` — есть
дубли, inline-комментарии, обрезание, неверные значения или отсутствующие ключи. `WARN` по
`diff` с эталоном — норма для рабочей калибровки/IP-адресов, но сверьте список отличий вручную.
Особое внимание: после `measure_latency.sh` `GyroPlatform.Trace_Speed_Cmd` должен вернуться
в `false` (сверьте с эталоном).

## 6. `hw_uart_load.sh` — загрузка UART ГСП (HW-08)

Разбирает лог, снятый при `GyroPlatform.Trace_Speed_Cmd=true`, считает частоту маркеров
`[PLATFORM] setControlSpeed`, `onTrackerSpeed`, `updateTrackerObject` и оценивает трафик:

```
байты/с = частота_команд_скорости × 17
        + частота_опроса_статуса × (9 + 56)
загрузка = байты/с / 11520 × 100 %
```

- команда скорости — 17 Б, запрос статуса — 9 Б, ответ — 56 Б (1:1 запросу);
- 115200 8N1 = 11520 Б/с полезных;
- частота опроса статуса по умолчанию 100 Гц (`STATUS_PERIOD_MS=10` — именно так ставит
  `main_app.cpp` в режиме слежения; вне слежения — 1000 мс);
- `onTrackerSpeed` и `PID->host setControlSpeed` — диагностические «близнецы» той же
  команды, в байты **не складываются**; расчёт идёт по `setControlSpeed` с fallback на
  `onTrackerSpeed`, если первых меток нет.

```sh
# Готовый лог с Trace_Speed_Cmd=true (удобно для разбора на хосте):
LOG_FILE=/tmp/goen220.log ./hw_uart_load.sh

# Сбор из systemd (можно несколько unit'ов):
JOURNAL_UNITS='qgst-goen220 isp-goen220' COLLECT_SECONDS=20 ./hw_uart_load.sh

# Мягкий режим слежения (опрос статуса 1000 мс) и жёсткий порог для CI:
STATUS_PERIOD_MS=1000 WARN_PERCENT=30 FAIL_ON_HIGH=1 LOG_FILE=/tmp/goen220.log ./hw_uart_load.sh
```

Окно анализа вычисляется по меткам времени в логе (поддерживаются `.` и `,` как разделитель
дробной части); если меток времени нет — используется `COLLECT_SECONDS` (по умолчанию 20 с).

Артефакты (по умолчанию `/tmp/hw_uart_load`): `uart_log_<время>.log` (срез лога),
`uart_load_report_<время>.txt` (счётчики, байты/с, `LOAD_PCT=…`).

**Интерпретация:** предупреждение `ПРЕДУПРЕЖДЕНИЕ: загрузка > 30 %` — сигнал риска из
TEST_PLAN (HW-08): при 100 Гц опроса статуса один только обмен даёт 6500 Б/с ≈ 56 % линии,
а команды скорости добавляют сверху. Рекомендация — увеличить `STATUS_PERIOD_MS`/таймаут
ожидания ответа или снизить частоту команд. Код возврата `0` даже при WARN; `FAIL_ON_HIGH=1`
делает выход `1` при превышении порога. Если меток `[PLATFORM]` нет — скрипт выдаёт WARN
(проверьте `GyroPlatform.Trace_Speed_Cmd=true` и захват цели). Нет лога вовсе — FAIL/код `1`.

## 7. Порядок прогона (полный)

```sh
# 0. Черновой прогон матрицы: проверить, что конфиги сценариев собираются правильно
DRY_RUN=1 ./hw_camera_matrix.sh

# 1. Базовый smoke после старта демона
AGE_SECONDS=30 ./hw_smoke.sh

# 2. Матрица старта TV+ИК / TV / ИК / без камер (полуавтоматический режим)
CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini WAIT_SECONDS=30 ./hw_camera_matrix.sh

# 3. Старт с одной камерой и таймаутом 7000 мс — демон не должен умирать
#    (перед стартом выставить CameraCheck.TV_First_Frame_Timeout_MS=7000 при остановленном демоне)
AGE_SECONDS=30 ./hw_smoke.sh

# 4. Замер контура (сам восстановит конфиг)
COLLECT_SECONDS=20 ./measure_latency.sh
LOG_FILE=$(ls -t /tmp/hw_latency/platform_trace_*.log | head -n1) ./hw_uart_load.sh

# 5. Целостность конфига после всех правок/замеров
CONFIG_FILE=/home/khadas/qt_projects/qgst-goen220/config.ini ./hw_config_integrity.sh

# 6. Повторный smoke — убедиться, что демон после замеров жив и порты слушаются
./hw_smoke.sh
```

Полная матрица сценариев (отключение камеры на ходу, задержки, UART, config.ini и т.д.) —
в `TEST_PLAN.md`.

## 8. Меры предосторожности

- **Все правки `config.ini` — при остановленном демоне.** Демон сохраняет часть ключей
  сам (калибровка гироплатформы, настройки), поэтому параллельная запись может потерять
  изменения. `measure_latency.sh` соблюдает это правило; при `NO_RESTART=1` — не гарантирует.
- Если демон использует отладочный конфиг `config_test_gsp.ini` (сборка с
  `GYRO_PLATFORM_USE_DEBUG_CONFIG`), передайте его явно через `CONFIG_FILE=`.
- Скрипты не изменяют прошивку и не меняют исходники; единственный изменяемый файл на
  плате — `config.ini`, и то с автоматическим бэкапом/восстановлением.
- `hw_camera_matrix.sh` по умолчанию работает только с копиями конфигов; `--apply`
  подменяет рабочий `config.ini` и требует root/`sudo -n`. Перед `--apply` убедитесь,
  что есть бэкап и что демон остановлен (скрипт сделает это сам, но не отменяет правил).
- `hw_uart_load.sh` ничего не включает в конфиге: метки `[PLATFORM]` должны быть уже
  включены (`GyroPlatform.Trace_Speed_Cmd=true`, как это делает `measure_latency.sh`).
  Оценка байтов — верхняя граница при 1:1 запрос/ответ статуса.
- После тестов с отключением камер убедитесь, что ISP поднят:
  `systemctl status isp-goen220`, `/dev/video11` и `/dev/video31` на месте.
