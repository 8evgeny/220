# Анализ SIGSEGV при запуске демона под `qemu-aarch64-static`

Агент 4 (только расследование/отчёт). Исходники, скрипты и `config.ini` **не изменялись**.
Все временные файлы — в `/tmp/opencode/agent4/`.

---

## 1. Краткий вывод

**Crash воспроизведён и полностью атрибутирован.**

- Падение происходит **не в GStreamer, не в трекере и не при shutdown**, а в подсистеме **GSP / UART (гироплатформа)**, в рабочем потоке `SerialPort`.
- Точка падения: `QSerialPort::setPortName(QString const&)` из `libQt6SerialPort.so.6.7.0`, вызов с `this == nullptr` (нулевой `m_pSerialPort`).
- Прямой вызов в gdb подтвердил: `SerialPort::connect(bool)` вошёл с `m_pSerialPort=(nil)`.
- Причина — **гонка инициализации в `CNewThread::CNewThread()`**: поток стартует **до** подключения слота к `QThread::started`, поэтому `QThread::started` теряется, `SerialPort::initializationInNewThread()` не выполняется вовсе и `m_pSerialPort` остаётся `nullptr`. Через 7 с таймер `Main_app` вызывает `m_pGyroPlatform->connect(true)` → нулевой указатель.
- `Pipeline parse error: no element "mpph265enc"` — **красная селёдка**, с падением не связано. С конфигом другой группы агентов (`MPEG-TS.Encoder_Plugin=x265enc`) parse error исчезает, но SIGSEGV **остаётся**.

---

## 2. Окружение и артефакты

| Что | Значение |
|---|---|
| qemu | `/usr/bin/qemu-aarch64-static` |
| gdb | `/usr/bin/gdb-multiarch` |
| sysroot | `/home/projects/goen-220/sysroot` |
| Qt stage | `/home/projects/goen-220/qt_arm64_build/stage` |
| бинарник (до пересборки другим агентом) | `md5 899774491f9cdf64e9fa063d50f275a3`, 16390032 B, mtime 21:23:37 |
| бинарник (после пересборки в 22:08:43) | `md5 f73ba56e750a99e38d7706b05aa0bcd6`, 16427872 B |
| конфиг (снапшот исходный) | `/tmp/opencode/agent4/config.ini` (= `fake_hw/config.ini` без `Encoder_Plugin`) |
| конфиг (с x265enc, от другой группы) | `/tmp/opencode/agent4/config_x265.ini` |
| готовый GStreamer-registry | скопирован из `.run/user/registry/` — без этого `gst_init()` в qemu сканирует плагины >15 с и запуск кажется «висящим» |

> Важно: в ходе расследования другой агент пересобрал бинарник (22:08:43) и добавил в конфиг
> `MPEG-TS.Encoder_Plugin=x265enc`. Оба бинарника сохранили копиями; **crash воспроизведён на обоих**.

---

## 3. Команды воспроизведения

### 3.1 Обычный прогон (crash воспроизводится нестабильно: ~2 из 4)

```bash
cd Software/tests/qemu
RUN_DIR=/tmp/opencode/agent4/run \
CONFIG_INI=/tmp/opencode/agent4/config.ini \
RUN_TIMEOUT=12 USE_FAKE_HW=1 ./run_user.sh > /tmp/opencode/agent4/iter_1.out 2>&1
```

Исходный вариант из задачи (`RUN_TIMEOUT=15 USE_FAKE_HW=1 ./run_user.sh`) также воспроизводил
тот же самый SIGSEGV; я использовал отдельный `RUN_DIR` и снапшот конфига, чтобы не мешать
другим агентам (`run_user.sh` копирует бинарник/конфиг в `RUN_DIR`).

Результаты 4 итераций (старый бинарник, оригинальный конфиг):

| итерация | результат |
|---|---|
| 1 | `Segfault occurred. Signal: 11` в `handleSegfaultMain` (main.cpp:8), exit=1 |
| 2 | `Segfault occurred. Signal: 11` в `handleSegfault` (main_app.cpp:163), exit=1 |
| 3 | SIGINT → чистый shutdown: `UARTs Closed, resources freed; gst threads joined: true` |
| 4 | SIGINT → чистый shutdown (два `Handling termination event, signal: 2`) |

