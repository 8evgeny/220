# Pre-flight: как снять реальные константы ГСП, когда плата доступна

**Статус:** подготовка сделана host-only; результаты `test_preflight.py` —
**СИНТЕТИКА, НЕ ДАННЫЕ ПЛАТЫ**. Ни одно число из этого файла не является
измерением на железе. Фактические Measurements смотри в `BOARD_RUN.md`
(если запуск уже выполнялся).

## 0. Что уже проверено на хосте (без платы)

| Проверка | Результат |
|---|---|
| `python3 -m py_compile Software/tests/platform_id/test_preflight.py` | OK |
| `python3 Software/tests/platform_id/test_preflight.py` | FAIL=0; непарсируемые поля честно SKIP |
| `python3 -m py_compile Software/tests/platform_id/identify.py` | OK (только синтаксис) |

`test_preflight.py` генерирует синтетический лог в формате, который ожидает
`identify.py`, с ЗАРАНЕЕ ИЗВЕСТНЫМИ константами (3 тика, τ=35 мс, wn=39.27
рад/с, ζ=0.12, bias +0.42/−0.24 °/с, quant=0.0007°), прогоняет его через
реальные функции `identify.py` и печатает метку «СИНТЕТИКА, НЕ ДАННЫЕ ПЛАТЫ»
в каждой строке. Поля `slewDegS`, `accelDegS2`, `vmaxDegS`, `cmdLim` парсером
НЕ восстанавливаются — они выведены как SKIP, не как PASS.

## 1. Карта констант: откуда берётся и парсится ли сейчас

| Величина | Маркер / поле лога | Парсит ли `identify.py` сейчас | Статус |
|---|---|---|---|
| `dtS` (20 мс) | `[PATH] target=… actual=…`, интервал между временны́ми метками | `estimate_dt()` → `model["dtS"]` (строки 360–371, 818) | парсится |
| `delayTicks` | `[PATH] onTrackerSpeed -> host.setControlSpeed` (front) + `[PATH] actual=`; первое заметное изменение угла | `estimate_delay()` → `model["delayTicks"]` (374–447, 820) | парсится; `delayMs` — производная `ticks·dt`, отдельного поля нет |
| `tauMs` (`rateTauS`) | те же step-окна, скорость `d(actual)/dt` | `estimate_tau()` → `model["rateTauS"]` (450–493, 822) | парсится; `tauMs = rateTauS·1000` отдельно не пишется |
| `resonanceWn`, `zeta` | post-step остаток скорости, нулевые crossings + log decrement | `estimate_resonance()` → `resonanceWn`, `resonanceZeta` (496–548, 824–827) | парсится; `resHz = wn/(2π)` отдельно не пишется |
| `biasYaw`, `biasPitch` | `[PATH] onTrackerSpeed -> host.setControlSpeed` внутри Hold-окон (|угловая скорость|<0.01 °/с) | `estimate_bias()` → `biasYawDegS`, `biasPitchDegS` (551–626, 828–831) | парсится |
| `quantDeg` | `[PATH] target=… actual=…`, гистограмма |Δangle| в мкградусах | `estimate_quant()` → `angleQuantDeg` (629–666, 832) | парсится |
| `cmdLim` | насыщение команды; в логе нет безопасного возбуждения | `cmdLimitDegS` жёстко `null` (834–841) | **НЕИЗМЕРЕНО** (по замыслу) |
| `crossCoupling` | нужны одноосные эксперименты | `crossCoupling` жёстко `null` (834–841) | **НЕИЗМЕРЕНО** |
| `dir` | знак изменения угла после фронта | `estimate_dir()` → `dir` (740–763, 842) | парсится |
| STATUS-тайминги | `[PATH] UART TX func=0x5(STATUS)` | `estimate_status()` (669–737, 845–848) | парсится ТОЛЬКО в старом формате; см. §3 |
| `slewDegS`, `accelDegS2`, `vmaxDegS` | **нет поля в логе** | полей в `model.json` нет | **НЕИЗМЕРЕНО** — ключевой пробел для R22 |

### Главный вопрос: реальное ускорение привода

**Из текущего лога честно получить нельзя.** В `[PLANT]` пишутся `cmd` и
`actual` (угол, 3 знака), в `[PATH]` — `cmdToGsp`, `onTrackerSpeed`, `actual`,
`gspSpeed(X/Z)` и `[METRIC]` (settle/TV/cmdFlip). Нигде нет ни `slewLimit`,
ни производной скорости команды, ни поля `accel`. `slewDegS=30` в
`sim_core.js` — это **свойство host-модели** (`d = clamp(u - applied,
±slewDegS·dtS)` → 0.6 °/с за 20 мс = 30 °/с²), а `accelDegS2=200` — только
аргумент формулы `theoreticalMin()`. Лог не различает эти две величины.

