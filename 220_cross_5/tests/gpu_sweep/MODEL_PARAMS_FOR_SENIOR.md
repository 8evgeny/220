# MODEL_PARAMS_FOR_SENIOR — точные параметры калиброванной модели для старшей модели

> **Только новый файл.** Код, тесты, пороги и прошивка не изменялись; коммит не выполнялся.
> Сначала выполнен graphify-first: `GRAPHIFY_OUT=Documents/graphify-out graphify query ...`
> (по трём направлениям: plant / PID / visualization), затем прочитаны только локализованные графом файлы.
> Все числа ниже — из репозитория; выдуманных значений нет. Все PC-прогоны — **модель, не плата**
> (плата RK3588 недоступна): `DIAG_5_10_30_REPORT.md:3-6`, `DIAG_50_120_REPORT.md:3-8`,
> `README.md:80-81`.
>
> Обозначения provenance: **MEASURED** = `valid/measured=true` в авторитетном источнике [R26]/[SVC];
> **FITTED** = host-допущение (`fitted:true, measured:false`), на плате не измерено;
> **PROVISIONAL** = реальная оценка, но сертификация снята/ожидает исправления;
> **DISCLOSED (not applied)** = чужое измеренное утверждение, которое раскрывается, но **не подменяет**;
> **DERIVED** = вычислено по формуле из указанного исходника (не новое допущение).

---

## 1. Растение (plant) — `Software/tests/gsp_plant_sim.h`

| Параметр | Значение | Источник (file:line) | Provenance |
|---|---|---|---|
| `kControlDtS` (такт) | `0.020` с | `Software/tests/gsp_plant_sim.h:123` | **MEASURED** [R26] n=749; SVC n=732 совпадает |
| `kCommandDelayTicks` (входное запаздывание) | `5` тактов | `Software/tests/gsp_plant_sim.h:124` | **FITTED** (`delayTicks valid=false, n=0`) |
| `kCommandDelayS` (входное запаздывание, τ_вх delay) | `0.100` с = 5×20 мс | `Software/tests/gsp_plant_sim.h:125` | **FITTED** |
| `kResonanceHz` (ω_i в Гц) | `4.0` Гц | `Software/tests/gsp_plant_sim.h:126` | **FITTED** (`resonanceWn valid=false, n=0`) |
| `kResonanceWn` (ω_i в рад/с) | `25.0` рад/с (~4 Гц) | `Software/tests/gsp_plant_sim.h:127` | **FITTED** |
| `kResonanceZeta` (ζ_i) | `0.30` | `Software/tests/gsp_plant_sim.h:128` | **FITTED** (`resonanceZeta valid=false, n=0`) |
| `kRateTauS` (τ канала скорости) | `0.06` с | `Software/tests/gsp_plant_sim.h:129` | **FITTED** (`rateTauS valid=false, n=0`) |
| `kBiasYawDegS` | `+0.627131` °/с | `Software/tests/gsp_plant_sim.h:130` | **FITTED** (config.ini / relaxed diagnostic, valid=false) |
| `kBiasPitchDegS` | `−0.307684` °/с | `Software/tests/gsp_plant_sim.h:131` | **FITTED** (diagnostic only, valid=false) |
| `kAngleQuantDeg` (q) | `0.00067` ° | `Software/tests/gsp_plant_sim.h:132` | **MEASURED** [R26] n=428, 6 значащих цифр; второй оценки этого кванта не хранится (`:133-139`) |
| `kCmdLimitDegS` | `30.0` °/с | `Software/tests/gsp_plant_sim.h:142` | **FITTED** (безопасного насыщения не возбуждали) |
| `kCrossCoupling` (D / связь осей) | `0.0` | `Software/tests/gsp_plant_sim.h:143` | **FITTED** (нет экспериментов с одной осью) |
| `kDir` | `+1.0` | `Software/tests/gsp_plant_sim.h:144` | **FITTED** |
| `GspPlantConfig::defaults()` | все поля выше; features `Bias/Quantization/Resonance/Delay` включены | `Software/tests/gsp_plant_sim.h:148-167` | — |
| [SVC] заявляет delay 100 мс (n=11), tau 225.6 мс (n=1), res 12.5 Гц (n=4), zeta 0.0415 (n=4), coupling 0.012 (n=2), dir +1 (n=11) | **не применяется** | `Software/tests/gsp_plant_sim.h:47-57`, `:108-121` | **DISCLOSED (not applied)** — R26 помечает `valid=false`, n ниже порога n≥3 |
| kStatusGapInternalMs / kStatusReplyProxyMs | `24.0` / `24.0` мс (n=255 / n=140) | `Software/tests/gsp_plant_sim.h:140-141` | **MEASURED** [SVC], но **другая величина** (не подменяет R26 TX/reply) |

