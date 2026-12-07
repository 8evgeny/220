# LARGE MOVE: деплой финального исправления «спираль/перерегулирование» на плату и проверка больших ходов

Дата/host: 2026-11-26 ~19:51–20:15 MSK (часы платы отстают: все метки журнала ниже —
**2026-10-05 MSK, по журналу платы**). Плата: `ssh -o BatchMode=yes khadas@192.168.1.95`, `sudo -n` OK.

**Вердикт: спираль устранена; перерегулирование ограничено и затухает.**
На двух чистых больших ходах обе оси приходили в цель в одном такте,
`clamped=false/false` на всех тактах, смен знака внутри активного профиля — **0**,
перерегулирование **1.66°/1.12°** (ход +15°/+8°) и **3.16°/1.80°** (ход −25°/+12°),
т.е. ниже порога 5°. После профиля — 1–2 затухающих реверса, незатухающих
колебаний в `HoldPos` нет. Два «грязных»Attempt (`+15/+8`, `+25/+12`, `−25/+12`)
были испорчены параллельными внешними командами `TRACKING EN 4` (UDP
`169.254.0.3:42841`), которые снимают SETPOS через `setActiveLockTracking(true,true)`;
после `TRACKING_DIS` профили прошли чисто.

## 1. Хеши и бэкапы

| Объект | До | После |
|---|---|---|
| `/home/khadas/qt_projects/qgst-goen220/qgst-goen220` (плата) | sha256 `4c040fb161abfa1f2d0312cfbcf490d1f1bd0e01771678db0ded3c0632acef3b` | sha256 **`703fa1ec52f4094dcc9aca31c7fbda749caba7a83605c11b03bdb46a25d627f3`** |
| `Software/build/qgst-goen220` (хост) | `703fa1ec…627f3` | не изменялся (только чтение для `scp`) |
| `config.ini` (плата) | md5 `9ebc7efaf31832d197e093e3e6f3a80f` | md5 `9ebc7efaf31832d197e093e3e6f3a80f` — не тронут |

Бэкапы созданы на плате с меткой времени хоста `20261126_195115` в
`/home/khadas/qt_projects/qgst-goen220` (`cp -a`):

- `qgst-goen220.bak_20261126_195115` — sha256 `4c040fb1…acef3b`, 17 885 704 B (старый бинарник);
- `config.ini.bak_20261126_195115` — sha256 `30d17a398c024fde8e396f2e88c3e5998ea2d34beebd89bbb7e9c4f1d97db0f8`.

Деплой: прямой `scp` в запущенный файл не делался (ETXTBSY); как и в прошлый раз,
бинарник скопирован в `qgst-goen220.new`, `chmod +x`, **sha256 `.new` сверен с
`703fa1ec…` до подмены**, затем `mv -f qgst-goen220.new qgst-goen220` и повторная
сверка хеша — совпадение полное. При расхождении работа была бы остановлена.

## 2. Обязательная ISP-процедура (выполнена 2 полных цикла)

Порядок из `Software/tests/platform_id/PREFLIGHT.md` и `VIDEO_DIAGNOSIS.md`.

### Цикл 1 — деплой (12:01:38 MSK платы)

| Шаг | Подтверждение |
|---|---|
| `systemctl stop qgst-goen220.service` | `[OK] qgst stopped` |
| `systemctl stop isp-goen220.service` | `[OK] isp stop requested` |
| ожидание `SubState=dead` | `ActiveState=inactive`, `SubState=dead`, `MainPID=0` |
| `pgrep -af 'run_isp_server\|isp_server'` | `ISP-processes: NONE` |
| `systemctl start isp-goen220.service` | `ActiveState=active`, `SubState=running`, `MainPID=189348` |
| камера и AIQ | `/dev/video11`, `/dev/video31` на месте; `[aiqtool][main]:#### ToolServer connect AIQ success, path=/tmp/UNIX.domain0 ####`; `vlx_isp_server -m 3` PID 189366 |
| `systemctl start qgst-goen220.service` | `active / active`, оба `SubState=running` |
| видео | `12:01:39.708 GST PIPE STARTED`, `[Transport] Pipeline started (SRT): host=169.254.0.3 port=5016 latency_ms=200 …`; `FATAL ERROR=0`, `Camera stale=0` |

