# Диагностика отсутствия видеопотока (плата 192.168.1.95)

Дата диагностики на плате: **2026-10-05 11:19–11:22 MSK**. Подключение: `ssh khadas@192.168.1.95`, `sudo -n` работает.

## Краткий ответ

**Причина (точная):** после перезапуска `qgst-goen220.service` в раунде 3 (в 11:09:26 MSK) GStreamer-пайплайн вошёл в состояние «полу-старта»: транспорт SRT был создан, но оба видеоисточника `v4l2src` не смогли выделить буферы (`FATAL ERROR: Failed to allocate required memory. (v4l2src1)` в 11:09:54 и `(v4l2src3)` в 11:10:38). Цепочка ошибок `v4l2src → Internal data stream error → Could not create handler for stream (mux) → telem_src/queue` остановила мультиплексор. В итоге qgst остался «active», но с мёртвым пайплайном: watchdog каждые 10 с писал `[Watchdog] Camera stale tv=true ir=true mux stopped (pkts= 476)` и перезапускал только ISP; сами сообщения GST/encoder после 11:11:xx прекратились.

Сопутствующий фактор: перезапуск qgst происходил на фоне незавершённого цикла останова/перезапуска ISP (`[ISP] stop timeout`, `[ISP] stop: full wait (~6000 ms) exhausted`, `[ISP] restart timeout`), из-за чего videobuf-аллокация шла по уже занятым/балансирующим V4L2-нодам. Кроме того, во время диагностики в процессе qgst накопилось **79 dmabuf-объектов суммарно ~1.61 GiB** (утечка при многократных `[Encode] restart requested` / `scheduled restart firing`). Повторные сборки пайплайна (11:10:37, 11:10:57) завершались тем же `Failed to allocate required memory`, после чего SRT-сокет был объявлен сломанным (`[SRT] WARNING: Socket is broken or closed`, `[SRT] reconnect: ring cleared, IDR requested`) и再也没有 переподключился.

**Важно про «порт 5016»:** SRT работает в режиме caller на `169.254.0.3:5016`. На плате поэтому **нет локального Listening-сокета 5016** — локальные порты SRT эфемерные. `ss -lntup | grep 5016` будет пустым и в исправном состоянии. Надёжные индикаторы потока — сообщение `[Transport] Pipeline started (SRT): host=169.254.0.3 port=5016 ...`, отсутствие `Camera stale ... mux stopped` в журнале и активный UDP-сокет qgst.

## Команды и выводы (до восстановления)

