# SETPOS: деплой исправления `550e550` на плату и щадящая проверка

Дата/host: 2026-11-26 ~19:21–19:37 MSK. Плата: `ssh khadas@192.168.1.95`, `sudo -n` OK.
Часы платы отстают от хоста и идут по 2026-10-05 MSK; все метки ниже — **по журналу платы**.

Вердикт: **исправление подтверждено на железе.** При текущем yaw ≈102° (вне старых ±90°)
профиль SETPOS стартовал с `clamped=false/false hold=false`, разумной ошибкой и малой
командой, угол реально изменился. Повтора дефекта раунда 3 (`errDeg=−78.7`,
`clamped=true`, `hold=true`, `-30 °/с`, платформа стоит) **нет**.

## 1. Хеши и бэкапы

| Объект | До | После |
|---|---|---|
| `/home/khadas/qt_projects/qgst-goen220/qgst-goen220` (плата) | sha256 `4e250f3ae4c43d0dc8f00fbd2da2d6a1d01b18f65ca20b1c0a9a63fc904310cc` | sha256 **`4c040fb161abfa1f2d0312cfbcf490d1f1bd0e01771678db0ded3c0632acef3b`** |
| `Software/build/qgst-goen220` (хост) | `4c040fb1…acef3b` | не изменялся (только чтение для scp) |
| `config.ini` (плата) | md5 `9ebc7efaf31832d197e093e3e6f3a80f` | md5 `9ebc7efaf31832d197e093e3e6f3a80f` — не тронут |

Бэкапы созданы на плате с меткой времени `20261126_192133` (в каталоге
`/home/khadas/qt_projects/qgst-goen220`):

- `qgst-goen220.bak_20261126_192133` — sha256 `4e250f3a…310cc` (старый бинарник),
- `config.ini.bak_20261126_192133` — sha256 `30d17a398c024fde8e396f2e88c3e5998ea2d34beebd89bbb7e9c4f1d97db0f8`.

Прямой `scp` в работающий файл дал `Failure` (ETXTBSY), поэтому деплой сделан
через промежуточный файл с атомарной заменой (хеш проверен **до** `mv`):

```bash
scp -o BatchMode=yes Software/build/qgst-goen220 \
    khadas@192.168.1.95:/home/khadas/qt_projects/qgst-goen220/qgst-goen220.new
ssh khadas@192.168.1.95 'cd /home/khadas/qt_projects/qgst-goen220 && \
    chmod +x qgst-goen220.new && sha256sum qgst-goen220.new && \
    mv -f qgst-goen220.new qgst-goen220 && sha256sum qgst-goen220'
```

## 2. Обязательный ISP-цикл (выполнен один раз, полностью)

```bash
sudo systemctl stop qgst-goen220.service      # qgst-stop-ok
sudo systemctl stop isp-goen220.service       # isp-stop-ok
for i in $(seq 1 60); do
  [ "$(systemctl show -p SubState --value isp-goen220.service)" = dead ] && break
  sleep 0.5
done
systemctl show -p ActiveState -p SubState isp-goen220.service
#   ActiveState=inactive
#   SubState=dead
pgrep -a -x vlx_isp_server  || echo 'vlx_isp_server: NONE'   # NONE
pgrep -a -x run_isp_server  || echo 'run_isp_server: NONE'   # NONE

sudo systemctl start isp-goen220.service
for i in $(seq 1 60); do
  systemctl is-active --quiet isp-goen220.service && \
  [ "$(systemctl show -p SubState --value isp-goen220.service)" = running ] && break
  sleep 0.5
done
systemctl show -p ActiveState -p SubState isp-goen220.service
#   ActiveState=active / SubState=running
ls -l /dev/video11 /dev/video31                # оба узла на месте
journalctl -u isp-goen220.service -n 30 --no-pager | grep -E 'connect AIQ success|socket accept'
#   [aiqtool][main]:#### ToolServer connect AIQ success, path=/tmp/UNIX.domain0 ####
#   IPCSERVER:K:cid[0] socket accept server:/tmp/UNIX.domain0, client:
pgrep -a -x vlx_isp_server                      # PID 149748, -m 3

sudo systemctl start qgst-goen220.service
```

`SubState=dead` и отсутствие ISP-процессов подтверждены **до** повторного старта;
`active/running` и `connect AIQ success` — после. Цикл не прерывался, повтора не потребовалось.