### Цикл 2 — финальный (12:13:52 MSK платы)

Между циклами стрим был перезапущен **не мной** (внутренний watchdog/другой процесс,
новый `MainPID` qgst), поэтому для соблюдения требования пользователя процедура
повторена полностью ещё раз:

| Шаг | Подтверждение |
|---|---|
| stop qgst / stop ISP | `[OK] qgst stopped`, `[OK] isp stop requested` |
| ожидание остановки ISP | `ActiveState=inactive`, `SubState=dead`, `MainPID=0`, `ISP-processes: NONE` |
| start ISP | `ActiveState=active`, `SubState=running`, `MainPID=206377`; `/dev/video11`, `/dev/video31`; `connect AIQ success`; `vlx_isp_server` PID 206394 |
| start qgst | `12:13:52.817 GST PIPE STARTED`, `Pipeline started (SRT): host=169.254.0.3 port=5016` |
| видео после цикла | `FATAL ERROR=0`, `Camera stale=0` (с 12:13:52), `qgst/isp = active/active`, оба `SubState=running` |

Локального сокета 5016 нет и быть не должно: SRT работает caller на
`169.254.0.3:5016` (см. `VIDEO_DIAGNOSIS.md`).

## 3. Большие ходы

### Конвенция знаков (важно)

`[GSP] angle raw X` = телеметрический `pitch`; **внутренний pitch контура = −X**.
Yaw (`Z`) совпадает по знаку. Поэтому цель `pitch_internal = −X + Δpitch`,
цель `yaw = Z + Δyaw`. Угол брался из **живого** `[GSP] angle raw` непосредственно
перед отправкой, не из старых отчётов. Пакет `0x3C POS_SET`: TCP `192.168.1.95:52517`,
516 B, `CODE=0x003C`, `PAYLOAD` = 3 float LE `(yaw, pitch_internal, jerkScale=0.3)`.
Приём подтверждался строками `[SETPOS] control timer started "period=16ms"` и
`[SETPOS] yaw … -> … pitch … -> … "jerkScale=0.3" "jerk=600" "acc=200" "vmax=20"`.

### Таблица команд и результатов

| № | Время платы | Команда (цели) | Что произошло | Вердикт |
|---|---|---|---|---|
| 1 | 12:03:27 | `Z=108.826→123.826` (+15°), `pitch=−8.0585→−0.0585` (+8°), jerkScale 0.3 | `[SETPOS]` принят, но внешний трекинг `TRACKING EN 4` снял SETPOS; `virtual` на HOLDPOS = текущий угол 109.971; `[METRIC] scenario=SETPOS done=1` нет | **невалидно** (помехи трекера) |
| 2 | 12:07:19 | `Z=146.309→171.309` (+25°), `pitch=+3.5369→+15.5369` (+12°) | телеметрия yaw 146.31→146.30 (движения к цели нет); `TRACKING EN 4` продолжались | **невалидно** (помехи трекера) |
| 3 | 12:10:27 | `Z=148.166→163.127` (+15°), `pitch=+2.44794→+10.5207` (+8°) | после `TRACKING_DIS` (0x34) чистый профиль; `[METRIC] scenario=SETPOS done=1`, `HOLDPOS … SETPOS completed` | **чисто, PASS** |
| 4 | 12:11:22 | `Z=162.711→136.844` (−25°), `pitch=−9.97693→+1.5424` (+12°) | `TRACKING EN 4` в 12:11:23.340 и затем каждые ~1–4 с снова перехватили управление; цель не достигнута | **невалидно** (помехи трекера) |
| 5 | 12:12:09 | `Z=152.677→127.631` (−25°), `pitch=−5.23767→+6.84741` (+12°) | после `TRACKING_DIS` чистый профиль (attempt 1 из retry-скрипта); `[METRIC] scenario=SETPOS done=1`, `HOLDPOS … SETPOS completed` | **чисто, PASS** |