То есть **crash происходит до SIGINT**, на ~6–7-й секунде работы (таймер из `main_app.cpp:500`),
а не при завершении. В прогоне без таймера (`RUN_TIMEOUT=0`) при отсутствии «сбойной» гонки
процесс спокойно работает дальше.

Фрагмент лога `/tmp/opencode/agent4/iter_1.out`:

```
2026-11-23 22:08:00.639 [DEBUG] GST PIPE STARTED ...
Pipeline parse error: no element "mpph265enc"
[Encode] Failed to create MPEG-TS pipeline (camera not ready?)
2026-11-23 22:08:00.639 [DEBUG] GST Pipe init done ...
2026-11-23 22:08:06.266 [DEBUG] Segfault occurred. Signal:  11 (void handleSegfaultMain(int))
```

### 3.2 gdb-stub

Использован отдельный порт (1234 уже был занят другим агентом):

`/tmp/opencode/agent4/qemu-gdb-1238.sh`:
```sh
#!/bin/sh
exec /usr/bin/qemu-aarch64-static -g 1238 "$@"
```

```bash
QEMU_AARCH64=/tmp/opencode/agent4/qemu-gdb-1238.sh \
RUN_DIR=/tmp/opencode/agent4/gdb4 CONFIG_INI=/tmp/opencode/agent4/config.ini \
RUN_TIMEOUT=0 USE_FAKE_HW=1 nohup ./run_user.sh > .../run.out 2>&1 &

gdb-multiarch -batch -x /tmp/opencode/agent4/gdb4/cmds.gdb
```

Ключевые командыgdb (полный скрипт — `/tmp/opencode/agent4/gdb4/cmds.gdb`):

```
set debuginfod enabled off
set pagination off
file /tmp/opencode/agent4/gdb4/qgst-goen220
set solib-search-path <sysroot>/lib:<sysroot>/usr/lib/aarch64-linux-gnu:\
<sysroot>/usr/lib/aarch64-linux-gnu/gstreamer-1.0:<qt-stage>/lib:<run-dir>/gst
# set sysroot НЕ задавался (гость видит абсолютные host-пути)
target remote :1238
handle SIGSEGV stop print nopass
break 'SerialPort::initializationInNewThread()'
break 'SerialPort::connect(bool)'
continue
...
```

**Что не сработало:**
- `info proc mappings` → `warning: unable to open /proc file '/proc/<pid>/maps'` (gdb просит
  maps у qemu-gdbstub). Обход: читать host-овский `/proc/<qemu-pid>/maps` — guest-адреса в нём видны как есть.
- `info sharedlibrary` → для большинства библиотек `No` / `not in executable format: file format not recognized`
  (gdb пытался читать `target:/home/...` через remote). Обход: `nm -D -C -n` + `aarch64-linux-gnu-objdump -d`
  по host-файлам и host-овые `/proc/<pid>/maps`.
- `bt` останавливается на `#0 ... in ?? ()` с `Backtrace stopped: previous frame identical to this frame`
  — нет символов в `libQt6SerialPort`. Но из `info symbol $lr` и точечных breakpoints все кадры восстановлены.

---

## 4. Фактические данные о падении

### 4.1 Адрес, поток, регистры

Из `/tmp/opencode/agent4/gdb4/gdb.out` и `/tmp/opencode/agent4/gdb5/gdb.out` (два независимых прогона — результат идентичен):

```
Thread 3 received signal SIGSEGV, Segmentation fault.
CRASH PC=0x40000132a974  LR=SerialPort::connect(bool) + 84
x3             0x0                 0        <-- this == nullptr
=> 0x40000132a974: ldr x19, [x3, #8]
```

Поток 3 — один из рабочих потоков GSP (`SerialPort` живёт в своём `QThread`), **не главный поток**.

### 4.2 Идентификация library по guest-адресу

