# BOARD RUN — Фаза 4 (РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ)

**Метка: РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ.** Всё ниже получено с `192.168.1.95` в этот
запуск. Синтетика из `test_preflight.py` / `PREFLIGHT.md` — это **другая** метка
(«СИНТЕТИКА, НЕ ДАННЫЕ ПЛАТЫ») и в этой таблице не используется.

## 0. Хронология и безопасность

| Пункт | Значение |
|---|---|
| Хост, запуск | 2026-11-26 ~18:23–18:26 (локальное время хоста) |
| Плата, запуск | 2026-10-05 10:33–10:40 (часы платы отстают от хоста) |
| SSH / sudo | `ssh -o BatchMode=yes khadas@192.168.1.95` — OK; `sudo -n true` — SUDO_OK |
| Сервисы ДО | `qgst-goen220.service` = **inactive**, `isp-goen220.service` = **active** (не трогался) |
| Сервисы ПОСЛЕ | `qgst-goen220.service` = **active**, `isp-goen220.service` = **active** |
| Autotune ПОСЛЕ | `[AUTOTUNE] stopped` в 10:35:37; повторных START не было |

### Бэкапы на плате (сделаны ДО деплоя)

Каталог `/home/khadas/qt_projects/qgst-goen220/`:

- `qgst-goen220.bak_20261005_103343` (17 883 704 байт, sha256
  `4917e42ff7170f12bee60dd8eb0d2547647c8cbba1655e6fbbb0693586f78413`)
- `config.ini.bak_20261005_103343` (6381 байт)

`config.ini` не изменялся. `isp-goen220.service` не останавливался.

### Деплой

- Хост `Software/build/qgst-goen220`, sha256
  `4e250f3ae4c43d0dc8f00fbd2da2d6a1d01b18f65ca20b1c0a9a63fc904310cc` (коммит `982dc30`).
- `scp` на плату + `chmod +x`; sha256 на плате после деплоя =
  `4e250f3ae4c43d0dc8f00fbd2da2d6a1d01b18f65ca20b1c0a9a63fc904310cc` — **совпал**.
- Повторная проверка в конце запуска — тот же хеш.

### Drop-in трассировки

`/etc/systemd/system/qgst-goen220.service.d/trace.conf`:

```ini
[Service]
Environment="GOEN_TRACE_PATH=1"
```

`sudo systemctl daemon-reload` выполнен. Основной unit НЕ правился. Причина:
в unit `EnvironmentFile=` закомментирован, а
`ExecStartPre=/bin/bash -c 'source …/env_qgst.sh'` запускает **отдельный**
процесс bash; переменные, объявленные через `source` внутри него, не
наследуются основным процессом `ExecStart`. Drop-in — единственный корректный
способ передать env в сам демон.

### Сеть/команды

- `ss -lntup | grep 5251`: `udp 0.0.0.0:52516`, `tcp LISTEN 0.0.0.0:52517`.
- `Network.IP_Telemetry=192.168.1.74` из `config.ini` (совпадает с адресом хоста);
  `Network.UDP_Port_Edge2=52515`, `Network.UDP_Port_HostPC=52516`,
  `Network.CtrlAutoCalibPort=52517`.
- `STAB_EN` (`CODE=0x0021`, `PAYLOAD[0]=0x01`, TCP 52517) отправлен; в логе:
  `STAB EN: "STAB_ON"`.
- Autotune: `0x3A` START в 10:35:22, `0x3B` STOP в 10:35:37 (принудительно,
  `finally`); длительность 15 с; после STOP снято ещё ~10 с трассировки.
- Дополнительный мягкий замер скорости: `0xA7 SET_SPEED_DEG` `Z=+2 °/с` 0.8 с
  → `Z=0` → `Z=−2 °/с` 0.8 с → `Z=0` (финальный zero в `finally`).
  В логе подтверждены все 5 кадров, включая финальный `Z: 0 X: 0`.

## 1. Подтверждение CONTROL_SPEED и декод по байту 5

Строка из реального лога:

```
2026-10-05 10:34:35.750 [INFO] [PATH] CALC create CONTROL_SPEED(0x03) yaw=0.627131 pitch=-0.307684 wire=aa 00 00 00 00 03 01 08 00 b0 8b 20 3f d2 88 9d be d3
2026-10-05 10:34:35.750 [INFO] [PATH] UART TX source=FAST func=0x3(CONTROL_SPEED) 18 bytes: aa 00 00 00 00 03 01 08 00 b0 8b 20 3f d2 88 9d be d3
```