Видео после старта qgst (журнал с `ActiveEnterTimestamp=Mon 2026-10-05 11:32:26 MSK`):

```
11:32:27.677 GST PIPE STARTED
[Transport] Pipeline started (SRT): host=169.254.0.3 port=5016 latency_ms=200 tlpktdrop=1 ts_pkt_cnt=7 payload=1316B fec=1(cols=5,rows=36,layout=staircase,arq=always)
11:32:35.188 GST Pipe init done
FATAL ERROR = 0;  Camera stale … mux stopped = 0
```

`systemctl is-active` → `active / active`, оба `SubState=running`. Сокеты qgst:
`udp 0.0.0.0:52516` (команды), `udp 0.0.0.0:40895`, `udp *:37247` (эфермерные SRT),
`tcp LISTEN 0.0.0.0:52517`. Локального порта 5016 нет — SRT работает caller на
`169.254.0.3:5016` (ожидаемо, см. `VIDEO_DIAGNOSIS.md`). Порты 52437/46229 от
прошлого инстанса не сохранились (эфермерные), что не является признаком сбоя:
ключевые индикаторы `GST PIPE STARTED` + `Pipeline started (SRT)` + отсутствие
`FATAL ERROR`/`Camera stale` выполнены.

Сразу после рестарта: STAB ON (`setMode … Stabilization "aa 00 00 00 00 01 01 01 00 c1 ee"`),
`TrackerControl.Diagonal_Autotune=false`, пользовательских команд скорости нет.

## 3. Щадящая проверка SETPOS

### Актуальный угол и команда

Угол взят из живого `[GSP] angle raw` **непосредственно перед отправкой**, не из старых отчётов:

```
2026-10-05 11:33:40.306 [GSP] angle raw X= 4.69592 Z= 102.406 ...
```

Команда `0x3C POS_SET`, TCP `192.168.1.95:52517`, 516 байт, `CODE=0x003C`,
`PAYLOAD` = 3 float LE `yaw=100.406, pitch=3.6959, jerkScale=0.3`
(старый хост-скрипт `send_cmd.py` намеренно не умеет 0x3C — использован отдельный
одноразовый скрипт в `/tmp/opencode`, не в репозитории).

Подтверждение приёма:

```
11:33:40.800 [TCP] Client connected: "192.168.1.74:46660"
11:33:40.800 [CMD] "TCP 192.168.1.74:46660" size: 516
11:33:40.803 [SETPOS] control timer started "period=16ms"
11:33:40.803 [SETPOS] yaw 102.447 -> 100.406 pitch -4.76257 -> 3.6959
              "jerkScale=0.3" "jerk=600" "acc=200" "vmax=20" "period=16ms" "ch=0x0"
```

### Ключевые `[PATH]`/`[SETPOS]` строки (старт профиля)

```
11:33:40.820 [PATH] SETPOS virtual=102.446/-4.76189 actual=102.448/-4.76733
                    errDeg=-0.00202942/0.00544643 clamped=false/false hold=false
11:33:40.820 [PATH] SETPOS stepWithError: errDeg=0.00202942/-0.00544643
                    period=16 ch=0x0 cmdToGsp=-0.03/0.03
11:33:40.900 [PATH] SETPOS virtual=102.35/-4.66554 actual=102.438/-4.7536
                    errDeg=-0.088089/0.0880575 clamped=false/false hold=false
                    cmdToGsp=-0.18/0.18
11:33:41.060 [PATH] SETPOS virtual=101.254/-3.11445 actual=102.353/-4.67395
                    errDeg=-1.09879/1.5595 clamped=false/false hold=false
                    cmdToGsp=-0.48/0.48
11:33:41.124 [PATH] SETPOS virtual=100.766/-1.94657 actual=102.288/-4.62384
                    errDeg=-1.52235/2.67727 clamped=false/false hold=false
                    cmdToGsp=-0.6/0.6
```

- `[SETPOS] target clamped to axis limits` — **0** строк за весь период (11:33:40+).
- `clamped=false/false hold=false` на старте; виртуальная уставка стартует с 102.446°
  и **плавно ползёт** к 100.406° (вместо мгновенного клампа к 90°).