Зеркало этих же значений в `Software/src/app/gpf/platform_identifier.h:45-53`
(`PlatformModelCfg`: `dtMs=20`, `quantDeg=0.00067`, `delayMs=100`, `tauMs=60`, `resHz=4`,
`zeta=0.3`, `biasYaw=0.627131`, `biasPitch=-0.307684`, `crossCoupling=0`, `dir=1`,
`vmaxDegS=30`, `accelDegS2=200`, `slewDegS=30`); все `*Measured` по умолчанию `false` (`:54-59`).

---

## 2. Контур: усиление по команде, PID, лимиты, демпфирование

| Параметр | Значение | Источник (file:line) | Provenance |
|---|---|---|---|
| **G(0) — усиление по скорости** | `2.0` (`v_факта ≈ 2·cmd`) | `Software/src/app/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp:491-497`; `Software/tests/gpu_sweep/gsp_sweep_core.h:51`; `Software/tests/gpu_sweep/README.md:20` | **MEASURED** из STATUS (комментарий в коде: «измерено из STATUS, не подогнано»); FF `v_ref/G(0)` там же |
| `kffV` (velocity FF) | `0.3` (наибольшее усиление в свипе 0/0.5/1/1.5×Kp2/3/5 с нулевым перерегулированием и кратчайшим установлением 1420 мс) | `Software/tests/visualization/sim_core.js:79-86` | **FITTED** (результат host-sweep) |
| PID по умолчанию в симуляции: `kp/kd/ki` | `2 / 6 / 0` | `Software/tests/visualization/sim_core.js:47-51`; `Software/tests/visualization/DIAG_5_10_30_REPORT.md:16`, `DIAG_50_120_REPORT.md:18` | **FITTED** (чистая пара из свипа: Kp=3/Kd=6 давал cmdFlip=2/over=1.99°) |
| Production-конфиг PID: `OutLim / ILim / Ki` | `20 °/с / 1.0 / 0`; legacy PID при выключенных `Use_Dt_PID`, `Use_Velocity_FF`, `Use_TwoDOF`; `Step_MS=20`, `slew=10 °/с` в этих фикстурах | `Software/tests/visualization/HW45_47_48_49_PC_REPORT.md:23-29` | **PRODUCTION CONFIG** (PC-фикстуры, не board) |
| `BasePid` struct defaults: `Kp/Ki/Kd/iLim/outLim` | `1 / 1 / 1 / 1 / 10` (значения до загрузки конфигурации) | `Software/src/app/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp:130-137` | CODE DEFAULT (не production-конфиг) |
| `PIDRegulator` field defaults | `m_kp=0, m_ki=0, m_kd=0, m_output_lim=0.02, m_integ_lim=0.01, m_dt=0.02 с, m_tau_d=0.05 с, m_beta=0.6, m_tt=0.2 с, m_integral_deadband=0` | `Software/src/app/gpf/tracker_adapter/pid_regulator.hpp:57-70`, `:38`, `:49-51` | CODE DEFAULT |
| `set_coefs(...)` / клампы | `output_lim` и `integral_lim` берутся по модулю (`fabs`), симметричный clamp | `Software/src/app/gpf/tracker_adapter/pid_regulator.cpp:22-33`, `:144-157` | CODE |
| 2-DOF D-член | `β=0.6` (D по измерению), `τ_d=0.05 с`, back-calculation `Tt=0.2 с` | `Software/src/app/gpf/tracker_adapter/pid_regulator.cpp:164-211`; `Software/tests/gpu_sweep/gsp_sweep_core.h:53-54` | CODE DEFAULT / FITTED |
| `kOutLim` (sweep core) | `20.0` °/с | `Software/tests/gpu_sweep/gsp_sweep_core.h:44` | PRODUCTION-значение в модели |
| `kSlew` / `slewDegS` | `30.0` °/с | `Software/tests/gpu_sweep/gsp_sweep_core.h:45`; `Software/tests/visualization/sim_core.js:53`; `slewRatelimiter.hpp:9-18,24` | **FITTED** (slew/accel отсутствуют в бортовых логах); конструктор — °/с, `kDefaultDtS=0.02` |
| Velocity damping | `Kv = 0.75·Kp·dt` (unit-gain D); `m_targetTdYaw=0.0`, `m_targetTdPitch=0.10 с`; `useVelocityDamping=true` по умолчанию | `Software/src/app/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp:507-524`, `:215-220`; `Software/tests/gpu_sweep/gsp_sweep_core.h:12-14`, `:55` | **STRUCTURAL** (конструкция контура; Td_pitch выбран из «массы камер и отсутствия демпфера») |
| Кросс-связь (Koren) PI в sweep core | `C = 0…0.5`, `kCcKi = 2.00` (диапазон 1.5…3), `C·e_c·n + kCcKi∫e_c dt` | `Software/tests/gpu_sweep/gsp_sweep_core.h:80-89`; `README.md:24-25,33-36` | FITTED (свипируемые) |
| `kCrossLimDeg` (антивинд ап кросс-поправки) | `2.0` ° | `Software/src/app/gpf/tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp:404` | CODE |
| Двухфазный доезд | `τ_brake=0.06 с`, `L_delay=0.10 с`, `brakeMargin=0.50°`, `settleKpMul=0.40`, `settleKdMul=2.00`, `tauH=0.06 с` | `Software/tests/gpu_sweep/gsp_sweep_core.h:42,85-89`; `README.md:29-36` | FITTED (свипируемые; точного внешнего описания в репозитории нет — `README.md:91-93`) |