**Подтверждено.** Байт 5 кадра = `0x03` (`dst.function`); `DeviceCommunicator.cpp:30-33`
читает именно байт 5, байт 4 — `src.dev = 0x00`. Если бы декод шёл по байту 4,
кадр выглядел бы как `func=0x0(VERSION)` и был бы потерян — этого нет.

## 2. Файлы логов

- `/tmp/opencode/board_logs/qgst_20261005_stab.log` — 2670 строк, ~41 с стабилизации.
- `/tmp/opencode/board_logs/qgst_20261005_full.log` — 10 569 строк, полный journal с момента старта.
- `/tmp/opencode/board_logs/qgst_20261005_full_normalized.log` — копия с удалённым
  syslog-префиксом journald (`Oct 05 10:35:… khadas qgst-goen220[pid]:`);
  текст сообщения и все маркеры НЕ изменены. Это сделано потому, что
  `identify.py::TS_RE` требует timestamp в начале строки, а journald его добавляет.
- `/tmp/opencode/board_logs/qgst_20261005_full_normalized_uart.log` — та же копия,
  где `UART TX source=… func=0x5(STATUS)` заменено на `UART TX func=0x5(STATUS)`
  (эмуляция предлагаемой правки парсера; `identify.py` НЕ правился).
- `/tmp/opencode/board_logs/model_20261005.json`,
  `/tmp/opencode/board_logs/model_20261005_uart.json`.
- `/tmp/opencode/board_logs/speed_step_telemetry.jsonl` — 320 отсчётов телеметрии
  угла (25 Гц) во время мягкого speed-step.

## 3. Вывод `identify.py` на РЕАЛЬНОМ логе

Команда ( normalization journald — только удаление префикса, без правки парсера):

```bash
python3 Software/tests/platform_id/identify.py \
  --log /tmp/opencode/board_logs/qgst_20261005_full_normalized.log \
  --out /tmp/opencode/board_logs/model_20261005.json
```

Ключевой вывод (`historical=false`, `source: board measurement 2026-10-05`):

```
dtS                0.02         valid=True  n=749
delayTicks         null         valid=False n=0   fewer than 6 usable command edges
rateTauS           null         valid=False n=0   no speed response fit reached R^2>=0.60
resonanceWn        null         valid=False n=0   no post-step window had >=3 zero crossings + log decrement
resonanceZeta      null         valid=False n=0   (то же)
biasYawDegS        null         valid=False n=0   fewer than 3 stationary Hold windows
biasPitchDegS      null         valid=False n=0   (то же)
angleQuantDeg      0.00067      valid=True  n=428
dir                null         valid=False n=0   no response sign samples
cmdLimitDegS       null         valid=False (по замыслу: нет безопасного насыщения)
crossCoupling      null         valid=False (по замыслу)
status*            null         valid=False (формат UART TX source=... не парсится)
```

Повтор на копии с нормализованными строками STATUS:

```
statusPollMs       16.0  ms  valid=True n=4968
statusReplyMs      16.0  ms  valid=True n=626
statusReplyP95Ms   60.0  ms  valid=True n=626
statusGapP95Ms     22.0  ms  valid=True n=4968
statusGapMaxMs     49.0  ms  valid=True n=4968
statusReplyCount   626       valid=True n=626
angleQuantDeg      0.00067 deg valid=True n=428
```

`dtS`, `angleQuantDeg` и все `status*` — **реальные измерения платы**.
`delay/tau/resonance/zeta/bias/dir` — **НЕИЗМЕРЕНО** в этом запуске: autotune
работает замкнутым контуром с малыми командами (|cmd yaw| ≤ 2.73 °/с при
пороге `find_edges` `|Δcmd|>5 °/с` и `|cmd|≥8 °/с`), Hold-окон с
угловой скоростью <0.01 °/с нет (платформа постоянно дрейфует),
STATUS-поля в исходном логе не парсятся из-за `source=`.

### Диагностика (НЕ валидные поля модели)

- relaxed-Hold (`hold_rate=0.30`, `identify.py` помечает как diagnostic only):
  yaw `+0.5452725 °/с`, pitch `−0.307684 °/с`. В конфиге платы
  `biasYaw=+0.627131`, `biasPitch=−0.307684`; pitch совпал, yaw — нет.
  **Не копировать в модель.**
- Differenced cross-correlation cmd↔speed: `lag=24 тика (480 мс)`,
  `signedR=0.204`, `absR=0.071`. Замкнутый контур, поэтому это только
  диагностика, не задержка commanded→actual.
- Максимальный пошаговый приростwire-команды в реальном логе:
  `|Δcmd| = 0.06 °/с за 20 мс` (= 3 °/с²); типично 0.03 °/с за такт.
  Следует из дискретности выхода ПИД, **а не из насыщения slew-лимита**:
  предел 30 °/с (0.6 °/такт) ни разу не достигнут.

