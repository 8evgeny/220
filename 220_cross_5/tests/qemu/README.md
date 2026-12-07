# QEMU-моделирование qgst-goen220 (RK3588 / aarch64)

**Статус:** инфраструктура подготовлена заранее, **до установки QEMU**. QEMU в этом
репозитории не ставился и ничего не запускалось: скрипты проверяют наличие нужного
бинарника и при его отсутствии выходят с внятным сообщением (код `127`).

Объект моделирования: `Software/build/qgst-goen220` — кросс-собранный aarch64 ELF,
`Software/prebuild/config.ini`, `Software/prebuild/gst/tracking.ini`.

Справочные пути хоста (используются как значения по умолчанию в скриптах):

| Что | Путь |
| --- | --- |
| sysroot aarch64 | `/home/projects/goen-220/sysroot` |
| Qt6 ARM64 stage | `/home/projects/goen-220/qt_arm64_build/stage` |
| кросс-компилятор | `/bin/aarch64-linux-gnu-g++-11` |
| готовый бинарник | `Software/build/qgst-goen220` |
| плагины проекта | `Software/build/gst/*.so` |

---

## 1. qemu-user vs qemu-system — честный разбор

### qemu-user (`qemu-aarch64 -L <sysroot>`)

Это **эмуляция пользовательского режима**: трансляция syscall'ов aarch64 → x86_64
на уровне процессов. Хост-ядро остаётся хост-ядром; загрузки ядра, device tree и rootfs
нет вообще.

* `-L <sysroot>` подменяет **только** путь поиска ELF-интерпреттера/библиотек
  (`/lib/ld-linux-aarch64.so.1` и т.п.). Это **не chroot**: абсолютные пути внутри
  гостевого процесса остаются путями хоста. Поэтому `LD_LIBRARY_PATH`/`GST_PLUGIN_PATH`
  можно задавать обычными абсолютными путями хоста.
* `QEMU_LD_PREFIX=<sysroot>` — эквивалент `-L` через окружение; в `run_user.sh`
  выставляются оба, чтобы не было расхождений.
* Самый быстрый и самый полезный режим для этого проекта: запускает **тот самый**
  кросс-собранный бинарник и кросс-собранные unit-тесты aarch64, с настоящими
  `libQt6Core.so.6`, GStreamer 1.24 и `.so` плагинами из sysroot.

**Ограничения qemu-user (важно):**

* Нет драйверов ядра RK3588. `v4l2src` / `v4l2-ctl` на `/dev/video0`, `/dev/video11`
  не работают (устройств нет или ioctl не эмулируются) → в приложении срабатывает
  откат `videotestsrc fallback` (`m_syntheticVideo = true`). Это ожидаемый и
  инструментально полезный сценарий.
* Аппаратный `mpph265enc` (Rockchip MPP) в sysroot **недоступен**: файл
  `libgstrockchipmpp.so` есть, но `gst-inspect-1.0 mpph265enc` отвечает
  `No such element or plugin`, а `/dev/mpp_service` и mpp-ядро в qemu-user отсутствуют.
  Поэтому для моделирования используется подмена энкодера через ключ конфига
  `MPEG-TS.Encoder_Plugin=x265enc` (программный H.265, `libgstx265.so`).
  Настоящее аппаратное кодирование в qemu-user **не воспроизводится** —
  проверяются сборка графа, согласование caps и логика fallback.
* UART `/dev/ttyS0`, `/dev/ttyS7`, `/dev/ttyS8`, `/dev/ttyS9`, гироплатформа, I²C,
  GPIO, EV9500M VISCA, `service isp-goen220` — реального железа нет; используются
  заглушки из `fake_hw/`.
* Нет точных таймингов/производительности RK3588: любые замеры FPS и латентности
  под qemu-user не репрезентативны.
* Qt-платформа по умолчанию принудительно `offscreen` (`QT_QPA_PLATFORM=offscreen`),
  т.к. GUI/GBM/DRM в этом режиме недоступны.

### qemu-system (`qemu-system-aarch64 -M virt`)

Это **полная виртуальная машина**: своё ядро aarch64, свой rootfs, свой device tree.

**Ключевой честный факт: модели RK3588 в mainline QEMU НЕТ.** `-M virt` — это
обобщённая ARM64 virtual machine с virtio-устройствами и CPU `cortex-a57` / `max`.
В ней **нет** ISP, VPU/MPP, Rockchip GPIO/I²C/UART-контроллеров с адресами RK3588,
в virt-машине нет и `rk3588s-khadas-edge2.dtb` (DTB из sysroot предназначен для
реального железа и к `-M virt` не применяется). Поэтому system-режим здесь — это
**virt + минимальный rootfs + заглушки железа**, а не точная эмуляция SoC.