| Команда | Результат / вывод |
|---|---|
| `systemctl is-active qgst-goen220.service isp-goen220.service` | `active` / `active` (но qgst с мёртвым пайплайном) |
| `systemctl status qgst-goen220.service` | `Main PID: 115295`, запущен 11:09:26, CPU 10min+, в журнале только `[PATH] UART TX source=SM func=0x5(STATUS)` каждые ~16 мс |
| `journalctl -u qgst-goen220.service --since 11:09:18 -o cat` (без STATUS-спама) | `GST PIPE STARTED` 11:09:28; `MPEG-TS: SRT | TV:Y IR:Y Tel:Y`; `[Transport] Pipeline started (SRT): host=169.254.0.3 port=5016 latency_ms=200 ...` 11:09:53; `GST Pipe init done`; `Camera connected successfully. Model: 70d`; затем `FATAL ERROR: Failed to allocate required memory. (v4l2src1)`, `Internal data stream error (v4l2src1)`, `Could not create handler for stream (mux)`, `Internal data stream error (telem_src)`, `(queue6)` |
| Повтор сборки | 11:10:37 `FATAL ERROR: Failed to allocate required memory. (v4l2src3)` + те же ошибки mux/telem_src/queue14; далее `[Encode] restart requested` / `scheduled restart firing` |
| После 11:11 | только `[SRT] WARNING: Socket is broken or closed`, `[SRT] reconnect: ring cleared, IDR requested`, `[ISP] restart timeout` и `[Watchdog] Camera stale tv=true ir=true mux stopped (pkts= 476) — restart isp-goen220 only`; ISP перезапускался watchdog'ом (последний раз 11:18:38) |
| `journalctl -u qgst-goen220.service` (вся история, 199399 строк) | до раунда 3 были нормальные сообщения `mpp_enc`, `h265e_api`, `[GST]`, `[Encode]`, `[CAM CHECK]`; текущий инстанс их почти не содержит — подтверждение «полу-старта» |
| `ps -ef`, `/proc/115295/cmdline` | `/home/khadas/qt_projects/qgst-goen220/qgst-goen220`, 44 потока, ~99–100% CPU (зацикленный watchdog/encode-restart), ISP-процесс `vlx_isp_server -m 3` жив |
| `/proc/115295/fd` (root) | открыты `/dev/video0`, `/dev/video31`, `/dev/dma_heap/system`, `/dev/dma_heap/cma`, UART'ы; **нет /dev/video11**; 79 dmabuf-obj (~1.61 GiB), UDP 52516 / TCP 52517, SRT-сокета 5016 нет |
| `/sys/kernel/debug/dma_buf/bufinfo` | `115295-qgst-goen220 79 bufs 1614.77 MiB`, `129682-vlx_isp_server 12 bufs` |
| `v4l2-ctl -d /dev/video11 --list-formats-ext` | RGGB/GRBG/GBRG/BA81/GREY, 1280x512@30 — устройство исправно |
| `v4l2-ctl -d /dev/video31 --list-formats-ext` | UYVY/NV16/NV61/NV21/NV12/NM21/NM12, до 640x512 — устройство исправно |
| Конфиг `(read-only)` | `MPEG-TS.SRT.Use_SRT=true`, `Latency_MS=200`, `Encoder_Plugin=mpph265enc`, `TVCam.TV_Cam_Enable=true`, `TVCam.TV_Cam_Device=/dev/video0`, `IRCam.IR_Cam_Enable=true`, IRCam device `/dev/video11` + ISP `/dev/video31`, `Network.IP_HostPC=169.254.0.3`, `Network.IP_Telemetry=192.168.1.74`, `Network.UDP_Port_Edge2=52515`, `Network.UDP_Port_HostPC=52516`, `TrackerControl.Diagonal_Autotune=false`. Явного `MPEG-TS.UDP_Port` нет → дефолт 5016. Ключа, отключающего видеопоток, нет |
| `ss -lntup` / `sudo ss -unap` | только `udp 0.0.0.0:52516`, `*:46229`, `0.0.0.0:52437`, `tcp LISTEN 0.0.0.0:52517` — ни одного 5016 |
| `ip -br addr` | `eth0 UP 169.254.0.51/24 192.168.1.95/24`; адрес SRT-хоста `169.254.0.3` находится в той же подсети |
| `sudo ping -c 2 169.254.0.3` | 2/2 ответа, 0.3 мс — хост доступен |
| `dmesg` | явных `allocation fail` / `out of memory` нет; причина — уровень GStreamer/V4L2-аллокации, не ОЗУ (MemAvailable ~30 GiB), при этом `CmaTotal=8192 kB`, `CmaFree=4092 kB` |

Журнал ISP `[VLX:ISP_SERVER] 25/20` и `SocketServer::Recvieve recv_len -1` — нормальная работа сервера/внутреннего IPC, **не** признак исправного видеопотока: поток уже ушёл в mux-stop.

## Что сделано для восстановления

1. Никакие файлы на плате **не изменялись**: `config.ini` не правился (не было необходимости, бэкап не потребовался). Его `md5sum = 9ebc7efaf31832d197e093e3e6f3a80f`, mtime остался `2026-10-05 09:58:06 +0300`.
2. Выполнен один аккуратный рестарт: `sudo -n systemctl restart qgst-goen220.service` в **11:19:52 MSK** (до этого оба сервиса были `active`).
3. В течение 100 с опрашивались `systemctl is-active`, `sudo ss -unap` и `journalctl -u qgst-goen220.service`. ISP сам вернулся в `active` (внутренним скриптом qgst, запуск в 11:20:08), отдельно поднимать не потребовалось.