## 4. Таблица констант: было (подогнано) → измерено → предложение

| Константа | Было в `gsp_plant_sim.h` / `sim_core.js` | Измерено на плате (источник) | Предлагаемое значение |
|---|---|---|---|
| control dt | 20 мс | **20 мс** (`dtS=0.02`, 749 интервалов, valid) | 20 мс (подтверждено) |
| delayTicks / delayMs | 5 / 100 мс | **НЕИЗМЕРЕНО** (нет step-фронтов ≥8 °/с) | измерить |
| rateTauS / tauMs | 0.06 с / 60 мс | **НЕИЗМЕРЕНО** | измерить |
| resonanceWn / resHz | 25 рад/с / 4 Гц | **НЕИЗМЕРЕНО** | измерить |
| zeta | 0.30 | **НЕИЗМЕРЕНО** | измерить |
| biasYawDegS | +0.627131 °/с (конфиг платы совпадает) | диагностика +0.5453 °/с (valid=false) | измерить в Hold |
| biasPitchDegS | −0.307684 °/с | диагностика −0.307684 °/с (valid=false); совпадает с конфигом | измерить в Hold |
| angleQuantDeg | 0.0013° | **0.00067°** (`angleQuantDeg`, valid=true, 428 diff) | **0.00067** |
| cmdLimitDegS | 30 °/с | НЕИЗМЕРЕНО (насыщение не возбуждалось) | измерить отдельно |
| statusPollMs | 16 мс | **16 мс** (после нормализации STATUS; valid=true) | 16 мс |
| statusReplyMs / p95 | 4.9 мс / — | **16 / 60 мс** (valid=true; reply limited by 50 Hz трассой) | 16 / 60 мс |
| statusGapP95 / max | — | **22 / 49 мс** | 22 / 49 мс |
| dir | +1 | НЕИЗМЕРЕНО (нет фронтов) | измерить |
| **реальное ускорение привода** | `slewDegS=30` → 30 °/с² в модели; `accelDegS2=200` в `theoreticalMin()` | **НЕИЗМЕРЕНО** (см. §6) | измерить |

Точные строки для будущей правки (Я НЕ правил эти файлы):
`Software/tests/gsp_plant_sim.h`: 49–58 (`kCommandDelayTicks`, `kCommandDelayS`,
`kResonanceHz`, `kResonanceWn`, `kResonanceZeta`, `kRateTauS`, `kBiasYawDegS`,
`kBiasPitchDegS`, `kAngleQuantDeg`, `kCmdLimitDegS`);
`Software/tests/visualization/sim_core.js`: 43–49 (`DEFAULTS.delayMs/tauMs/resHz/
zeta/biasYaw/biasPitch/quantDeg`), 75 (`accelDegS2`), 144–156 (`PLATFORMS`.
`delayMs`, `statusReplyMs`, `loopJitterMs` — `theoreticalMin()` берёт `delayMs`
отсюда, а не из `cfg`).

## 5. `[PLANT]` / `[METRIC]` в проде

`[PLANT] SUMMARY reason=stopped n=750 dropped=0 span=…14979 ms cmdYaw=[-2.733,2.427]
cmdPitch=[-0.308,-0.308] actualYaw=[-11.576,3.251] actualPitch=[-7.051,-5.464]
edges=0 auto=750`. Напечатано 25 строк `[PLANT]` (stride 32, лимит 256).

`[METRIC]` за autotune (6 строк), проде:

| step | axis | settle | cross | IAE | over | TV | peak | cmdFlip |
|---|---|---|---|---|---|---|---|---|
| 0 | YAW | 2560 мс | 0/0 | 6.214/0.237 | 0.00 | 5.10 | 2.25 | 1 |
| 1 | YAW | −1 мс | 0/0 | 29.638/0.000 | 0.00 | 5.10 | 3.00 | 1 |
| 2 | YAW | −1 мс | 0/0 | 16.267/0.000 | 0.00 | 5.10 | 1.80 | 1 |
| 3 | YAW | 3140 мс | 0/0 | 14.028/0.046 | 0.21 | 5.10 | 3.36 | 0 |
| 4 | YAW | −1 мс | 0/0 | 14.130/0.000 | 0.00 | 1.95 | 1.59 | 0 |

Сравнение с host/QEMU-ожиданиями: `cmdFlip≤2` — **выполнено** (0–1),
`TV≤80 °/с` — **выполнено** (1.95–5.10 °/с). Расхождение честно: реальные
`settle` 2560/3140 мс и `-1 мс` (sentinel) сильно отличаются от настроечных
«1420 мс» host-модели; пересчёт R22 по этим данным НЕ делался.