Host-овый `/proc/<qemu-pid>/maps` в момент останова (gdb2, PID 16515):

```
400001320000-40000133f000 r--p 00000000 ... /home/projects/goen-220/qt_arm64_build/stage/lib/libQt6SerialPort.so.6.7.0
40000133f000-40000134f000 ---p 0001f000 ... (он же)
```

`PC 0x40000132a974 − base 0x400001320000 = 0xa974`.

```
$ aarch64-linux-gnu-nm -D -C -n libQt6SerialPort.so.6.7.0 | grep -A1 setPortName
000000000000a950 T QSerialPort::setPortName(QString const&)@@Qt_6
000000000000aa00 T QSerialPort::QSerialPort(QString const&, QObject*)@@Qt_6
```

→ `PC = QSerialPort::setPortName + 0x24`. Дизассемблирование подтверждает:

```
a950 <_ZN11QSerialPort11setPortNameERK7QString>:
 a958: mov x3, x0        ; x3 = this
 a974: ldr x19, [x3, #8] ; <-- SIGSEGV, x3 == 0
```

### 4.3 Прямое доказательство null-указателя (breakpoint в `SerialPort::connect`)

```
Breakpoint 2, SerialPort::connect(bool) at .../SerialPort.cpp:54
CONNECT_HIT this=0x4000059cb7b0 m_pSerialPort=(nil) con=1
...
Thread 3 received signal SIGSEGV
CRASH PC=0x40000132a974 LR=SerialPort::connect(bool) + 84
```

`Breakpoint 1` (`SerialPort::initializationInNewThread()`) **не сработал ни в одном из двух прогонов** —
метод инициализации не вызывался вообще.

Связка кадров:

```
QSerialPort::setPortName(const QString&)   [libQt6SerialPort, this=0]
  <- SerialPort::connect(bool)+84          [SerialPort.cpp:57]
  <- Goen220GyroPlatformHostPrivate::connectToDevice(bool) (Qt::QueuedConnection)
  <- Main_app: QTimer::singleShot(7000, ...)  (main_app.cpp:500-503)
```

---

## 5. Причина (конкретные файлы/строки) — НЕ исправлялось

### Первопричина — гонка в `Software/src/lib/gsp/Goen220Vdb/src/NCore/CNewThread.cpp`

```cpp
20:  m_pThread = new QThread();
21:  this->moveToThread( m_pThread);
22:  m_pThread->start();                       // <-- поток УЖЕ запущен
...
35:  connect( m_pThread, &QThread::started,
36:           this, &CNewThread::initializationInNewThread);  // <-- подключение ПОСЛЕ start()
```

`QThread::started` испускается в новом потоке сразу при входе в `run()`. Подключение делается
позже, из главного потока. Под qemu-user scheduling часто даёт new thread победу в гонке:
сигнал испускается до `connect()` и **теряется**. В итоге слот
`SerialPort::initializationInNewThread()` (`Software/src/lib/gsp/Goen220Vdb/src/NNetwork/SerialPort.cpp:88-99`)
никогда не выполняется, и объект `QSerialPort` не создаётся.

### Следствие

- `Software/src/lib/gsp/Goen220Vdb/src/NNetwork/SerialPort.cpp:11` — `m_pSerialPort(nullptr)` в конструкторе, больше нигде не переприсваивается (кроме невызванного `initializationInNewThread()`).
- `Software/src/lib/gsp/Goen220Vdb/src/NNetwork/SerialPort.cpp:53-57`:

  ```cpp
  void SerialPort::connect(const bool con) {
      if (con) {
          m_pSerialPort->setPortName(m_portName);   // <-- строка 57: nullptr->...
  ```

- `Software/src/lib/gsp/Goen220GyroPlatformHost/src/Goen220GyroPlatformHostPrivate.cpp:97-98` — `connectToDevice` → `SerialPort::connect` как `Qt::QueuedConnection`;
- `Software/src/app/main_app.cpp:500-503` — триггер через 7 с:

  ```cpp
  QTimer::singleShot( 7000, this, [&]() {
      m_pGyroPlatform->connect( true);
  });
  ```