## Результат (после восстановления, проверено в 11:22:45 MSK)

- `systemctl is-active qgst-goen220.service isp-goen220.service` → **active / active**.
- Новые PID: qgst **131485** (с 11:20:00), ISP **131761** (`vlx_isp_server`, с 11:20:08).
- В журнале после рестарта:
  - `GST PIPE STARTED` (11:20:02), `MPEG-TS: SRT | TV:Y IR:Y Tel:Y`;
  - `[Transport] Pipeline started (SRT): host=169.254.0.3 port=5016 latency_ms=200 tlpktdrop=1 ts_pkt_cnt=7 payload=1316B fec=1(...)` (11:20:08/09);
  - `GST Pipe init done` (11:20:09), `Camera connected successfully. Model: 70d`;
  - `FATAL ERROR` — **0**, `Camera stale ... mux stopped` — **0** за всё время после рестарта (>2.5 мин);
  - `setMode ... Stabilization aa 01 00 00 00 01 01 01 00 c1 ee` (11:20:08.755) → **STAB ON**;
  - пользовательских `SET SPEED DEG` после рестарта — **0** (передаются только значения компенсации гиро-драйфа yaw=0.627131 / pitch=-0.307684, т.е. commanded speed = 0);
  - `TrackerControl.Diagonal_Autotune=false` → **autotune выключен**.
- Сокеты qgst (root): `0.0.0.0:52437` (SRT UDP, fd 54), `*:46229` (SRT UDP, fd 17), `0.0.0.0:52516` (телеметрия), `tcp LISTEN 0.0.0.0:52517` (команды). Локального порта 5016 нет по причине caller-режима SRT (см. выше).
- `dma_buf` после рестарта: 43 объекта / **821 MiB** у qgst и 16 / 51 MiB у ISP — утечка сброшена, кратного роста нет.
- Хост `169.254.0.3` пингуется (0% потерь). Если видео на хосте по-прежнему нет — проверять приёмник SRT на `169.254.0.3:5016` (слушает ли он, не занят ли порт, тот ли интерфейс/подсеть), а не локальный `ss` на плате.

## Итоговое состояние платы

| Параметр | Значение |
|---|---|
| `qgst-goen220.service` | **active**, PID 131485, SRT-пайплайн создан, mux работает |
| `isp-goen220.service` | **active**, PID 131761 |
| SRT | caller → `169.254.0.3:5016`, latency 200 мс, FEC вкл., TS 7×188 B |
| Автотюн | `TrackerControl.Diagonal_Autotune=false` (выключен) |
| Стабилизация | STAB ON (MODE-пакет `aa 01 00 00 00 01 01 01 00 c1 ee`) |
| Скорость | пользовательских команд скорости нет, заданная скорость 0 |
| `config.ini` | не изменялся, md5 `9ebc7efaf31832d197e093e3e6f3a80f` |

## Что нужно от пользователя / разработчика

1. **Пользователю:** подтвердить приём видео на хосте `169.254.0.3` (SRT listener на порту 5016). Если хост-приложение слушает `192.168.1.x` вместо `169.254.0.3`, нужно либо поднять listener на `169.254.0.3:5016`, либо осознанно изменить `Network.IP_HostPC` (с бэкапом конфига) — в этой диагностике конфиг не трогался.
2. **Разработчику (дефект в коде, не устранён):** в `GST_Wrapper`/`Encode` нужно устранить утечку dmabuf при `[Encode] restart requested` (после серии рестартов — 79 объектов/1.6 GiB) и добавить «честный» перезапуск пайплайна при `v4l2src` → `Failed to allocate required memory`, вместо того чтобы оставлять сервис `active` с остановленным mux и бесконечно дёргать ISP watchdog'ом. Также стоит дождаться реальной готовности ISP/камеры перед созданием v4l2src (сейчас `[ISP] restart timeout` не блокирует сборку пайплайна) и корректно завершать GST-поток (`[GST] worker thread is stuck — caller must _exit()`).
3. Сопутствующая мелочь: `[Watchdog] ... Unknow mode 126` в журнале — неизвестный код статуса ГироПлатформы; на поток не влияет, но требует разбора формата статуса.