## 6. Главный вопрос: реальное ускорение привода

**Из текущего лога честно получить нельзя.** В `[PLANT]`, `[PATH]` и `[METRIC]`
нет поля `accel`/`slew`; `slewDegS=30` — свойство host-модели, `accelDegS2=200` —
только аргумент формулы. В проде wire-команда менялась максимум на 0.06 °/с за
такт (3 °/с²), то есть slew-лимит не насыщался; по этим данным нельзя судить о
пределе ускорения привода.

Мягкий speed-step (`±2 °/с`, 25 Гц телеметрия, возврат в 0) показал отклик:
средняя скорость угла `+0.75 °/с` при команде `+2`, `−0.49 °/с` при `−2`,
с заметным последействием после обнуления. Это подтверждает наличие инерции/лага,
но **не даёт числа ускорения**: контур стабилизации активен, амплитуда мала,
сигнал зашумлён квантованием угла. Число `a = Δv/Δt` из этих данных было бы
оценкой замкнутого контура, а не ускорения привода.

Минимальный корректный замер (требует отдельного разрешённого сценария):
снять стабилизацию, подать ступень `CONTROL_SPEED` (0x03) на ±(5…10) °/с на
0.4–0.6 с с возвратом в 0, писать **угол из STATUS/телеметрии на 50–100 Гц**
и взять наклон `v(t)` на первом линейном участке; дополнительно записать сами
посылаемые команды, чтобы убедиться, что рамп ограничен именно приводом, а не ПИД.

## 7. Что НЕ удалось / чего нет в логе

1. `identify.py` не парсит `delay/tau/resonance/zeta/bias/dir` на этом логе
   (см. §3). Парсер НЕ правился; предложенная правка текстом:
   `RE_UART_TX_STATUS = re.compile(r"\[PATH\] UART TX .*?func=0x5\(STATUS\)")`.
2. Journald добавляет syslog-префикс перед timestamp — `TS_RE` не срабатывает.
   Для идентификации использована нормализованная копия лога; production не трогался.
3. Нет ни одного безопасного насыщения `cmdLimit`, нет параметра `slew`/`accel`.
4. Нет чистых Hold-окон (платформа дрейфует), поэтому bias isValid=false.
5. `run_all.sh` НЕ запускался; `identify.py`, `gsp_plant_sim.h`, `sim_core.js`,
   GUI, unit/integration, фикстуры и production НЕ изменялись. Коммита НЕ было.

## 8. Хвост реального лога (последние строки journald)

```
Oct 05 10:39:59 Khadas qgst-goen220[53672]: 2026-10-05 10:39:59.691 [INFO] [PATH] UART TX source=SM func=0x5(STATUS) 10 bytes: aa 01 80 00 00 05 01 00 00 15
Oct 05 10:39:59 Khadas qgst-goen220[53672]: 2026-10-05 10:39:59.699 [DEBUG] [GSP] angle raw X= 38.7797 Z= 9.74829 offset X= 0 Z= 0 -> corrected X= 38.7797 Z= 9.74829 (void Network::procGspMotorAngle(float, float))
Oct 05 10:39:59 Khadas qgst-goen220[53672]: 2026-10-05 10:39:59.699 [DEBUG] [TEL] angle in z= 38.7797 y= 9.74829 -> out z= 38.7797 y= 9.74829 mode= signed (void Telemetry::procGspMotorAngle(float, float))
Oct 05 10:39:59 Khadas qgst-goen220[53672]: 2026-10-05 10:39:59.707 [INFO] [PATH] UART TX source=SM func=0x5(STATUS) 10 bytes: aa 01 80 00 00 05 01 00 00 15
```

---

# РАУНД 2 — РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ (продолжение)

**Метка: РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ.** Ниже — не синтетика. Синтетика из
`test_preflight.py` по-прежнему помечена отдельно и в этой таблице не участвует.

## R2.1 Исправления `identify.py` (только формат)

Изменены ТОЛЬКО подтверждённые расхождения, логика оценок и пороги валидности
не тронуты:

| Строка | Было | Стало |
|---|---|---|
| `RE_UART_TX_STATUS` (~68) | `re.compile(r"\[PATH\] UART TX func=0x5\(STATUS\)")` | `re.compile(r"\[PATH\] UART TX .*?func=0x5\(STATUS\)")` — принимает `source=FAST` и `source=SM` |
| новые `SYSLOG_PREFIX_RE`, `TS_RE_ANY` + `parse_log()` (~190) | `TS_RE.match(line)` | авто-детект префикса `Oct 05 10:35:22 Khadas qgst-goen220[pid]: `; timestamp берётся сразу после префикса, **текст сообщения и маркеры не изменяются**; несовпадение префикса → строка не подменяется |
| новая `estimate_metrics()` + поля в `build_model()` | `[METRIC]` только собирался в `metrics` | новые поля `metricCmdFlip` (count) и `metricTvDegS` (deg/s), median по строкам, с собственными `validity`/`n`; существующие ключи не изменены |
| `print_report()`, docstring/`--help` | — | новые поля добавлены в отчёт; режим journald описан в docstring |