Знак yaw во 2-м чистом ходе выбран **минус 25°**, чтобы цель не переходила
±180° (телеметрия `Z` разворачивается на ±180, при +25° от 152.7° цель была бы
187.7°). Модуль дельты сохранён ~25°; `finishSetPosition()` цель не подменял.

### Чистый ход 3: `+15° / +8°` (jerkScale 0.3)

Такты `[PATH] SETPOS`: 70 активных тактов, `12:10:27.616…12:10:28.720` (≈1.10 с),
затем `hold=true`. `clamped=false/false` на **всех 936** строках протокола;
`[SETPOS] target clamped to axis limits` — 0.

| Ось | Цель | Факт на конце профиля | Перерегулирование | Смен знака внутри профиля | Реверсы после профиля (>1 °/с) | Ошибка после HOLD |
|---|---|---|---|---|---|---|
| yaw | 163.127° | max 164.787° | **+1.660°** | **0** | 2 (164.63→162.90, затухает) | 162.826−163.127 = **−0.301°** |
| pitch (internal) | 10.521° | max 11.645° (X min −11.672°) | **+1.124°** | **0** | 1 (X −11.39→−10.71) | 10.711−10.521 = **+0.190°** |

`[METRIC] axis=YAW n=70 settle=0ms cross=3/3 IAE=0.817 over=1.66 TV=41.93 peak=21.00 cmdFlip=0`;
`[METRIC] axis=PITCH n=70 … cross=3/3 … over=1.12 TV=29.51 peak=14.79 cmdFlip=0`.
Telemetрия (60 Гц, 876 отсчётов): yaw 147.99→164.795→162.843; X −2.79→−11.672→−10.714.
UART во время профиля: **87** кадров `func=0x3(CONTROL_SPEED)`, байт 5 = `0x03`
(пример: `aa 00 00 00 00 03 01 08 00 40 f0 c5 3d 1a d7 55 3d f5`); `func=0x04` нет.
`feed` (виртуальная скорость) 0…20.00 °/s по yaw и 0…13.81 °/s по pitch — FF
пришёл до PID, без `-30 °/с` в упор.

### Чистый ход 5: `−25° / +12°` (jerkScale 0.3)

Такты `[PATH] SETPOS`: 101 активный такт, `12:12:10.549…12:12:12.149` (≈1.60 с),
затем `hold=true`. `clamped=false/false` на **всех 1243** строках; клампа нет.

| Ось | Цель | Факт на конце профиля | Перерегулирование | Смен знака внутри профиля | Реверсы после профиля (>1 °/с) | Ошибка после HOLD |
|---|---|---|---|---|---|---|
| yaw | 127.631° | min 124.470° | **3.161°** | **0** | 2 (124.69→126.85, затухает) | 126.567−127.631 = **−1.064°** |
| pitch (internal) | 6.847° | max 8.644° (X min −8.644°) | **1.797°** | **0** | 2 (X −8.28→−6.87→−6.98) | 6.985−6.847 = **+0.138°** |

`[METRIC] axis=YAW n=102 … cross=9/9 IAE=2.162 over=3.16 TV=42.91 peak=20.79 cmdFlip=1`;
`[METRIC] axis=PITCH n=102 … cross=13/13 IAE=1.483 over=1.80 TV=26.27 peak=12.43 cmdFlip=1`.
Telemetрия (1251 отсчёт): yaw 152.54→124.43→126.56; X +4.99→−8.644→−6.984.
UART во время профиля: **155** кадров `func=0x3(CONTROL_SPEED)`, байт 5 = `0x03`
(пример: `aa 00 00 00 00 03 01 08 00 40 f0 c5 bd 14 e4 2a 3d e6`).
`feed` −20.00…0 °/s по yaw (ход в минус) и 0…11.99 °/s по pitch.