---

## 3. `Software/tests/visualization/sim_core.js` — DEFAULTS, профиль, закон

| Параметр | Значение | Источник (file:line) | Provenance |
|---|---|---|---|
| `dtMs` | `20` | `sim_core.js:45` | **MEASURED** [R26] n=749 (`MODEL_PROVENANCE` `:160-164`) |
| `stepDeg` | `10` | `sim_core.js:46` | DEFAULTS |
| `kp/kd/ki` | `2 / 6 / 0` | `sim_core.js:47-51` | FITTED |
| `slewDegS` | `30` °/с | `sim_core.js:52-53` | **FITTED** |
| `delayMs` | `100` мс | `sim_core.js:54-55` | **FITTED** (`delayTicks valid=false, n=0`) |
| `tauMs` | `60` мс | `sim_core.js:56-57` | **FITTED** (`rateTauS valid=false, n=0`) |
| `resHz` | `4` Гц | `sim_core.js:58-60` | **FITTED** (130.9 рад/с n=2 не применён) |
| `zeta` | `0.3` | `sim_core.js:61-62` | **FITTED** |
| `biasYaw` / `biasPitch` | `0.627131` / `-0.307684` °/с | `sim_core.js:63-66` | **FITTED** |
| `quantDeg` (q) | `0.00067` ° | `sim_core.js:67-77` | **MEASURED** [R26] n=428 |
| `useTrapezoid` / `useFeedForward` | `true` / `true` | `sim_core.js:78,82` | DEFAULTS |
| `kffV` / `kffA` | `0.3` / `0.0` | `sim_core.js:83-87` | FITTED |
| `controlLaw` | `"ff"` (дефолт, байт-идентичен R24) | `sim_core.js:88-102`; `VALIDATION_CONTRACT.md:365-370` | CODE DEFAULT |
| `leadMs` | `0` | `sim_core.js:99-102` | CODE DEFAULT |
| `accelDegS2` | `200` °/с² | `sim_core.js:103-107` | **FITTED** (несовместимо с slew-ramp 30 °/с²; `a_assumption` `:1454-1473`) |
| `vmaxDegS` | `30` °/с | `sim_core.js:108-109` | **FITTED** (насыщения не возбуждали) |
| `durationMs` / `diagonal` | `4000` / `false` | `sim_core.js:110-111` | DEFAULTS |
| `compensateDrift` | `true` | `sim_core.js:113-115` | CODE DEFAULT |
| **legacy (текущий) закон** | `controlLaw:"ff"` — FF по `v_ref(t)` из `theoreticalMin()`, траектория уже задержана на `deadTimeMs`, ПИД по `refY−measY`; `ff_lead`/`ff_lead_pred` — новые опции (упреждение на dead time / + Smith-predictor) | `sim_core.js:88-102`; `VALIDATION_CONTRACT.md:365-377` | CODE / опция, дефолт не менялся |
| Результат сравнения законов | 0/96 и 0/703 конфигураций с `overhead≤50%`; лучший новый `ff_lead leadMs=80 kffV=1.0` → **1740 мс / 166.37%, FAIL**; дефолт `ff kffV=0.3` → 1420 мс / 117.38%, FAIL; причина — насыщение slew 30 °/с | `VALIDATION_CONTRACT.md:379-416`; `Software/tests/visualization/README.md:446-465,501` | REPORT (PC-модель) |
| R26 измеренные времена STATUS | `statusPollMs=16` (n=4968), `statusReplyMs=16` (n=626), `statusReplyP95Ms=60`, `statusGapP95Ms=22`, `statusGapMaxMs=49` | `sim_core.js:271-334`, `:528-534`; `gsp_plant_sim.h:38-40` | **MEASURED** [R26] |