### VERIFY (RAW journal-лог, без `_normalized*` копий)

```bash
python3 -m py_compile Software/tests/platform_id/identify.py
python3 Software/tests/platform_id/test_preflight.py   # FAIL=0
python3 Software/tests/platform_id/identify.py \
  --log /tmp/opencode/board_logs/qgst_20261005_full.log \
  --out /tmp/opencode/board_logs/model_round2.json
```

Ключевой вывод на **сыром** логе:

```
dtS               0.02   valid=True  n=749
angleQuantDeg     0.00067 valid=True n=428
statusPollMs      16.0   valid=True  n=4968
statusReplyMs     16.0   valid=True  n=626
statusReplyP95Ms  60.0   valid=True  n=626
statusGapP95Ms    22.0   valid=True  n=4968
statusGapMaxMs    49.0   valid=True  n=4968
statusReplyCount  626    valid=True  n=626
metricCmdFlip     1      valid=True  n=5
metricTvDegS      5.1    valid=True  n=5  deg/s
```

`test_preflight.py`: `FAIL=0`; проверка `format-drift(UART TX)` заменена на
`format-compat(UART TX)` и теперь честно `PASS` — парсер принимает оба формата.
Предупреждение: `identify.py` пишет `source="board measurement …"` даже для
синтетики; метка в выводе теста — единственный надёжный признак происхождения.

## R2.2 Попытка измерить реальное ускорение привода

### Что делалось

1. Зафиксирован угол до опыта, STAB_EN подтверждён как ON (`10:50:35 STAB EN: "STAB_ON"`).
2. Снята стабилизация (`0x21`, `PAYLOAD[0]=0`): `10:45:59 STAB EN: "STAB_OFF"`.
3. Проведена попытка прямого UART-ввода на `/dev/ttyS1` при остановленном
   `qgst-goen220`. Ответы на STATUS-запрос были не-VDB-кадрами (11 байт без
   валидного `0xAA`/VdbHeader), поэтому **недостоверные кадры не подавались**;
   сервисы были немедленно восстановлены. Прямой CONTROL_SPEED через UART НЕ выполнялся.
4. Вместо этого через штатный `0xA7 SET_SPEED_DEG` подавались sustained
   wire-ступени при STAB_EN ON: `pitch` −0.308 → +9.569 °/с и → −10.185 °/с,
   затем `yaw` 0.627 → +10.101 и → −8.847 °/с. Длительность 0.4 с на ступень,
   амплитуда ≤10 °/с, между ступенями 1 с нуля, в `finally` — нулевая скорость.
5. Логи: `/tmp/opencode/board_logs/accel_step.jsonl` (242 angle + 169 cmd),
   `accel_step2.jsonl` (303 + 216), `accel_step3.jsonl` (655 + 489),
   `accel_yaw.jsonl` (655 + 489), `accel_yaw2.jsonl` (655 + 489),
   `accel_step_journal.txt`, `angle_before_round2.txt`.
   Угол писался из UDP-телеметрии ~62 Гц (смещения 111/115 байт), команды —
   из journald (`CALC create CONTROL_SPEED`).

### Проверка «привод, а не ПИД»

В journald во время ступени зафиксирован **скачок самой wire-команды**, а не её
рамп: `10:52:56.137 pitch=-0.307684` → `10:52:56.158 pitch=9.56931`, далее
60 кадров подряд с `pitch=9.56931` каждые 20 мс. Значит host-лимитер/ПИД не
формировал рамп; насыщение/инерция находятся внутри ГСП. Стабилизация при этом
оставалась ON, ноwire-команда принудительно перезаписывалась каждый такт.

### Число `a_real`

**Честный результат: надёжное число НЕ получено.** По телеметрии ~62 Гц вышло:

- pitch `+9.57 °/с`: первые точки `v(t)` ≈ −0.6, −1.6, −3.2, −5.0 °/с за
  ~0.05 с; оценки по первым 0.05–0.25 с дают `a ≈ 50…90 °/с²`;