Что даёт этот режим сверх qemu-user:

* проверка загрузки ядра aarch64, монтирования rootfs, работы serial console,
  systemd/сервисов, user-mode сети с NAT и `hostfwd` (SRT/RTP/UDP между VM и хостом);
* проверка того, как приложение ведёт себя в «настоящей» multi-process среде с
  отдельным PID 1, а не как процесс хоста;
* проверка сетевого стека и таймаутов в условиях виртуальной машины (другой clocksource).

Что **нельзя** проверить ни в одном из режимов:

* реальный захват кадров с TV/ИК камер и работу ISP `isp-goen220`;
* аппаратное H.265-кодирование `mpph265enc` / Rockchip MPP;
* VISCA/EV9500M по UART, гироплатформу, LDC20I, IRLens, GPIO/poweroff;
* ошибки уровня драйверов, реальные FPS, латентность и тепловое поведение;
* корректность DTB/drivers RK3588 — для этого нужна реальная плата.

`run_system.sh` — это **шаблон**: он не содержит ядра/initrd/rootfs (их надо
собрать отдельно, например Buildroot/arm64 или Debian arm64 (`linux-image-arm64`)),
но передаёт все нужные точки входа через переменные `KERNEL`, `INITRD`, `ROOTFS`,
`SHARE_DIR`, `MEM`, `SMP`, `KERNEL_CMDLINE`. В VM приложение можно запустить либо
из rootfs, либо смонтировав этот каталог через 9p (`mount -t 9p -o trans=virtio work /work`).

### 1.1. Подмена энкодера: `MPEG-TS.Encoder_Plugin`

Пайплайн `run_GST_StreamMPEG_TS()` раньше хардкодил `mpph265enc`, из-за чего под
qemu-user падал сразу при разборе строки: `Pipeline parse error: no element "mpph265enc"`.
Теперь тип энкодера берётся из конфига:

| Ключ | Значение по умолчанию | Допустимые значения |
| --- | --- | --- |
| `MPEG-TS.Encoder_Plugin` | `mpph265enc` | `mpph265enc`, `x265enc`, `openh264enc` |

* Неизвестное значение нормализуется в `mpph265enc` (whitelist с fallback), поэтому
  опечатка в конфиге не сломает продовый пайплайн.
* **Прод:** `mpph265enc` — аппаратный H.265 через Rockchip MPP. Оставлять как есть.
* **`x265enc`** — **программный H.265 fallback только для моделирования/QEMU**
  (`libgstx265.so`, gst-plugins-bad). Используется в `fake_hw/config.ini`.
* `openh264enc` — программный H.264 fallback (тоже только для моделирования).

Имена элементов в графе **не меняются**: `tv_enc` / `ir_enc` остаются независимо от
плагина — по ним код запрашивает force key unit, вешает watchdog-пробы и пишет диагностику.
Кодек-зависимые части подстраиваются автоматически:

* `x265enc` не принимает NV12 (только I420 и 10/12-битные варианты), поэтому в TV-ветви
  перед энкодером стоит `videoconvert ! video/x-raw,format=I420` вместо `NV12`;
* для `openh264enc` после энкодера идут `h264parse` и `video/x-h264,...` вместо
  `h265parse` / `video/x-h265,...` (H.265-парсер не разберёт H.264);
* свойства энкодера тоже разные: `mpph265enc` — `bps`/`gop`/`bps-max`/`bps-min`,
  `x265enc` — `bitrate` (кбит/с)/`key-int-max`, `openh264enc` — `bitrate` (бит/с)/`gop-size`.

`config-interval=-1` у `h265parse`/`h264parse` остаётся допустимым для всех трёх
плагинов: парсер просто не вставляет дополнительные параметры кадра (x265enc отдаёт
VPS/SPS/PPS в самом потоке).

---

## 2. Логи: куда смотреть и почему

В `Software/src/app/main.cpp` установлен `customMessageHandler`: **все** `qDebug`,
`qInfo`, `qWarning`, `qCritical` пишутся в **stderr**. GStreamer-диагностика
(`g_printerr`) тоже идёт в stderr. Поэтому `run_user.sh` явно перенаправляет stderr
в лог-файл (и одновременно в терминал): по умолчанию
`Software/tests/qemu/.run/user/qgst-goen220.stderr.log`.