**Синхронность осей:** `[METRIC]` обеих осей и `[HOLDPOS] SETPOS completed` выведены
в одну миллисекунду (12:10:28.720 и 12:12:12.161/162) — `T=max(T_yaw,T_pitch)` +
`stretchTo()` работают на железе: ΔT = 0, фазы не расходятся, «спирали» нет.
Остаточная ошибка yaw −1.064° на 25° ходе возникла из-за того, что в конце окна
наблюдения был отправлен `0x3D POS_HOLD`, который фиксирует цель на текущем угле
(126.785°), а не на команде 127.631°; это ожидаемое поведение `holdPosition()`,
не откат `finishSetPosition()`.

### Методика и помехи

- Логи/plots сохранены на хосте: `/tmp/opencode/board_logs/large_move{1..5}_board.log`,
  `large_move{2,3,4,5}_telemetry.jsonl`, `/tmp/opencode/move{1..5}_send.txt`.
- Одновременный внешний процесс слал `TRACKING EN 4` с UDP `169.254.0.3:42841`
  (случайные X/Y, каждые 1–20 с). Такой пакет вызывает
  `setActiveLockTracking(true,true)` → `m_positionModeActive=false`, и SETPOS
  обрывается. Для чистых замеров прямо перед `0x3C` отправлялся `0x34
  TRACKING_DIS` (`chs_id=0`), после чего профиль завершался штатно.
- Исходный угол платформы **не восстанавливался** (требование пользователя).

## 4. Финальное состояние платы

| Параметр | Значение |
|---|---|
| бинарник | sha256 `703fa1ec…627f3` (финальный fix) |
| `qgst-goen220.service` | **active / running** |
| `isp-goen220.service` | **active / running**, `vlx_isp_server -m 3` PID 206394 |
| видео (с 12:13:52) | `GST PIPE STARTED`, `Pipeline started (SRT): host=169.254.0.3 port=5016`, `FATAL ERROR=0`, `Camera stale=0` |
| стабилизация | **STAB ON** (`STAB EN: "STAB_ON"`, `setMode … Stabilization`) |
| скорость | `SET SPEED DEG: Z: 0 X: 0` (нулевая), команд движения нет; `HOLDPOS … mode=CLOSED` |
| autotune | **off** (`TrackerControl.Diagonal_Autotune=false`, `[AUTOTUNE] started` = 0) |
| трекинг | `TRACKING DIS CHS.ID: 0` в финале (активной пользовательской команды нет) |
| финальный угол, 12:14:28 MSK платы | `[GSP] angle raw X= −5.40735 Z= 127.172` → **yaw (Z) = 127.172°, внутренний pitch = +5.407°** |
| `config.ini` | md5 `9ebc7efaf31832d197e093e3e6f3a80f` — не менялся |

## 5. Файлы, НЕ изменённые этой работой

- `Software/src/**` (в том числе все файлы финального fix — только читались),
- хост-бинарник `Software/build/qgst-goen220` (только чтение для `scp`),
- `Software/tests/gsp_plant_sim.h`, `Software/tests/visualization/**`,
- `Software/tests/platform_id/{identify.py,BOARD_RUN.md,PREFLIGHT.md,VIDEO_DIAGNOSIS.md,SETPOS_BOARD_FIX.md,A_REAL_ANALYSIS.md,a_real_analysis.py,test_preflight.py,send_cmd.py,collect.sh,README.md,model.template.json}`,
- `Software/tests/unit/**`, `Software/tests/integration/**`, `Software/tests/run_all.sh` (не запускался),
- `config.ini` на плате, архивы/сборки, пороги, `T_phys`, настройки autotune, HAL/внешний протокол.

Единственный новый файл в репозитории: **`Software/tests/platform_id/LARGE_MOVE_BOARD_FIX.md`** (этот отчёт).
Вспомогательные одноразовые скрипты и логи находятся только в `/tmp/opencode`, вне репозитория.
Коммиты не создавались; `run_all.sh` не запускался.