- pitch `−10.18 °/с`: `a ≈ +49 °/с²` (квадратичный fit), plateau `v ≈ ±10 °/с`;
- yaw `+10.1 °/с`: разброс оценок 50…90 °/с², но телеметрия содержит
  «залипшие» и скачкообразные отсчёты угла (25–30 выбросов на 650 отсчётов),
  что делает оценку неустойчивой.

Поэтому `a_real` **не объявляется измеренной константой**. Можно уверенно
сказать только: реальный рампicomанды **порядка десятков °/с², а не 200 °/с²**;
 число 30 °/с² из `sim_core.js` ближе к наблюдаемому порядку, чем 200. Для
честного числа нужен чистый 100+ Гц лог угла именно из STATUS-ответов ГСП
(сейчас journald печатает только TX-запросы, не RX-полезную нагрузку).

### Прочие константы из step-логов (через `identify.py` БЕЗ ослабления порогов)

Реальные telemetry/commands были переформатированы в грамматику `identify.py`
(без выдумывания значений): `real_step3_for_identify.log`,
`real_yaw2_for_identify.log`, `real_yaw2_filtered_for_identify.log`.

| Поле | valid | n | Значение / причина |
|---|---|---|---|
| `dtS` | true | 511–523 | 0.02 с |
| `angleQuantDeg` | true | 479–502 | 0.000672–0.000672° |
| `resonanceWn` (pitch) | true | 2 | 130.9 рад/с (~20.8 Гц) |
| `resonanceZeta` (pitch) | true | 2 | 0.051 |
| `delayTicks`, `rateTauS`, `dir`, `bias*` | false | 0 | `find_edges` находит 6 фронтов, но знак отклика по pitch инвертирован; по yaw — edge не проходит из-за выбросов угла; Hold-окон с <0.01 °/с нет |
| `cmdLimitDegS`, `crossCoupling` | false | 0 | насыщение не возбуждалось; одноосные опыты не проводились |

Попытка yaw-лога была erroneously помечена `historical=true` из-за выбросов
телеметрии (>80 °/с) — её числа **не копируются** (пороги парсера не ослаблялись).

## R2.3 Итоговая таблица «было → измерено → предложение»

| Константа | Было (подогнано) | Измерено (valid, n) | Предложение |
|---|---|---|---|
| dt | 20 мс | **20 мс** (true, 749 / 511) | оставить 20 мс |
| delayTicks / delayMs | 5 / 100 мс | НЕИЗМЕРЕНО (false, 0) | измерить |
| rateTauS / tauMs | 0.06 с / 60 мс | НЕИЗМЕРЕНО (false, 0) | измерить |
| resonanceWn / resHz | 25 / 4 Гц | 130.9 рад/с ≈ 20.8 Гц (true, 2, pitch-ветка) | 130.9 / 20.8, но n=2 — осторожно |
| zeta | 0.30 | 0.051 (true, 2) | 0.051 (n=2, осторожно) |
| biasYaw | +0.627131 (конфиг) | diagnostic +0.5453 (false) | измерить |
| biasPitch | −0.307684 (конфиг) | diagnostic −0.307684 (false) | измерить |
| quantDeg | 0.0013° | **0.00067–0.000672°** (true, 428–502) | 0.00067° |
| statusPoll / Reply / p95 | 16 / 4.9 / — | **16 / 16 / 60 мс** (true, 4968 / 626 / 626) | 16 / 16 / 60 |
| statusGap p95 / max | — | **22 / 49 мс** (true) | 22 / 49 |
| cmdFlip / TV (METRIC) | ≤2 / ≤80 | **1 / 5.1** (true, 5 / 5) | справочно |
| a_real (accelDegS2) | 30 ( Plant) / 200 (formula) | НЕИЗМЕРЕНО (оценка 50…90, ненадёжно) | **не менять**, измерить с чистым STATUS-углом |
| vmax_real | 30 °/с | plateau ≈ 10 °/с при команде 9.57 (слабо) | измерить насыщение |
| dir | +1 | НЕИЗМЕРЕНО (pitch инвертирован) | измерить |

**Вывод по 30 vs 200:** наблюдения не согласуются с 200 °/с² (рамп выглядит как десятки
°/с²), но и не дают точного 30. Править `theoreticalMin()`/`accelDegS2` сейчас
нельзя; нужно сначала получить чистый `a_real`. Порог 50 % не тронут, R22
остаётся открытым.

## R2.4 Состояние в конце

- Исходный угол перед опытами: yaw 60.4543°, pitch 87.2603°.
- **Финальный угол: yaw 111.3128°, pitch 59.3461°** (дрейф за время опытов).
- Последние команды скорости: `Z: 0 X: 0` (многократно, в `finally`) — ненулевой
  скорости нет.
- STAB_EN: последняя записанная команда `STAB_ON` (`10:52:40`); OFF был только
  в 10:45:59 и сразу отменён. Состояние — **ON**.