Маркеры, проверяемые `smoke_expect.sh`:

| Маркер | Источник | Смысл |
| --- | --- | --- |
| `[MPEG-TS] No cameras → videotestsrc fallback` | `gst_wrapper.cpp`, `g_printerr` | обе камеры недоступны, включён синтетический videotestsrc; проверяется по подстроке `videotestsrc fallback` (без Unicode-стрелки) |
| `[GST] video_init timeout IGNORED` | `main_app.cpp::proc_video_init_timeout`, `qWarning` | watchdog сработал, но процесс **не** убит: это не сбой |
| `sig_STREAM_RDY` | `GST_Wrapper::sig_STREAM_RDY` | **в исходниках не логируется**; скрипт принимает равнозначные маркеры готовности: `[Transport] Pipeline started`, баннер `MPEG-TS: ... TV:Y(test)`, `GST PIPE STARTED`, либо литерал `sig_STREAM_RDY`, если логирование добавят |
| `Handling termination event, signal: -100` | `main_app.cpp::handleSignal` | **запрещённый** маркер: watchdog всё-таки вызвал завершение (`-100` — служебный сигнал таймаута инициализации) |

Важный нюанс про `video_init timeout IGNORED`: он появляется **только если таймер
`video_init_timer` реально сработал**. В штатном быстром старте `sig_STREAM_RDY`
останавливает таймер и маркера может не быть. Поэтому `smoke_expect.sh` считает
проверку пройденной, если есть маркер `IGNORED`, **либо** есть маркер готовности
пайплайна и нет завершения по `-100`; принудительно требовать маркер можно через
`SMOKE_REQUIRE_WATCHDOG_MARKER=1`.

---

## 3. Быстрый старт (после установки QEMU)

```bash
cd Software/tests/qemu

# 1) подготовить заглушки железа (без root, ничего не устанавливает)
./fake_hw/prepare.sh

# 2) собрать aarch64-модель трекерного .so (реальный lib_trac_tmml_8_CL.so
#    требует OpenCL, которого нет под qemu; без подмены — SIGSEGV на первом кадре)
./fake_hw/build_tracker_stub.sh

# 3) запустить бинарник под qemu-user (config.ini / tracking.ini копируются
#    во временный ран-дир рядом с бинарником — приложение читает applicationDirPath())
TRACKER_STUB_DIR="$PWD/fake_hw/shadow/tracker_stub" \
USE_FAKE_HW=1 ./run_user.sh             # stderr пишется в .run/user/...stderr.log

# 4) разобрать лог
./smoke_expect.sh                       # возьмёт лог по умолчанию
./smoke_expect.sh /path/to/other.log    # или явный файл
echo $?                                 # 0 = успех, 1 = проблема

# 5) запустить кросс-собранный unit-тест вместо основного бинарника
./run_user.sh /path/to/aarch64/test_binary --gtest_filter=...
```

### 3.1. Автотест режимов скорости/точности: `run_flags_smoke.sh`

`run_flags_smoke.sh` фиксирует как **автоматическую регрессию** то, что флаги
режимов скорости/точности (A1/A2/A3) применяются и не ломают запуск демона.
Это не замена `smoke_expect.sh`, а надстройка: для каждого режима она готовит
отдельный `config.ini`, запускает `run_user.sh`, затем `smoke_expect.sh` и
выполняет жёсткие проверки лога.

```bash
./run_flags_smoke.sh                       # оба режима: default и fast
./run_flags_smoke.sh fast                  # только fast
OUT_DIR=/tmp/my_flags ./run_flags_smoke.sh # свои артефакты
echo $?                                    # 0 = все режимы PASS, 1 = есть FAIL (2 = подготовка)
```

| Режим | Что пишется во временный конфиг | Ожидаемое поведение |
| --- | --- | --- |
| `default` | копия `fake_hw/config.ini` без изменений (в нём этих ключей нет) | `false`×4, `Poll_Fast_MS=10` (значение по умолчанию `QSettings`) |
| `fast` | `TrackerControl.Use_Dt_PID=true`, `TrackerControl.Use_Velocity_FF=true`, `TrackerControl.Use_TwoDOF=true`, `TrackerControl.Event_Driven_Step=true`, `TrackerControl.Poll_Fast_MS=2` | `true`×4, быстрый опрос координат 2 мс |