Минимальный дополнительный замер: **ступенчатая команда скорости с записью
угла по STATUS** (замкнутый контур НЕ подходит — там команду формирует ПИД).
Нужно: безопасный `CONTROL_SPEED` (0x03) с малыми ±(3…5) °/с, 0.4–0.8 с на
ступень, возврат в 0, синхронная запись `[PATH] actual=` (50 Гц) и `actual`
из STATUS; по `a = Δv/Δt` на первом линейном участке `v(t)` получить реальный
рамп. Здесь `send_cmd.py` файл **не умеет** слать 0x03 (только 0x3A/0x3B),
поэтому требуется отдельный safety-reviewed sendscript с ограничением
амплитуды и обязательным zero-speed в `finally`. До его наличия R22 остаётся открытым.

## 2. Когда плата вернётся: чек-лист

1. **Бэкап на плате:** `cp -a qgst-goen220 qgst-goen220.bak_<ts>` и
   `cp -a config.ini config.ini.bak_<ts>` в `/home/khadas/qt_projects/qgst-goen220`.
2. **Деплой:** `scp Software/build/qgst-goen220 khadas@192.168.1.95:/home/khadas/qt_projects/qgst-goen220/`,
   сохранить `chmod +x`, сверить `sha256sum`. Расхождение → STOP.
3. **Трассировка:** drop-in `/etc/systemd/system/qgst-goen220.service.d/trace.conf`
   с `Environment="GOEN_TRACE_PATH=1"`, затем `systemctl daemon-reload`.
   `ExecStartPre=/bin/bash -c 'source …/env_qgst.sh'` НЕ работает: `source`
   действует только в этом дочернем bash; переменные не наследуются основным
   процессом `ExecStart`. `EnvironmentFile=` закомментирован — поэтому нужен
   именно drop-in.
4. **Старт/перезапуск (диагностический контроль инварианта кода):**
   Инвариант кода GST_Wrapper: сервис сам обязан выполнить stop → dead → start →
   running перед сборкой пайплайна. Ручной цикл ниже — диагностический workaround
   до починки кода. Описание цикла оставлено для проверки: `v4l2src` не должен
   выделять буферы поверх ещё не готовых V4L2-нод, иначе пайплайн встаёт в
   «полу-старт» (см. `VIDEO_DIAGNOSIS.md`). Не достаточно `is-active`: нужно
   дождаться `SubState=dead` и отсутствия процессов:

   ```bash
   sudo systemctl stop qgst-goen220.service
   sudo systemctl stop isp-goen220.service
   # ждём реальной остановки, а не только is-active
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
   ls -l /dev/video11 /dev/video31                                  # камела подготовлена
   journalctl -u isp-goen220.service -n 20 --no-pager | grep -E 'connect AIQ success|socket accept' | tail -3

   sudo systemctl start qgst-goen220.service
   # контроль старта стрима
   journalctl -u qgst-goen220.service -n 200 --no-pager | grep -E 'GST PIPE STARTED|Pipeline started \(SRT\)|GST Pipe init done|FATAL ERROR|Camera stale' | tail -8
   systemctl is-active qgst-goen220.service isp-goen220.service
   ss -unap | grep -E '52437|46229|52516'   # 5016 НЕ ищем: SRT caller → 169.254.0.3:5016
   ```

   Любой рестарт, при котором ISP не прошёл `stop → dead → start → running`,
   считать **незавершённым** и повторить процедуру.
5. **Проверка кадра:** в логе должно быть
   `[PATH] UART TX source=… func=0x3(CONTROL_SPEED) …` и
   `[PATH] UART TX source=… func=0x5(STATUS) …`. `decodeFunctionId()` читает
   **байт 5** (`dst.function`), НЕ байт 4; байт 4 — `src.dev`. Nobel:
   `CONTROL_SPEED` — request, его `func` лежит в байте 5; `STATUS` — response,
   `traceTx()` печатает `func` из байта 5: STATUS-**запрос** имеет byte5=0x05,
   поэтому строка `func=0x5(STATUS)` корректна. STATUS-**ответ** несёт 0x05 в
   байте 3 (`src.func`) и трассировкой `traceTx()` не печатается.
6. **STAB_EN:** 516-байтовый пакет, `CODE=0x0021` (offset 12, LE),
   `PAYLOAD[0]=0x01` (offset 16), `DST=0x0103`, TCP 192.168.1.95:52517.
   Подтверждение — `[PATH] onTrackerSpeed bias=ON/OFF …` и кадр `func=0x3`.
7. **Снять 30–60 с трассировки** в стабилизации; адрес приёмника телеметрии
   взять из `Network.IP_Telemetry` в `config.ini` (не assuming 192.168.1.74).