### 3.1 Два разных профиля — не смешивать

| Профиль | CONSTANTS | T(D) — формула | Источник |
|---|---|---|---|
| `sim_core.js::makeProfile` (DIAG-прогоны) | `accel=200 °/с²`, `vmax=30 °/с`; `Dcrit=vmax²/accel=4.5°`; `D>Dcrit` → трапеция `ta=vmax/accel`, `tc=(D−Dcrit)/vmax`, `T=2ta+tc`; иначе треугольник `T=2√(D/accel)` | `T(5)=0.316667 с`, `T(10)=0.483333 с`, `T(30)=1.150000 с`, `T(50)=1.816667 с`, `T(120)=4.150000 с` | `sim_core.js:734-774`; значения сверены с порогами `done()` в `DIAG_5_10_30_REPORT.md:19`, `DIAG_50_120_REPORT.md:21` — **DERIVED** |
| `gsp_sweep_core.h::profPlan` (S-профиль MotionProfile) | `kVmax=20`, `kAmax=200`, `kJmax=600`; `Ta=amax/jmax`, `TjCap=min(Ta,√(vmax/jmax))`, `T=2·Tacc+Tv` | `T(5)=0.643660`, `T(10)=0.865148`, `T(30)=1.865148`, `T(50)=2.865148`, `T(120)=6.365148` с | `gsp_sweep_core.h:125-171`, `:56-58`; `lp_tv_bound.py:71-98`; `T(50)=2.865`, `T(120)=6.365` явно напечатаны в `LP_REPORT.md:49-58`; остальные — **DERIVED** по тому же коду |

Отдельно: `durationMs=6000` (301 отсчёт) — длительность самого DIAG-прогона, а не `T` профиля
(`DIAG_5_10_30_REPORT.md:13,19`; `DIAG_50_120_REPORT.md:15,21`).

---

## 4. Реальные T и TV по диагоналям (PC-модель)

| D (yaw/pitch) | T профиля (порог `done()`) | TV, °/с | maxPerpDev, ° | dZflip | finalErr, ° | over, ° | cmdFlip | VERDICT | Источник |
|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| +5/+5° | 316.67 мс | **24.99088** | 0.093360 | 0 | 0.000460 | 0.006240 | 1 | **PASS (PC-МОДЕЛЬ)** | `DIAG_5_10_30_REPORT.md:19,49` |
| +10/+10° | 483.33 мс | **35.93554** | 0.093345 | 0 | 0.000420 | 0.187350 | 1 | **PASS (PC-МОДЕЛЬ)** | `DIAG_5_10_30_REPORT.md:19,50` |
| +30/+30° | 1150 мс | **81.72478** | 0.093336 | 0 | 0.000590 | **6.288540** | 2 | **FAIL (PC-МОДЕЛЬ)** | `DIAG_5_10_30_REPORT.md:19,51-53` |
| +50/+50° | 1816.67 мс | **81.44286** | 0.093334 | 0 | 0.003440 | **6.247170** | 2 | **FAIL (PC-МОДЕЛЬ)** | `DIAG_50_120_REPORT.md:21,51,60-62` |
| +120/+120° | 4150 мс | **77.77226** | 0.093332 | 0 | **2.180530** | **6.288300** | 1 | **FAIL (PC-МОДЕЛЬ)** | `DIAG_50_120_REPORT.md:21,52,63-68` |

Конфигурация прогонов: `dtMs=20`, `diagonal=true`, `controlLaw:"ff"`, `kffV=0.3`, slew 30 °/с,
vmax 30 °/с, accel 200 °/с², `kp=2/kd=6/ki=0`, plant fitted, `compensateDrift=true`
(`DIAG_5_10_30_REPORT.md:12-19`; `DIAG_50_120_REPORT.md:14-21`).
Пороги не менялись: `perp≤0.6°`, `dZflip≤2`, `finalErr≤0.6°`, `over≤1°`, `cmdFlip≤2`, `TV≤80 °/с`
(`DIAG_5_10_30_REPORT.md:32-43`; `DIAG_50_120_REPORT.md:34-45`; `REQUEST_TO_SENIOR_MODELS.md:97-105`).
Метрики пересчитаны, а не выставлены вручную; VERIFY в обоих отчётах OK.

---

## 5. Явно НЕ сертифицировано / не подлежит подгонке