**Важно:** ключи пишутся **с префиксом `TrackerControl.`** — именно так их читает
`SettingsManager::loadSettings()` (`settings.value("TrackerControl.Use_Dt_PID", …)`).
Без префикса флаги не применятся и тест корректно упадёт.

Внутри `$OUT_DIR` (по умолчанию `/tmp/qemu_flags_smoke`) создаются:
`config_<режим>.ini`, `<режим>.run.out`, `<режим>.smoke.out` и `run_<режим>/`
(ран-дир с бинарником, плагинами и логом `run_<режим>/qgst-goen220.stderr.log`).
Исходный `fake_hw/config.ini` **не изменяется**.

`QEMU_LOG` намеренно **не передаётся** в `run_user.sh`: для qemu-user это имя
переменной со списком элементов трассировки (`-d`), а не путь к файлу — если
задать туда путь, qemu печатает help и завершается с `rc=1`. Лог берётся из
собственного `RUN_DIR` каждого режима.

Перед тестом нужен прогретый GStreamer registry (он появляется после обычного
`run_user.sh` из раздела 3). Скрипт копирует
`.run/user/registry/gstreamer-1.0.registry` в ран-дир каждого режима: без этого
`gst-plugin-scanner` под qemu не укладывается в 20 с и приложение не доходит до
`main()`. Другой путь можно задать через `GST_REGISTRY_SEED=...`.

Жёсткие проверки (помимо `smoke_expect.sh`), для каждого режима:

* `TrackerControl flags: useDtPid= … useVelocityFF= … useTwoDof= … eventDrivenStep= …`
  — строка целиком, с ожидаемыми `false`×4 / `true`×4 (`GyroPlatformHandler.cpp`,
  `setTrackerControlFlags()`);
* нет предупреждения `Event_Driven_Step=true but Use_Dt_PID=false`;
* 0 вхождений `pure virtual`, `terminate called`, `Segfault`, `Pipeline parse error`,
  `signal: -100` (поиск регистронезависимый, строже формулировки);
* есть баннер готовности MPEG-TS (`MPEG-TS: … TV:Y(test)`) — признак, что граф поднялся;
* код запуска `0`, `124`, `130` или `137` (daemon — долгоживущий процесс, сам не
  завершается; `124` — истёк `RUN_TIMEOUT=20`, `130` — выход по SIGINT, `137` —
  `timeout` добил SIGKILL после `--kill-after=5s`; `139`/SIGSEGV и прочие — сбой);
* **только для `fast`:**
  * `GSP UART timings applied: statusPollMs= 50 …` (`main_app.cpp::initGyroPlatform()`) —
    ГСП-период остался штатным 50 мс (`GyroPlatform.Status_Poll_MS` в конфиге нет);
  * `Tracker coordinate poll period: 2 ms (config: TrackerControl.Poll_Fast_MS = 2 )`
    (`main_app.cpp`, строки 307–309) — подтверждение, что период из конфига применён.
    В скрипте ищется по более мягкому regex
    `Tracker coordinate poll period:[[:space:]]*2[[:space:]]*ms`, но **присутствие
    строки обязательно**; если в сборке сообщение переименуют, проверка упадёт —
    значит, нужно править и тест, и диагностику в `main_app.cpp`.

Итог печатается таблицей `режим → проверки → PASS/FAIL`, затем
`[flags] FLAGS SMOKE: PASS|FAIL` и код `0`/`1`.

Переменные: `OUT_DIR`, `BASE_CFG` (по умолчанию `fake_hw/config.ini`),
`RUN_TIMEOUT` (20), `TRACKER_STUB_DIR`, `GST_REGISTRY_SEED`, плюс все переменные
`run_user.sh` (`SYSROOT`, `QT_STAGE`, `QEMU_AARCH64`).

Полный контур с отдельной VM:

```bash
KERNEL=/path/to/Image INITRD=/path/to/initrd.img \
ROOTFS=/path/to/arm64-rootfs.ext4 \
SHARE_DIR=$(pwd) MEM=2048 SMP=2 \
./run_system.sh
# в гостевой машине: mount -t 9p -o trans=virtio work /work && /work/run_user.sh
```

### Переменные окружения

**`run_user.sh`**