8. **Autotune burst:** `0x3A` START → 10–20 с → `0x3B` STOP в `finally`,
   затем ещё ~10 с трассировки. Снять `[PLANT]`/`[METRIC]`, сравнить
   `cmdFlip`/`TV` с host/QEMU (`cmdFlip≤2`, `TV≤80 °/с`), расхождения не сглаживать.
9. **Лог на хост:** `/tmp/opencode/board_logs/` (вне репо).
10. **Идентификация:**
    ```bash
    python3 Software/tests/platform_id/identify.py \
      --log /tmp/opencode/board_logs/qgst_<ts>.log \
      --out /tmp/opencode/board_logs/model_<ts>.json
    ```
    Использовать только поля с `validity[name].valid == true`;
    `historical: true` → ничего не копировать.

## 3. Известные расхождения формата лога и парсера

| Что пишет текущий бинарник | Что ждёт `identify.py` | Последствие |
|---|---|---|
| `DeviceCommunicator.cpp:201`: `[PATH] UART TX source=FAST func=0x5(STATUS) 57 bytes: …` | `RE_UART_TX_STATUS` (строка 68): `\[PATH\] UART TX func=0x5\(STATUS\)` | все STATUS-поля (`statusPollMs`, `statusReplyMs`, `statusReplyP95Ms`, `statusGap*`, `statusReplyCount`) → null. Подтверждено на синтетике (`DRIFT-CONFIRMED`). |
| `[PLANT] … axis=AUTO/SETPOS` (241–250) | `RE_PLANT` (55–57): `axis=(\w+)` | совпадает; `err=` печатается 3 знака, формат `x/y` совпадает |
| `[PATH] target=…/… actual=…/… err=… axis=DIAG gspSpeed(X/Z)=…` (644–653) | `RE_TARGET` (58–60) | совпадает; `gspSpeed` парсером игнорируется |
| `[PATH] after stepWithError: … cmdToGsp=` (802) | `RE_CMD_AFTER_STEP` (61–62) | совпадает, но используется только если нет `onTrackerSpeed` |
| `[PATH] onTrackerSpeed -> host.setControlSpeed yaw=… pitch=…` (1676) | `RE_CMD_HOST_SPEED` (63–65) | совпадает |
| `[AUTOTUNE] step N DIAG target … Kp … Kd …` (700–706) | `RE_AUTOTUNE_STEP` (69) | совпадает |
| `[METRIC] axis=… n=… settle=… cross=… IAE=… over=… TV=… peak=… cmdFlip=…` (144) | строки только собираются в `metrics` | парсер НЕ извлекает `cmdFlip`/`TV` в поля модели — их надо читать вручную |

Предлагаемая правка `identify.py` (НЕ применять без разрешения): заменить
`RE_UART_TX_STATUS` на
`re.compile(r"\[PATH\] UART TX .*?func=0x5\(STATUS\)")` — это сохранит совместимость
со старыми логами и примет текущий формат.

## 4. Замена констант и пересчёт R22 (только после измерений)

1. `Software/tests/gsp_plant_sim.h`:
   - `kCommandDelayTicks` (49) и `kCommandDelayS` (50) — из `delayTicks`/`dtS`;
   - `kResonanceHz` (51), `kResonanceWn` (52), `kResonanceZeta` (53);
   - `kRateTauS` (54); `kBiasYawDegS` (55), `kBiasPitchDegS` (56);
   - `kAngleQuantDeg` (57); `kCmdLimitDegS` (58) — только если измерено.
2. `Software/tests/visualization/sim_core.js` — `DEFAULTS.delayMs` (43),
   `tauMs` (44), `resHz` (45), `zeta` (46), `biasYaw` (47), `biasPitch` (48),
   `quantDeg` (49). **Важно:** `theoreticalMin()` берёт `delayMs` из
   `PLATFORMS[x.platform].delayMs` (строки 144–156, 878), а НЕ из `cfg.delayMs`;
   для честного `T_phys` необходимо обновить и профиль `rk3588_mali`.
3. `accelDegS2` (75) оставить **неизменным**, пока нет замера реального ускорения.
   Если замер получен — подставить измеренное значение в (75) и привести
   `createPlant()` (509/525) к той же величине; это и есть закрытие рассинхрона
   R22. Порог 50 % в `boundCheck()` (1933) **не трогать**.
4. Пересчитать `T_phys = theoreticalMin(...).T_min` и перегенерировать:
   - фикстуры SIM-04/05 — через существующие генераторы в `Software/tests`;
   - график трапеции — `GOEN_PROFILE_DUMP=1 <build>/motion_profile_tests`.
5. Только после этого пересматривать вердикт R22. Порог 50 % и угловой порог 2°
   остаются прежними; PASS не объявляется без измеренного ускорения.