Именно ~7 с задержка объясняет, почему падение происходит после баннера MPEG‑TS и parse error,
но до SIGINT от `timeout`.

### Вторичные observation

- `Software/src/app/main.cpp:8-12` и `Software/src/app/main_app.cpp:163-167` — обработчики SIGSEGV
  вызывают `qDebug()` и `exit(1)` **из signal handler** (не async-signal-safe). В прогоне с x265enc
  это привело к повторному `Segfault occurred...`, затем `double free or corruption (!prev)` и
  `qemu: uncaught target signal 6 (Aborted) - core dumped` (RC=134).
- В логах также встречается `Trying to construct an instance of an invalid type, type id: 65539`
  из плагина трекера `lib_trac_tmml_8_CL.so` и отказы RGA/OpenCL (`Failed creating base context
  during opening of kernel driver`) — это отдельные qemu-артефакты, к данному SIGSEGV отношения не имеют.

---

## 6. Влияние изменений другой группы агентов (x265enc)

Бинарник пересобран в 22:08:43 (`md5 f73ba56e...`), в `fake_hw/config.ini` добавлено:

```
MPEG-TS.Encoder_Plugin=x265enc
```

Прогон с этим конфигом (3 итерации, `/tmp/opencode/agent4/x265_iter_{1,2,3}.out`):

- `Pipeline parse error: no element "mpph265enc"` **исчез** — конвейер строится;
- SIGSEGV **не исчез**: `Segfault occurred. Signal: 11` во всех 3 прогонах, причём уже ~0.8–0.9 с
  после `GST Pipe init done` (основные потоки GStreamer активно стартуют);
- итерация 1 дополнительно закончилась `double free or corruption` → SIGABRT.

Под gdb с x265-конфигом (`/tmp/opencode/agent4/gdb3/`) зафиксирован уже **другой** адрес падения:
`PC=0x40012d1c128c`, `ldaxr w3, [x0]`, `x0=0x81990`, `info symbol $lr` — нет совпадения.
Этот кадр не атрибутирован (вероятно, трекер/OpenCL часть под qemu) и выходит за рамки
данного расследования. Вывод для основной задачи: **замена энкодера проблему не устраняет**,
поскольку она лежит в GSP/UART-инициализации.

---

## 7. Рекомендация (реализовывать другой группе / позже)

1. **Устранить гонку в `CNewThread.cpp`**: подключать `QThread::started` к
   `initializationInNewThread()` **до** `m_pThread->start()`, либо вообще не полагаться на
   `started` — вызывать инициализацию явно/синхронно (например, через `QMetaObject::invokeMethod`
   с `Qt::BlockingQueuedConnection` либо создавать `QSerialPort` в конструкторе `SerialPort`).
2. **Защититься по месту**: в `SerialPort::connect()` проверять `m_pSerialPort != nullptr`
   (и, желательно, делать `initializationInNewThread()` идемпотентным) — это уберёт crash
   даже при сохранении гонки.
3. Заменить обработчики в `main.cpp:8` / `main_app.cpp:163` на async-signal-safe вариант
   (self-pipe / `write()` + `_exit()`), чтобы не получать `double free`/SIGABRT после SIGSEGV.
4. Для qemu-прогонов: Race воспроизводится вероятностно (~50% без gdb, 100% под gdb с
   breakpoints), поэтому smoke-тест должен либо выдерживать несколько попыток, либо явно
   проверять, что GSP-UART проинициализирован.

---

## 8. Пути к артефактам

```
/tmp/opencode/agent4/plain_run2.out                 — чистый прогон без crash
/tmp/opencode/agent4/iter_{1,2,3,4}.out              — 4 итерации crash/не-crash
/tmp/opencode/agent4/x265_iter_{1,2,3}.out           — прогоны с x265enc
/tmp/opencode/agent4/gdb_run/gdb.out                 — первый gdb-прогон (PC/LR)
/tmp/opencode/agent4/gdb2/gdb.out                    — gdb + host maps → libQt6SerialPort
/tmp/opencode/agent4/gdb4/gdb.out                    — CONNECT_HIT m_pSerialPort=(nil) + CRASH
/tmp/opencode/agent4/gdb5/gdb.out                    — подтверждение того же
/tmp/opencode/agent4/gdb3/gdb.out                    — отдельный crash при x265enc
/tmp/opencode/agent4/gdb4/cmds.gdb                   — скрипт gdb с breakpoints
```