| Переменная | Назначение / default |
| --- | --- |
| `QEMU_AARCH64` (или `QEMU`) | путь/имя qemu-эмулятора; по умолчанию ищутся `qemu-aarch64`, `qemu-aarch64-static` |
| `TRACKER_STUB_DIR` | каталог с `lib_trac_tmml_8_CL.so` из `Software/tests/tracker_stub` (модель трекера вместо OpenCL-бэкенда); см. `fake_hw/build_tracker_stub.sh` |
| `SYSROOT` | `/home/projects/goen-220/sysroot` |
| `QT_STAGE` | `/home/projects/goen-220/qt_arm64_build/stage` |
| `CONFIG_INI` | альтернативный config.ini (по умолчанию `fake_hw/config.ini`) |
| `TRACKING_INI` | альтернативный tracking.ini (по умолчанию копируется `Software/prebuild/gst/tracking.ini`) |
| `RUN_DIR` | `.run/user` — сюда кладутся копия бинарника, конфиги, плагины, registry |
| `QEMU_LOG` | `.run/user/qgst-goen220.stderr.log` |
| `RUN_TIMEOUT` | секунды; `0` (по умолчанию) — без ограничения, иначе `timeout --signal=INT` |
| `USE_FAKE_HW=1` | добавить в `PATH` каталог с подставными `sudo`/`service`/`v4l2-ctl` |
| `QEMU_NO_STAGE=1` | не копировать бинарник/конфиги, запустить указанный путь напрямую |
| `QEMU_STRACE=1` | включить syscall-trace qemu-user (отладочно) |

**`run_system.sh`**: `QEMU_SYSTEM` (или `QEMU`), `KERNEL`, `INITRD`, `ROOTFS`,
`SHARE_DIR`, `MACHINE` (`virt`), `CPU` (`cortex-a57`), `MEM` (`2048`), `SMP` (`2`),
`SERIAL` (`stdio` / `pty` / `none`), `MONITOR`, `KERNEL_CMDLINE`, `BIOS`.

**`smoke_expect.sh`**: `QEMU_LOG`, `SMOKE_REQUIRE_WATCHDOG_MARKER=1`.

**`run_flags_smoke.sh`**: `OUT_DIR` (`/tmp/qemu_flags_smoke`), `BASE_CFG`
(`fake_hw/config.ini`), `RUN_TIMEOUT` (20), `TRACKER_STUB_DIR`
(`fake_hw/shadow/tracker_stub`), `GST_REGISTRY_SEED`
(`.run/user/registry/gstreamer-1.0.registry`); аргументы — `default`, `fast`
(без аргументов прогоняются оба). Остальные переменные передаются в
`run_user.sh`.

### Структура

```
Software/tests/qemu/
├── README.md             этот файл
├── .gitignore            игнорирует .run/ и *.log
├── run_user.sh           qemu-aarch64 -L sysroot + окружение Qt/GST
├── run_system.sh         qemu-system-aarch64 -M virt (шаблон)
├── smoke_expect.sh       проверка маркеров в stderr-логе, return 0/1
├── run_flags_smoke.sh    регрессия режимов A1/A2/A3: default + fast, return 0/1
└── fake_hw/
    ├── README.md         что именно подменяется и почему
    ├── prepare.sh        создаёт заглушки (без root и без записи в /dev)
    ├── config.ini        минимальный конфиг: SRT off + videotestsrc fallback + x265enc
    ├── bin/              подставные sudo / service / v4l2-ctl (исходники)
    └── shadow/           генерируется prepare.sh: копии скриптов + dev/* + env.sh
```

### Диагностика

* `qemu: command not found` / `QEMU NOT FOUND` — QEMU ещё не установлен; это
  ожидаемо на момент подготовки. Проверка: `command -v qemu-aarch64`.
* `cannot open /lib/ld-linux-aarch64.so.1` — неверный `SYSROOT` или в нём нет
  загрузчика; проверьте `/home/projects/goen-220/sysroot/lib/ld-linux-aarch64.so.1`.
* `Could not find Qt platform plugin` — проверьте `QT_STAGE/plugins/platforms` и
  `QT_QPA_PLATFORM=offscreen`.
* `Pipeline parse error: no element "mpph265enc"` — конфиг запущен без подмены
  энкодера. Проверьте, что в ран-дир скопирован `fake_hw/config.ini` с
  `MPEG-TS.Encoder_Plugin=x265enc` (см. раздел 1.1); `prebuild/config.ini`
  содержит продовое значение `mpph265enc` и под QEMU не подходит.
  Успешный прогон: в логе есть баннер `MPEG-TS: ... TV:Y(test) IR:Y(test)` и
  нет `Pipeline parse error`.
* `[ISP] stop timeout` — не найден `sudo`; запустите `fake_hw/prepare.sh` и
  `USE_FAKE_HW=1`, либо убедитесь, что в PATH есть настоящий `sudo`.