- Autotune: активных запусков после STOP из раунда 1 не было.
-Сервисы: `qgst-goen220.service` = **active**, `isp-goen220.service` = **active**.
  Честно: при перезапуске `qgst` сервис `isp` дважды уходил в `deactivating`/
  `inactive` сам ( не по нашей команде останова); он был принудительно возвращён
  в `active` и в конце работает. `isp` не останавливался как целевое действие.
- sha256 бинарника на плате в конце:
  `4e250f3ae4c43d0dc8f00fbd2da2d6a1d01b18f65ca20b1c0a9a63fc904310cc`.

## R2.5 Подтверждение `CONTROL_SPEED func=0x03` / байт 5

Строка из реального лога раунда 2:

```
10:52:56.158 [PATH] CALC create CONTROL_SPEED(0x03) yaw=0.627131 pitch=9.56931 wire=aa 00 00 00 00 03 01 08 00 b0 8b 20 3f ea 1b 19 41 30
```

Байт 5 кадра = `0x03`; `decodeFunctionId()`/`wireFunction()` читают байт 5
(`dst.function`), байт 4 — `src.dev=0x00`. Подтверждено повторно.

## R2.6 [METRIC] в проде (повтор)

| Источник | cmdFlip | TV, °/с | Итог |
|---|---|---|---|
| Прод (5 строк `[METRIC]` за autotune, raw log) | 0–1, median **1** | 1.95–5.10, median **5.1** | в пределах `cmdFlip≤2`, `TV≤80` |
| Host/QEMU-ожидание | ≤2 | ≤80 | — |

`identify.py` теперь извлекает это в `metricCmdFlip=1`, `metricTvDegS=5.1`
(оба `valid=true`, `n=5`) — см. `model_round2.json`.

---

# РАУНД 3 — РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ

**Метка: РЕАЛЬНЫЕ ДАННЫЕ ПЛАТЫ** (не синтетика; синтетика раунда 1 помечена
отдельно).

## R3.1 SETPOS на железе (0x3C POS_SET)

- До команды: yaw `168.7054°`, pitch `25.5514°` (телеметрия, ~62 Гц); STAB ON,
  autotune STOP, скорость 0.
- Команда: TCP 52517, 516 байт, `CODE=0x003C`, `PAYLOAD` = 3 float LE:
  `yaw=60.4543`, `pitch=87.2603`, `jerkScale=0.3`.
- Подтверждено в логе:

```
[SETPOS] control timer started "period=16ms"
[SETPOS] yaw 168.705 -> 60.4543 pitch -25.5535 -> 87.2603 "jerkScale=0.3" "jerk=600" "acc=200" "vmax=20" "period=16ms" "ch=0x0"
[PATH] SETPOS virtual=168.711/-25.3997 actual=168.711/-25.399 errDeg=-78.7109/0 clamped=true/false hold=true
[PATH] SETPOS stepWithError: errDeg=78.7109/0 period=16 ch=0x0 cmdToGsp=-30/0.00389599
[PATH] onTrackerSpeed -> host.setControlSpeed yaw=-30 pitch=0.00425361
[PATH] UART TX source=FAST func=0x3(CONTROL_SPEED) 18 bytes: aa 00 00 00 00 03 01 08 00 00 00 f0 c1 ...
```

- **SETPOS НЕ сошёлся.** За 20 с угол не изменился (yaw 168.71°, pitch 25.40°):
  профиль сразу оказался `clamped=true` / `hold=true`, `virtual` остался равен
  старту, адаптер получил `-30 °/с` по yaw, но платформа не двигалась. Причина
  (честно): текущий yaw уже вне Default-пределов PositionController ±90°,
  профиль завершился немедленно и перешёл в HOLDPOS. Угол не ушёл за безопасные
  границы, поэтому аварийного расхождения не было; попытку не форсировал.
- Повтор `0x3C` дал тот же результат. `0x30`/`0x21`/`0xA7` не сняли защёлку
  SETPOS (`-30 °/с` продолжал печататься), поэтому для возврата в безопасное
  состояние выполнен **перезапуск только `qgst-goen220.service`**, после чего
  `onTrackerSpeed -> host.setControlSpeed yaw=0.627131 pitch=-0.307684` и
  `STAB EN: "STAB_ON"` подтверждены. `isp` был возвращён в active.
- Логи: `/tmp/opencode/board_logs/setpos_round3.jsonl`,
  `setpos_round3b.jsonl`.
- Подтверждение кадра: `func=0x3(CONTROL_SPEED)`, байт 5 кадра = `0x03`
  (`dst.function`), байт 4 = `src.dev=0`. Декод по байту 5 подтверждён повторно.