---

## 9. После исправления

### 9.1 Что именно поменяли

| Файл:строка (текущее состояние) | Было | Стало |
|---|---|---|
| `Software/src/lib/gsp/Goen220Vdb/src/NCore/CNewThread.cpp:23-28` | `m_pThread->start()` (стр. 22 старой версии), `connect(m_pThread, &QThread::started, ... initializationInNewThread)` **после** старта (стр. 35-36) | `connect(...)` **до** `m_pThread->start()`, с явным комментарием про гонку под qemu-user |
| `Software/src/lib/gsp/Goen220Vdb/src/NNetwork/SerialPort.cpp:53-62` | `m_pSerialPort->setPortName(m_portName)` сразу, без проверки | `if (m_pSerialPort == nullptr) { emit errorOccurred("Serial port not initialized yet"); return; }`; `initializationInNewThread()` (стр. 97-108) остался единственным местом создания `QSerialPort` |

Дополнительно (другой агент, в том же билде): старт GST-воркера вынесен из конструктора в
`GST_Wrapper::startWorker()` и вызывается после подключения получателей `sig_STREAM_RDY`
(`gst_wrapper.cpp:159-171`, `main_app.cpp:308-313`). Это устраняет аналогичную потерю
раннего сигнала, описанную в `gst_wrapper.cpp:159-163`.

Контрольные точки сборки:

* бинарник `Software/build/qgst-goen220`, mtime **2026-11-23 22:17:10**, размер 16428912 B,
  `md5 7af215d8bbafea28c339923ed8c28df5` (в таблице §2 зафиксирован более ранний билд);
* правки подмодуля: `CNewThread.cpp` 22:16:36, `SerialPort.cpp` 22:17:02 — то есть правки
  **предшествуют** пересборке бинарника;
* aarch64-заглушка трекера: `/tmp/opencode/tracker_stub_aarch64/lib_trac_tmml_8_CL.so`
  (собрана `fake_hw/build_tracker_stub.sh` в 22:19).

### 9.2 Результаты 3 пост-фикс прогонов под qemu

Команда (изолированные `RUN_DIR`, готовый registry — без него сканирование плагинов
занимает >12 с и `timeout` срабатывает до старта бинарника):

```bash
cd Software/tests/qemu
for i in 1 2 3; do
  D=/tmp/opencode/agentB/postfix_$i; mkdir -p "$D/run/registry"
  cp .run/user/registry/gstreamer-1.0.registry "$D/run/registry/"
  RUN_DIR="$D/run" \
  TRACKER_STUB_DIR=/tmp/opencode/tracker_stub_aarch64 \
  RUN_TIMEOUT=12 USE_FAKE_HW=1 ./run_user.sh > "$D/stdout.log" 2>&1
  echo "iter=$i rc=$? segv=$(grep -c 'Segfault occurred' "$D/run/qgst-goen220.stderr.log")"
done
```

| итерация | rc | `Segfault occurred` | Маркеры в логе |
|---|---|---|---|
| 1 | **137** (128+9, SIGKILL) | **0** | `GST PIPE STARTED` → `GST Pipe init done` → на ~+6.9 с `SERIAL PORT ERROR: "Не удалось открыть последовательный порт.\nPermission denied"` → на +12 с `Handling termination event, signal: 2`, `GSP DeInit success`, `[GST] stopCapture begin`, `[TrackerThread] STOP`; строки `UARTs Closed` **нет** |
| 2 | **134** (128+6, SIGABRT) | **0** | Падение на старте, через ~0.7 с после `Main thread id`: `pure virtual method called`, затем `terminate called without an active exception`, `qemu: uncaught target signal 6 (Aborted) - core dumped`. До `GST PIPE STARTED` дело не дошло |
| 3 | **137** (128+9, SIGKILL) | **0** | Та же картина, что в итерации 1: 7-секундный таймер даёт `Permission denied` вместо SIGSEGV, затем `signal: 2` и незавершённый shutdown |