- `errDeg` на старте ~0.002° → 2° за 0.3 с (порядок 1–3°, **не** −78.711°).
- `cmdToGsp` на старте −0.03…−1.5 °/с, **не** упёрся в −30 °/с. На всем участке
  профиля минимальное значение по yaw ~−1.7 °/с (без насыщения).
- Угол **реально изменился**: yaw по `[GSP] angle raw` ушёл от 102.406° до
  ≈101.11° за ~2 с; pitch (X) от 4.696° до ≈3.21° — движение в сторону цели.

`0x3D POS_HOLD` отправлен из `finally` через 3.5 с после `0x3C`:

```
11:33:44.300 [CMD] "TCP 192.168.1.74:46660" size: 516
11:33:44.300 [HOLDPOS] yaw 101.439 pitch -4.83051 "period=16ms" "ch=0x0" mode=CLOSED
11:33:47.300 [TCP] Client disconnected
```

После HOLDPOS углы стабилизировались (yaw ≈101.0°, pitch ≈4.5°), команда
`onTrackerSpeed → host.setControlSpeed` осталась малой (≈±0.6 °/с), без `-30`.

### Дополнительные попытки (честно)

1. Попытка с `pitch = −(X_телеметрии) − 1` в 11:34:45 попала в ~9-секундную
   остановку записи журнала демона (`[CMD] size: 516` в журнале нет) — команда
   демоном не была обработана, повторённого `SETPOS` не было. Движения нет.
2. Повтор в 11:35:56: `[CMD] size: 516` есть, но зафиксирован только
   `[HOLDPOS] yaw 100.728 pitch -4.55176 mode=CLOSED` (демон обработал команду
   уже в HoldPos-состоянии, пакет `0x3C` не поднял новый профиль — строки
   `[SETPOS] control timer started` для него нет). Угол продолжил дрейф к
   ≈100.56°. На вердикт это не влияет: **первая попытка дала полное
   положительное подтверждение**, повторы не нужны.

Исходный угол платформы **не восстанавливался** (по требованию пользователя).
Логи-свидетельства сохранены на плате: `/tmp/setpos_attempt1_board.log`,
`/tmp/attempt3_board.log`, `/tmp/opencode_setpos_fix_window.log`, `/tmp/gap.log`.

## 4. Финальное состояние платы

| Параметр | Значение |
|---|---|
| бинарник | `4c040fb1…acef3b` (исправление `550e550`) |
| `qgst-goen220.service` | **active / running** |
| `isp-goen220.service` | **active / running**, `vlx_isp_server -m 3` |
| видео | `GST PIPE STARTED`, `Pipeline started (SRT): host=169.254.0.3 port=5016`, `FATAL ERROR=0`, `Camera stale=0` |
| стабилизация | **STAB ON** (`setMode … aa 01 00 00 00 01 01 01 00 c1 ee`) |
| autotune | **off** (`Diagonal_Autotune=false`, активных `[AUTOTUNE] started/step/stopped` нет) |
| скорость | пользовательских `SET SPEED DEG` нет; команда в контуре ≈0.5 °/с (компенсация гиро-драйфа, не пользовательская) |
| финальный угол (последний `[GSP] angle raw`, 11:36:44 MSK платы) | **yaw (Z) = 100.568°; pitch (X) = 4.496°** |
| `config.ini` | не менялся, md5 `9ebc7efaf31832d197e093e3e6f3a80f` |

## 5. Файлы, НЕ изменённые этой работой

- `Software/src/**` (в том числе все файлы из коммита `550e550`),
- `Software/build/qgst-goen220` на хосте (только читался для scp),
- `Software/tests/gsp_plant_sim.h`, `Software/tests/visualization/**`,
- `Software/tests/platform_id/{identify.py,BOARD_RUN.md,PREFLIGHT.md,VIDEO_DIAGNOSIS.md,A_REAL_ANALYSIS.md,a_real_analysis.py,test_preflight.py,send_cmd.py,collect.sh,README.md,model.template.json}`,
- `Software/tests/unit/**`, `Software/tests/integration/**`, `Software/tests/run_all.sh`,
- `config.ini` на плате, архивы/сборки, `T_phys`, пороги, HAL/external-протокол,
- коммиты не создавались.

Единственный добавленный файл в репозитории: **`Software/tests/platform_id/SETPOS_BOARD_FIX.md`** (этот отчёт).
Вспомогательные одноразовые скрипты — только в `/tmp/opencode`, вне репозитория.