- Финальный угол после всего: **yaw 168.4609°, pitch 26.5924°** — НЕ исходные
  60.4543/87.2603; это честно сообщённый неуспех возврата.

## R3.2 `a_real`: последний шанс — результат

**a_real НЕ измерен.** Причины, проверенные по коду/конфигу без правки
production и `config.ini`:

1. `Goen220GyroPlatformHostPrivate.cpp:156-165` испускает `RX: <hex>` только
   если `m_printRxRawDataSerialPort=true`; он включается в `main_app.cpp:692-717`
   лишь при `GyroPlatform.UART_Debug=true` из `config.ini` (сейчас `false`).
   При включении этот же блок **принудительно ставит `statusPollMs=1000` и
   `responseTimeoutMs=500`** (1 Гц), то есть 100+ Гц лог угла всё равно
   недоступен; плюс потребовалась бы правка конфига (запрещена).
2. `GOEN_TRACE_PATH=1` печатает только TX-запросы STATUS (`[PATH] UART TX
   source=… func=0x5(STATUS)`), а не RX-полезную нагрузку с углом.
3. Ключа частоты телеметрии в `config.ini` нет; доступный UDP-источник даёт
   ~62 Гц и содержит те самые выбросы, из-за которых раунд 2 не дал надёжного
   числа (25–30 аномальных отсчётов на ~650).
4. Прямой мониторинг `/dev/ttyS1` в раунде 2 дал не-VDB-ответы; достоверный
   RX-фрагмент получить не удалось, недостоверные кадры не подавались.

Поэтому оценки `50…90 °/с²` раунда 2 остаются **невалидной оценкой**, а не
измерением. `accelDegS2=200` и `theoreticalMin()` не правились, порог 50 % не
тронут, R22 открыт.

## R3.3 Что применено владельцем контрольной точки (НЕ мной)

| Файл / поле | Было | Стало | Основание |
|---|---|---|---|
| `gsp_plant_sim.h:57 kAngleQuantDeg` | 0.0013 | **0.00067** | valid, n=428 |
| `sim_core.js DEFAULTS.quantDeg` | 0.0013 | **0.00067** | valid, n=428 |
| `sim_core.js PLATFORMS.rk3588_mali.statusReplyMs` | 4.9 | **16** | valid, n=626; `estimated` сняты |
| `statusPollMs` | — | 16 подтверждён | valid, n=4968 |
| `delayMs=100`, `tauMs=60`, `loopJitterMs=5`, `resHz=4`, `zeta=0.3`, bias, `accelDegS2=200`, `slewDegS=30`, `vmaxDegS=30` | без изм. | без изм. | `valid=false` — замена была бы подгонкой |

Пересчёт владельца: `T_phys 653.233 → 664.333 мс`, `deadTime 169.9 → 181`,
`T_move=483.333`; `boundCheck` 1360 мс / 104.72 % FAIL; `runAutotuneCheck`
FAIL/FAIL; `acceptanceSuite` `ДО 4/5 → ПОСЛЕ 5/5`; `run_acceptance.js` rc=0, 0 из
96; SIM-05 `КАЧЕСТВО: FAIL → PASS · ВРЕМЯ: FAIL → FAIL`; SIM-06 `✗ FAIL`.
Порог 50 % не ослаблен, PASS по R22 не объявлен.

## R3.4 Документация R26 (аддитивно)

Добавлено: раздел R26 в `Software/tests/visualization/VALIDATION_CONTRACT.md`;
абзацы «Измерения платы / R26» в `visualization/README.md`,
`visualization/qml/README.md`, `visualization/qml/QA_QML.md`; одно примечание в
`visualization/TRAPEZOID_GRAPH.md` и `visualization/trapezoid_profile_graph.html`
(квант 0.0013° — допущение иллюстративной модели, на плате 0.00067°).
Исторические R22/R25 не переписаны, фикстуры/дамп не перегенерированы.

## R3.5 Финальное состояние платы

- `qgst-goen220.service` = **active**, `isp-goen220.service` = **active**.
- `STAB_EN` = **ON** (`11:09:36 STAB EN: "STAB_ON"`).
- autotune не активен; последняя команда скорости = `Z: 0 X: 0` / bias-only wire
  `yaw=0.627131 pitch=-0.307684`; SETPOS/HOLDPOS сброшен перезапуском демона.
- SHA256 бинарника: `4e250f3ae4c43d0dc8f00fbd2da2d6a1d01b18f65ca20b1c0a9a63fc904310cc`.
- Финальный угол: yaw 168.4609°, pitch 26.5924° (цель SETPOS не достигнута).