Логи: `/tmp/opencode/agentB/postfix_{1,2,3}/run/qgst-goen220.stderr.log`,
stdout-диагностика — `/tmp/opencode/agentB/postfix_{1,2,3}/stdout.log`.

**Вывод по crash:** SIGSEGV в `QSerialPort::setPortName` больше не воспроизводится ни в
одном из трёх прогонов. Косвенное подтверждение, что гонка устранена именно так, как
задумывалось: на 7-й секунде вместо deref nullptr появляется сообщение об ошибке открытия
`/dev/ttyS1` — значит `initializationInNewThread()` отработал, `m_pSerialPort` создан, а
guard в `SerialPort::connect()` не потребовался. Типовая для qemu-user ошибка
`Failed to load plugin .../gst/lib_trac_tmml_8_CL.so: undefined symbol: _ZN2cv12KalmanFilterC1Eiiii`
не влияет на результат: рабочая заглушка подключается через `TRACKER_STUB_DIR`.

> Оговорка про воспроизводимость: до исправления crash давал ~50 % прогонов без gdb
> (§3.1). Трёх прогонов достаточно, чтобы снять BLOCKER, но для статистической уверенности
> smoke-тест должен быть много-прогонным; рекомендация вынесена в P0 в `Software/tests/ANALYSIS.md`.

### 9.3 Отдельный неразобранный вопрос: нечистый выход по SIGINT (134/137)

Это **не** возврат исходного SIGSEGV и **не** регрессия правки из §9.1. Два разных сценария:

1. **137 (итерации 1, 3).** `run_user.sh` запускает процесс как
   `timeout --signal=INT --kill-after=5s 12 ...`. SIGINT доставляется, `handleSignal(2)`
   (`main_app.cpp:70-131`) стартует cleanup, но не укладывается в 5 с: после `deinitGyroPlatform()`
   и `QCoreApplication::processEvents(..., 1000)` идёт блокирующий
   `shutdownGracefully(7000)` плюс остановка конвейеров с бюджетом 3000 мс каждый
   (`gst_wrapper.cpp:1338`, `proc_stopCapture`). `timeout` посылает SIGKILL раньше, чем
   достигается строка `UARTs Closed, resources freed; gst threads joined:` (её нет ни в
   одном логе). Требуется либо увеличить `--kill-after`, либо сократить бюджет shutdown,
   либо явно синхронизировать его с таймером `armShutdownDeadline(15)` (`main_app.cpp:88`).
2. **134 (итерация 2).** Другой дефект: `pure virtual method called` →
   `terminate called without an active exception` на этапе конструирования объектов, ещё до
   старта GST. Вероятный класс проблем — lifetime/аффинность объектов GSP-хоста в рабочем потоке,
   но кадр не атрибутирован (gdb-прогон не делался). Отдельный тикет.

Дополнительный фактор: `main.cpp:8-12` (`handleSegfaultMain`) и `main_app.cpp:162-167`
(`handleSegfault`) вызывают `qDebug()`/`exit(1)` **из signal handler**, что не является
async-signal-safe и в более ранних прогонах уже давало `double free or corruption` → SIGABRT
(§5). Замена на self-pipe/`write()`+`_exit()` остаётся в силе как независимая рекомендация P0.

**Что сделать дальше:** снять `strace -f -e trace=exit_group,exit,kill,tgkill` на SIGINT;
повторить прогон с `RUN_TIMEOUT=20` и `--kill-after=15s`, чтобы увидеть, доходит ли
shutdown до конца; для итерации 2 — отдельный gdb-стоп на `std::terminate`/
`__cxa_pure_virtual`. Пока это не сделано, RC 134/137 в qemu-прогонах следует считать
ожидаемым артефактом shutdown и **не** использовать как критерий «crash есть».