| Величина | Что реально есть в репозитории | Источник | Статус |
|---|---|---|---|
| **a_real** | `aReal = null`, `valid=false`, `n=0`, `aRealCertified=false`; оценка `50..90 °/с²` — **нестабильна и не применена**; формульное `accelDegS2=200` — FITTED и конфликтует с `slewDegS=30` (~30 °/с² рамп) | `sim_core.js:103-107,400,425-428,1454-1473,1493-1494`; `gsp_plant_sim.h:59-63`; `REQUEST_TO_SENIOR_MODELS.md:74` | **НЕ СЕРТИФИЦИРОВАНО** |
| **τ (in-service)** | `tauProvisional.valueMs = 0.103405`, `n=3`, `valid=true`, `halfIqrMs=0.013858`, `certified=false` — PROVISIONAL, «under correction by another agent; NOT substituted»; применяется fitted fallback `tauMs=60` мс | `sim_core.js:35-36,382-385,419-424,1489-1492`; `gsp_plant_sim.h:110-111` | **PROVISIONAL** (в `in_service` результатах выставляется `tauProvisional:true`) |
| `vmaxLowerBound` | `0`, `valid=false`, `n=8` — достигнутая скорость без плато, не сертифицировано | `sim_core.js:427-428` | **НЕ СЕРТИФИЦИРОВАНО** |
| Инженерные claims [SVC] | delay 100 мс (n=11), tau 225.6 мс (n=1), res 12.5 Гц (n=4), zeta 0.0415 (n=4), coupling 0.012 (n=2), dir +1 (n=11) — disclosure, не применены; zeta 0.013627 / res 12.5 / delay 80 / quant 0.000732 из `platform_model_v2.json` подставляются **только** в теоретическую границу `in_service`, не в plant | `gsp_plant_sim.h:47-57`; `sim_core.js:397-433,1501-1510` | **DISCLOSED (not applied)** |
| `measuredPlant()` | `wn=2π·12.5`, `ζ=0.02` — в-service claim, печатается отдельно и не смешивается с fitted | `gsp_sweep_core.h:103-107`; `README.md:16,82-84` | **DISCLOSED (not applied)** |
| Результаты DIAG / gpu_sweep / LP | PC-модель, плата недоступна; HW-приёмки не было | `DIAG_5_10_30_REPORT.md:3-6,87-88`; `DIAG_50_120_REPORT.md:3-8,102-103`; `README.md:80-81` | **MODEL ONLY** |

**Запреты из ТЗ старшей модели сохраняются** (`REQUEST_TO_SENIOR_MODELS.md:45-49,97-105,116-121`):
не ослаблять пороги, не подгонять/не подменять калиброванную модель, не подменять метрики.
Поэтому `a_real` и `τ` не могут быть сертифицированы вычислением — для пункта по времени нужен
сертифицированный параметр реального ускорения, а доступный аппаратный канал выдаёт команды без ответа
(`REQUEST_TO_SENIOR_MODELS.md:73-74`).

---

## 6. REPORT (что и как собрано)

1. graphify-first: `GRAPHIFY_OUT=Documents/graphify-out graphify query ...` (plant/PID/DIAG/controlLaw),
   граф `Documents/graphify-out/graph.json` (10350 узлов); raw-файлы читались только после локализации.
2. Из `gsp_plant_sim.h` взяты все константы калиброванной модели с их собственными метками MEASURED/FITTED
   (`:103-144`) и структурой `GspPlantConfig` (`:148-167`).
3. Из `tracker_adapter` взяты G(0)=2 (измерено из STATUS), struct/code-дефолты PID, production
   `OutLim=20/ILim=1/Ki=0`, slew, velocity damping `0.75·Kp·dt + Td_pitch=0.10`, `useVelocityDamping=true`.
4. Из `sim_core.js` взяты DEFAULTS, две разные формулы профиля, `controlLaw` (legacy `ff` vs новые
   `ff_lead`/`ff_lead_pred`) и все honesty-метки (`MODEL_PROVENANCE`, `IN_SERVICE_MODEL`, `a_assumption`).
5. Из `DIAG_*_REPORT.md` взяты реальные T (пороги `done()`) и TV для D=5/10/30/50/120; T для
   `profPlan` проверен по официальному порту `lp_tv_bound.py::profile_T` и напечатанным значениям `LP_REPORT.md`.
6. Отдельно вынесены несертифицированные `a_real` и `τ provisional`; ничего не выдумывалось и не подгонялось.
7. Код не менялся, `graphify update` не запускался, коммит не выполнялся.