## Диагностический цикл ISP при рестарте/старте стрима

Инвариант кода GST_Wrapper: сервис сам обязан выполнить stop → dead → start →
running перед сборкой пайплайна. Ручной цикл ниже — диагностический workaround
до починки кода. Недостаточно `systemctl is-active`, потому что в раунде 3
ISP оставался в переходном `deactivating`, а `qgst-goen220` собрал пайплайн
поверх занятых V4L2-нод → `v4l2src: Failed to allocate required memory` → mux
встал, сервис остался `active` с мёртвым потоком.

Порядок (скопирован также в `PREFLIGHT.md`):

```bash
sudo systemctl stop qgst-goen220.service
sudo systemctl stop isp-goen220.service
# ждём SubState=dead и отсутствия процессов — это ключевая проверка
for i in $(seq 1 60); do
  [ "$(systemctl show -p SubState --value isp-goen220.service)" = dead ] && break
  sleep 0.5
done
systemctl show -p ActiveState -p SubState isp-goen220.service   # inactive / dead
pgrep -af 'run_isp_server|isp_server' || echo "ISP-процессов нет"

sudo systemctl start isp-goen220.service
for i in $(seq 1 60); do
  systemctl is-active --quiet isp-goen220.service && break
  sleep 0.5
done
systemctl show -p ActiveState -p SubState isp-goen220.service   # active / running
ls -l /dev/video11 /dev/video31
journalctl -u isp-goen220.service -n 20 --no-pager | grep -E 'connect AIQ success|socket accept' | tail -3

sudo systemctl start qgst-goen220.service
journalctl -u qgst-goen220.service -n 200 --no-pager | grep -E 'GST PIPE STARTED|Pipeline started \(SRT\)|GST Pipe init done|FATAL ERROR|Camera stale' | tail -8
systemctl is-active qgst-goen220.service isp-goen220.service
ss -unap | grep -E '52437|46229|52516'   # локальный 5016 НЕ ищем: SRT caller → 169.254.0.3:5016
```

Рестарт без подтверждённого цикла `stop → dead → start → running` считать
незавершённым и повторить. Текущий рабочий стрим (с 11:20:02) был поднят без
явного stop ISP — он работает, но последующие рестарты должны идти только по
этой процедуре.

## Файлы, НЕ изменённые этой диагностикой

- `Software/src/**` (в том числе все уже изменённые пользователем/другими агентами файлы — не трогались),
- `Software/tests/gsp_plant_sim.h`,
- `Software/tests/visualization/**`,
- `Software/tests/platform_id/identify.py`, `Software/tests/platform_id/BOARD_RUN.md`, `Software/tests/platform_id/PREFLIGHT.md`, `Software/tests/platform_id/test_preflight.py`,
- `Software/tests/unit/**`, `Software/tests/integration/**`, `Software/tests/run_all.sh`,
- `config.ini` на плате (md5 и mtime подтверждены выше),
- архивы/сборки на хосте, `Software/build/qgst-goen220`.

Единственный файл, созданный **этой диагностикой**: **`Software/tests/platform_id/VIDEO_DIAGNOSIS.md`** (этот отчёт). Прочие изменения/неотслеживаемые файлы, видимые в `git status`, существуют независимо от этой диагностики (параллельная работа в рабочем дереве) и ею не трогались. Коммиты не выполнялись.
