# LATENCY — сквозной аудит задержки «цель в кадре → скорость на ГСП»

**Объект:** `Software/src/app/` (RK3588 daemon, GoEN-220).
**Режим измерений/расчёта:** `Step_MS=20` (50 Гц), `Tracker_FPS=0` → опрос 10 мс,
`Status_Poll_MS=50`, `Response_Timeout_MS=30`, UART 115200 8N1.
**Кадры:** 25 к/с (T=40 мс) и 60 к/с (T=16.67 мс).
**Порог HW-07:** avg < 80 мс, max < 120 мс (`Software/tests/ANALYSIS.md:66`, `TEST_PLAN.md:37`).
**Исходники не изменялись** — создан только этот файл.

---

## 0. Карта контура и базовые константы

```
камера (25/60 к/с)
  │  GStreamer streaming thread
  ▼ trackerFrameProbe                         gst_wrapper.cpp:268-311
  │  cv::Mat header над map.data → m_frameSlot.write()  (1× clone 6.22 МБ)
  ▼ FrameSlot (seqlock)                       tracker_thread.h:12-43
  │  read() — поверхностная копия, дедуп по frameId
  ▼ TrackerThread::run()                      tracker_thread.cpp:81-200
  │  trackFrame() → m_obj/m_roi под m_resultMutex
  ▼ m_trackerPollTimer (10 мс)                main_app.cpp:297-307
  │  QMetaObject::invokeMethod(..., QueuedConnection)
  ▼ GST_Wrapper::proc_getOutObject()          gst_wrapper.cpp:822-833
  │  emit sig_rdyOutObject(...) [Queued]      main_app.cpp:571
  ▼ GyroPlatformHandler::updateTrackerObject  GyroPlatformHandler.cpp:315-395
  │  distX/distY → setTrackerStatusUpdate()
  ▼ m_pTimerAdapter (Step_MS=20)              GyroPlatformHandler.cpp:62-65,310,555-570
  │  gейт newValDist → calcAngles → PID → slew → send_speed_to_gsp
  ▼ onTrackerSpeed()                          GyroPlatformHandler.cpp:576-598
  ▼ Host::setControlSpeed → Calculator → DeviceCommunicator (QStateMachine)
  │  SerialPort::sendData [Queued]            SerialPort.cpp:87-94
  ▼ UART 115200, 17…18 Б ≈ 1.48…1.56 мс      ГСП
```

| Константа | Значение | Источник |
|---|---|---|
| Период опроса трекера | `Tracker_FPS=0` → **10 мс**; `Tracker_FPS=60` → **16 мс** (хуже!) | `main_app.cpp:297-299` |
| Период шага адаптера | **20 мс** (50 Гц), допуск 5…200 | `config.ini:93`, `settingsmanager.cpp:604`, `GyroPlatformHandler.cpp:500` |
| Клон кадра | 1920·1080·3 = **6.22 МБ/кадр**, 155 МБ/с @25, 373 МБ/с @60 | `gst_wrapper.cpp:305-307`, `tracker_thread.h:22` |
| UART | 115200 8N1 → 11 520 Б/с → 86.8 мкс/Б; 17…18 Б = **1.48…1.56 мс** | `SerialPort.cpp:101`, `ANALYSIS.md:58-60` |
| Статус ГСП | опрос 50 мс, timeout 30 мс, `m_immediateSwitchTimer=1 мс`, `m_attemptTimer=30 мс` | `config.ini:65,67`, `DeviceCommunicator.cpp:67,79,106,112` |
| Типы сигналов | `sig_rdyOutObject` → Network и → GyroPlatformHandler — оба `Qt::QueuedConnection` | `main_app.cpp:288,571` |

---

## 1. Сводная таблица этапов

Обозначения: `min…max (avg)` в мс. «25» = 25 к/с, «60» = 60 к/с.

| # | Этап | Ключевая строка | 25 к/с | 60 к/с | Тип задержки | Ghost wait? | Правка / выигрыш |
|---|---|---|---|---|---|---|---|
| **0** | Оптика → GstBuffer (фон) | `gst_wrapper.cpp:1768` | 0…40 (20) | 0…16.7 (8.3) | равномерная (subsampling) | нет — физика сенсора | только ↑FPS / предиктор; **не код** |
| **1** | `trackerFrameProbe` | `gst_wrapper.cpp:268-311`, клон `:307` | 0.3…2 (0.5) | 0.3…2 (0.5) | фиксированная (memcpy) + джиттер malloc | нет явного; но `gst_pad_get_current_caps()`+`gst_video_info_from_caps()` на **каждом** кадре (`:291-299`) — лишние ~10…50 мкс | zero-copy: держать `gst_buffer_ref()` в `cv::Mat` вместо clone (`:305-307` + `tracker_thread.h:22`) → **−0.3…1 мс**, риск **HIGH** (lifetime/map в др. потоке) |
| **2** | `FrameSlot::write/read` (seqlock) | `tracker_thread.h:18-42`, clone `:22`, `read`: `:36` | write 0.3…2, read <0.01 | то же | фиксированная + джиттер | `read()` при seqlock-конфликте возвращает false → вызывающий уходит в `msleep(1)` (см. #3). **Лишних копий нет**: ровно 1 deep copy, `out = data` — refcount | см. #1 (zero-copy); остальное — **0 мс** |
| **3** | `TrackerThread::run()` | `tracker_thread.cpp:166-184`, `:188-199` | 0.8…3 (1.0) | то же | равномерная 1-мс квант + фикс. | `msleep(1)` `:167` (дедуп) и `:175` (канал). Дедуп **необходим** (иначе тот же кадр 250 раз/с — TRK-01) | `msleep(1)`→`usleep(200)` `:167` → **−0.4 avg / −0.8 max**, риск **LOW** (CPU ↑) |
| **4** | Опрос `m_trackerPollTimer` + `invokeMethod` | `main_app.cpp:297-307`, `:302` | 0…10 (5) + 0.05…2 (0.5) | **0…16 (8) + 0.05…2 (0.5)** | равномерная + event-loop джиттер | **ДА (главный ghost wait №2):** результат уже лежит в `m_obj`, но ждёт тика. Плюс **два раздельных queued-сигнала** (`proc_getOutObject` и `proc_getActiveLockTracking`, `:302-305`) и early return `if (!m_tracking) return` (`GyroPlatformHandler.cpp:324-325`) → свежий кадр игнорируется ещё до 10 мс | период 10→2 мс (`:298`) → **−4 avg / −8 max**, риск **LOW**; push вместо poll → **−5 avg / −10 max**, риск **MEDIUM** |
| **5** | `proc_getOutObject()` + emit | `gst_wrapper.cpp:822-833`, emit `:832` | 0.05…2 (0.5) | то же | event-loop джиттер | `isLockedOn()==false` → `emit(0,0,0,0)` `:827-829` → обработка потери (`GyroPlatformHandler.cpp:328-338`). Это не ожидание, а потеря кадра | `DirectConnection` для получателя в main-потоке + слить `isLockedOn()`/`objectRect()` в один вызов → **−0.5 avg / −2 max**, риск **LOW-MED** |
| **6** | `updateTrackerObject()` | `GyroPlatformHandler.cpp:315-395`, `:392-393` | <0.05 | <0.05 | фиксированная | **ДА:** early return `m_tracking` `:324-325`; early return нуль-объекта `:328`; комментарий `:306` прямо указывает на «ранний return» | устранить рассинхрон сигналов из #4; сам расчёт — **0 мс** |
| **7** | Таймер адаптера + `step()` + гейты | `GyroPlatformHandler.cpp:310,555-570`; `vdb_vrt_tracker_adapter_impl.cpp:18-61` | **0…20 (10)** + <0.05 | то же | равномерная 20-мс квант + джиттер Qt-таймера | **ДА (главный ghost wait №1):** `newValDist` гейт `:23-24` + `m_tracking` гейт `:566-567`; таймер тикает 50 Гц, но реальные кадры 25 Гц → каждый 2-й тик **пустой**; кадр, пришедший сразу после тика, ждёт полные 20 мс. Экспоненциальный фильтр α=0.85 (`impl.cpp:9`, `simple_exponential_filter.hpp:42`) даёт доп. **фазовое запаздывание ~7 мс** при обновлении по кадрам 25 Гц (τ≈−T/ln0.15≈0.53·40≈21 мс) | **вызвать `step()` сразу после `setTrackerStatusUpdate()`** (`GyroPlatformHandler.cpp:393`) и остановить `:310` → **−10 avg / −20 max**, риск **HIGH** (PID-01: частота 50→25/60 Гц, нет `dt` в `pid_regulator.cpp:49`); `Step_MS 20→10` → **−5 avg / −10 max**, риск **HIGH** |
| **8** | `onTrackerSpeed()` → GSP host → UART | `GyroPlatformHandler.cpp:576-598`; `Calculator.cpp:448-455`; `DeviceCommunicator.cpp:137-147,246-283,334-360`; `SerialPort.cpp:87-94` | 1.6…11 (2.2); **timeout-хвост до ~66** | то же | фиксированная 1.5 +event-loop + редкий тяжёлый хвост | **ДА:** переход `userCommandWasAdded→sendCmdAndWaitAnswer` объявлен **только из `waitRequest`** (`DeviceCommunicator.cpp:338`); если в полёте статус-запрос — команда ждёт ответа (~4.9 мс) или `Response_Timeout_MS=30` + `m_attemptTimer=30` → до 60 мс. `waitForBytesWritten(10)` `:93` — ещё до 10 мс блокировки serial-потока | добавить transition из всех состояний (`:334-356`) → **−7 мс при коллизии, −55 мс в timeout-хвосте**, риск **HIGH** (HW-08); `waitForBytesWritten(10)`→`0` → **до −8 мс**, риск **LOW** |

**Итого по этапам:** устранимые (кроме физики кадра) — **~20 мс avg / ~48 мс max**;
из них два квантователя (опрос 10 мс + шаг 20 мс) дают **15 мс avg / 30 мс max**.

---

## 2. Детальный разбор по этапам

### Этап 1 — `trackerFrameProbe` (`gst_wrapper.cpp:268-311`)

* **Частота вызова.** Probe висит на `tv_trk_sink`/`ir_trk_sink` (`gst_wrapper.cpp:1768, 1776, 1986, 2066`), т.е. вызывается **один раз на каждый буфер нативного потока** = 25 или 60 раз/с. Частота не зависит от `Tracker_FPS` и `Step_MS`.
* **Что делает.** `:273-277` проверка типа/буфера; `:279-286` определение канала по имени родителя (`tv_`/`ir_`); `:288` фильтр неактивного канала; `:291-299` **каждый кадр** — `gst_pad_get_current_caps()` + `gst_video_info_from_caps()` + `unref`; `:301-303` `gst_buffer_map(GST_MAP_READ)`; `:305-306` `cv::Mat(height,width,CV_8UC3,map.data)` — **только заголовок, без копии**; `:307` `m_frameSlot.write(frame,ch)`; `:309` `gst_buffer_unmap`.
* **Задержка:** стоимость одного `clone()` 6.22 МБ в `write()` — **0.3…1 мс тип., до 2 мс** при давлении на аллокатор. Это синхронно в streaming-потоке GStreamer → блокирует подкачку кадров и создаёт джиттер downstream.
* **Лишние копии: нет.** Раньше было два клона (в probe и в `FrameSlot`); сейчас ровно один (`ANALYSIS.md:93`, `trsh` правка). `read()` делает `out = data` — инкремент refcount, ~наносекунды.
* **Микро-оптимизация:** закешировать `GstVideoInfo` по pad (':' 291-299) — экономия <0.05 мс, не миллисекунды.
* **Радикальная правка:** `:305-307` + `tracker_thread.h:22` — `cv::Mat` с custom deleter, удерживающим `gst_buffer_ref(buf)`,.zero-copy. Экономия 0.3…1 мс + снятие блокировки потока. **Риск HIGH**: `GST_MAP_READ` и распаковка в другом потоке требуют строгого lifetimes; при ошибке — use-after-free в трекере.

### Этап 2 — `FrameSlot` seqlock (`tracker_thread.h:12-43`)

* `write` (`:18-26`): `seq++` (release) → `data = mat.clone()` (`:22`) → `channel` → `frameId.fetch_add(1)` (`:24`) → `seq+=2` (release).
* `read` (`:32-42`): `s1` (acquire), отказ если нечётное/0, `out=data` + `ch` + `id=frameId`, `s2` (acquire), `s1==s2`.
* Корректно: данные не читаются наполовину записанными; `frameId` — монотонный, дедуп надёжен. **Никаких дополнительных 6-МБ копий при чтении нет** (`:29-31` комментарий). Задержка чтения <0.01 мс.
* Единственный «ghost» — косвенный: при seqlock-конфликте `read()` вернёт false и `run()` уйдёт в `msleep(1)` (этап 3). Вероятность невелика (write ~1 мс, read ~нс).

### Этап 3 — `TrackerThread::run()` (`tracker_thread.cpp:81-200`)

* `:166` `if (!m_slot->read(...) || frameId == lastFrameId) { msleep(1); continue; }` — дедупликация. Поitori цикл работает ~1 кГц; свежий кадр подхватывается за **0…1 мс (avg 0.5)**. Это оправданная плата за устранение TRK-01 (старый код обрабатывал один кадр сотни раз/с и раскручивал frame-based сглаживание трекера — `:157-162`).
* `:173-177` фильтр неактивного канала — ещё один `msleep(1)`, на активный контур не влияет.
* `:184` `tracker.trackFrame(frame)` — **≤1 мс по данным ANALYSIS.md:66**, typ. 0.3…0.5 мс.
* `:188-199` публикация под `m_resultMutex`: если `lockedOn` — `m_obj`/`m_roi`, иначе `(0,0)`. Копия 4×uint16, <0.05 мс.
* **Итого 0.8…3 мс (avg ~1)**. `msleep(1)`→`usleep(200)` даёт −0.4 avg / −0.8 max; выигрыш косметический, но риск минимален (CPU: 500 опросов/с вместо 1000).

### Этап 4 — Опрос координат (`main_app.cpp:290-307`) — ghost wait №2

```cpp
297: const int trackerFps = sm->settings_store.trackerCtl.trackerFps;
298: const int trackerPollMs = (trackerFps > 0) ? qMax(5, 1000 / trackerFps) : 10;
299: m_trackerPollTimer.setInterval(trackerPollMs);
300: connect(&m_trackerPollTimer, &QTimer::timeout, this, [this]() {
302:     QMetaObject::invokeMethod(gst_wrp, &GST_Wrapper::proc_getOutObject,
303:                               Qt::QueuedConnection);
304:     QMetaObject::invokeMethod(gst_wrp, &GST_Wrapper::proc_getActiveLockTracking,
305:                               Qt::QueuedConnection);
307: m_trackerPollTimer.start();
```

* **Ключевая находка:** при `Tracker_FPS=60` период **16 мс**, т.е. *хуже*, чем при `Tracker_FPS=0` (10 мс). Увеличение `Tracker_FPS` **увеличивает** задержку контура. Комментарий `:292-295` («опрос чуть чаще кадров») верен только для FPS ≤ 100 и не учитывает, что при 60 к/с опрос 16 мс ≈ периоду кадра — на границе потери.
* Результат трекера уже готов в `m_obj`, но ждёт тика: **равномерно 0…10 мс (avg 5)**. При 60 к/с — 0…16 (avg 8).
* `invokeMethod(..., Qt::QueuedConnection)`: `gst_wrp` живёт в main-потоке → ещё один оборот event loop, **0.05…2 мс (avg 0.5)**.
* **Ghost wait из-за раздвоенного сигнала:** `proc_getActiveLockTracking` (`:304`) и `proc_getOutObject` (`:302`) — два разных queued-события. `updateTrackerObject()` делает `if (m_tracking == false) return;` (`GyroPlatformHandler.cpp:324-325`). Если трекер только что захватил цель и `m_tracking` ещё не доставлен, координаты **отбрасываются** — до +10 мс (при 60 к/с +16). Комментарий `GyroPlatformHandler.cpp:306` фиксирует эту проблему.
* **Правка (простая):** `:298` → `:10` заменить на `:2` → −4 avg / −8 max, риск LOW (доп. 400 дешёвых вызовов/с в main-поток).
* **Правка (правильная):** убрать таймер `:300-307`, испускать оба сигнала из `TrackerThread::run()` сразу после публикации `:188-199` (сигнал из др. потока уже доставляется Queued → Stream в main не ломается). Экономия 5 avg / 10 max + устранение рассинхрона флагов.

### Этап 5 — `proc_getOutObject()` (`gst_wrapper.cpp:822-833`)

```cpp
827: if (!m_trackerThread->isLockedOn()) { emit sig_rdyOutObject(0,0,0,0); return; }
831: auto r = m_trackerThread->objectRect();
832: emit sig_rdyOutObject(r.cx, r.cy, r.w, r.h);
```

* Два независимых `QMutexLocker(&m_resultMutex)` (`tracker_thread.cpp:28,38`) — по ~0.01 мс каждый.
* `emit sig_rdyOutObject` — `Qt::QueuedConnection` в `GyroPlatformHandler` (`main_app.cpp:571`) и в `Network` (`main_app.cpp:288`) → ещё один оборот event loop, **avg 0.5 / max 2 мс** (при загрузке main-потока до 5).
* **Ловушка:** `:827-829` при потере `lockedOn` шлёт `(0,0)`, что вызывает ветку «потеря объекта» `GyroPlatformHandler.cpp:328-338` — `stopTracking()` сбрасывает PID/фильтры/лимитеры (`impl.cpp:149-161`). Если флаг мигнул false на одном кадре, контур теряет состояние и next-кадр начинает с нуля — это **не задержка, а скачок реакции**. Стоит проверять на HW-07 по логу `[PLATFORM] updateTrackerObject cx=0 cy=0`.
* Правка: объединить `isLockedOn()`+`objectRect()` в один `bool readObject(Rect&)` (−0.02 мс) и для получателя в том же main-потоке использовать `Qt::DirectConnection` (−0.5 avg / −2 max). Риск LOW-MED (если получатель переедет в другой поток — гонка).

### Этап 6 — `updateTrackerObject()` (`GyroPlatformHandler.cpp:315-395`)

* `:318-323`.trace-лог (гейтируется `m_traceSpeedCmd` — хорошо, `fprintf` в контуре убран из `onTrackerSpeed` `:578-585`).
* `:324-325` `if (m_tracking == false) return;` — **gейт**. `:328-339` нуль-объект → держим компенсацию дрейфа.
* `:346-372` выбор `frameW/frameH` и `fieldW/fieldHGrad` под `m_tvFieldMutex`, fallback FOV TV 58.1°/45.1°, ИК 26.99°/21.73°.
* `:377-395` **активная ветка (m_useAdapter=true)**: `distX=(cx−w/2)/frameW`, `distY=(cy−h/2)/frameH` (`:380-383`), `sizeX/sizeY` (`:384-385`), `fov` (`:386-387`), `startTracking()` (`:392`, идемпотентно) и `setTrackerStatusUpdate(st)` (`:393`), затем сразу `return` (`:394`). Время <0.05 мс.
* Ghost wait здесь — не в расчёте, а в **expectedInput**: данные приходят только когда прошли этапы 4–5 и gейт `m_tracking`. Основной выигрыш — вызвать `step()` прямо здесь (см. этап 7).

### Этап 7 — `step()` адаптера (`vdb_vrt_tracker_adapter_impl.cpp:18-61`) — ghost wait №1

```cpp
18: void TrackerAdapter::step() {
20:   if (!tracking) return;
23:   if (!(m_FOVCur.newVal || m_trackerFrameCur.newValDist || m_trackerFrameCur.newValSize))
24:       return;                       // ← гейт
26:   calcAngles();
42:   m_pidAlfa.set_coefs(...);         // PID без dt
55:   speed_alpha = m_slewRateLimitterAlfa->limit(m_pidAlfa.calc(m_angErrors.alfa));
57:   m_FOVCur.newVal = false;
58:   m_trackerFrameCur.newValDist = false;   // ← сброс флага
60:   send_speed_to_gsp(-speed_beta, -speed_alpha);
```

* **Таймер:** `m_pTimerAdapter` создан `GyroPlatformHandler.cpp:62-65`, запущен на `m_adapterStepMs` (`:310`), значение из `settings_store.trackerCtl.stepMs` (`:500`, `settingsmanager.cpp:604`). Step_MS=20 → 50 Гц.
* **Квантование:** от записи координат (`:393`) до ближайшего тика — **равномерно 0…20 мс (avg 10)** + джиттер Qt-таймера ~0…2 мс под нагрузкой main-потока. Это **самый большой устранимый кусок**.
* **Гейт `newValDist` (`:23-24`, выставляется `:136-141`) и `m_tracking` (`GyroPlatformHandler.cpp:566-567`):**
  * при 25 к/с кадров 25/с, тиков 50/с → **каждый второй тик пустой** (таймер сработал, команда не ушла) — классический ghost tick;
  * кадр, пришедший сразу после тика, ждёт следующего → **+20 мс**;
  * при 60 к/с кадров 60/с > тиков 50/с → 10 кадров/с теряются (децимация), но задержка каждого отправленного кадра не растёт;
  * если target движется меньше пикселя, `rawDistX/Y` не меняются (`:136`) → гейт не взводится (для 1920 px 1 пиксель = 5.2e−4, float 비교 detectит, так что на практике OK).
* **Экспоненциальный фильтр** `α=0.85` (`impl.cpp:9-10`, `simple_exponential_filter.hpp:42` — `y=0.85x+0.15y_prev`): poles 0.15, τ≈0.53·T. Поскольку `calcAngles()` вызывается только при новом кадре, T=40 мс @25 → τ≈21 мс, **групповая задержка ~7 мс**; @60 к/с T=16.7 → τ≈8.8 мс, задержка ~3 мс. Это не «ожидание таймера», а инерция сглаживания — но в бюджете реакции она ощущается так же.
* **PID/Slew** (`:42-56`): `PIDRegulator::calc()` не имеет `dt` (`pid_regulator.cpp:40-65`), `SlewRateLimiter(10.0f)` (`:11-12`) — 10 ед./шаг. Это формирование команды, **не задержка discovery**; но имя меняется при смене частоты шага (PID-01, `ANALYSIS.md:92`).
* **Правки:**
  1. **Главная:** в `GyroPlatformHandler::updateTrackerObject()` после `:393` вызвать `m_pTrackerAdapter->step()`, остановив `m_pTimerAdapter` (`:310`). Выигрыш **10 avg / 20 max**. Риск **HIGH**: частота PID станет 25 Гц @25 к/с или 60 Гц @60 к/с вместо 50 → Ki×0.5 или ×1.2, Kd idem (PID-01). Митигация — добавить `dt` в `PIDRegulator::calc()` (`pid_regulator.cpp:49`) и перетюнить, либо перезапускать таймер на приходе кадра (сохранить номинальные 50 Гц, но фазу привязать к кадру).
  2. `Step_MS 20→10` (`settingsmanager.cpp:604` / `config.ini:93`) → **5 avg / 10 max**, риск **HIGH** (удвоение эффективного Ki).
  3. Убрать гейт `:23-24` — **не даёт выигрыша в реакции** (step всё равно на тике), зато убирает «пустые тики» и держит команду свежей; риск MEDIUM (увеличение трафика UART).

### Этап 8 — `onTrackerSpeed()` → GSP → UART (`GyroPlatformHandler.cpp:576-598`)

Путь (всё DirectConnection, пока не SerialPort):

```
impl.cpp:60   send_speed_to_gsp() → impl.cpp:245-250 → m_pSpeedSink->onTrackerSpeed()
GyroPlatformHandler.cpp:576-598  onTrackerSpeed() → m_pHost->setControlSpeed() (:594/:596)
Goen220GyroPlatformHost.cpp:194-197 → Goen220GyroPlatformHostPrivate.cpp:441-444
  → Calculator.cpp:448-455: new SetControlSpeedCommand(..., requiresResponse=false)
  → emit sendCmd → Private.cpp:189 → DeviceCommunicator::setCmd() :137-147
  → emit userCommandWasAdded → QStateMachine
  → sendCmdAndWaitAnswer :246-283 → emit sendData(cmd->serialize()) :265
  → [Queued, Private.cpp:129-130] SerialPort::sendData() :87-94
  → QSerialPort::write + waitForBytesWritten(10) :92-93 → UART 115200
```

* **Вычисления/вызовы:** <0.05 мс. `onTrackerSpeed` `:581-585` гейтирует лог `m_traceSpeedCmd` — правильно (`fprintf` в критическом контуре создавал дрожание; комментарий `:578-580`).
* **State-machine ghost wait (главный хвост).** `DeviceCommunicator.cpp:338`: `waitRequest → sendCmdAndWaitAnswer` по `userCommandWasAdded`. Перехода из `addGetStatusCmd`, `sendCmdAndWaitAnswer`, `removeRequestCmd` **нет** (`:334-356`). Поэтому если команда скорости пришла, пока в полёте статус-запрос:
  * норма: ответ 56 Б / 11520 ≈ 4.86 мс + 2×`m_immediateSwitchTimer` (1 мс, `:79`) → **+~7 мс**;
  * потеря ответа: `Response_Timeout_MS=30` (`:106`) → `startAttemptTimer` → `m_attemptTimer=30 мс` (`:67`) → `waitRequest` → **+~62 мс**.
  * При `Status_Poll_MS=50` окно «в полёте» ~5 мс из 50 → коллизия в ~10% случаев; при старых 10/10 мс (до UART-01/A3) — до ~50%.
* `SerialPort.cpp:93` `waitForBytesWritten(10)` — при норме возвращается за 1.5 мс (время передачи), но при залипании 드райver блокирует serial-поток до 10 мс.
* **Итого:** min **1.6 мс**, typ **2.2 мс**, max (**норма**) **~11 мс**, **timeout-хвост ~66 мс**.
* **Правки:** (а) `:338` — добавить приоритетные переходы из всех состояний в `sendCmdAndWaitAnswer` по `userCommandWasAdded`, либо вытеснять статус-команду из head очереди → −7 мс в коллизии, −55 мс в хвосте; риск **HIGH** (изменение state machine протокола, обязательна HW-08). (б) `SerialPort.cpp:93` → `waitForBytesWritten(0)` / убрать → до −8 мс в патологическом случае, риск **LOW**. (в) `SetControlSpeedCommand` уже `requiresResponse=false` (`impl.cpp:451`, `GyroPlatformHandler.cpp:437-438`) — хорошо, не трогать.

---

## 3. Суммарный бюджет

### 3.1 Таблица сложения

| Компонент | 25 к/с avg / max | 60 к/с avg / max |
|---|---|---|
| S0 Кадр (физика) | 20 / 40 | 8.3 / 16.7 |
| S1 Probe (clone 6.22 МБ) | 0.5 / 2 | 0.5 / 2 |
| S2 Seqlock read | 0.01 / 0.02 | 0.01 / 0.02 |
| S3 Дедуп `msleep(1)` | 0.5 / 1 | 0.5 / 1 |
| S3 `trackFrame()` + публикация | 0.5 / 2.05 | 0.5 / 2.05 |
| S4 Опрос 10 мс (16 мс @60) | 5 / 10 | 8 / 16 |
| S4 `invokeMethod` queue | 0.5 / 2 | 0.5 / 2 |
| S5 `proc_getOutObject` + emit queue | 0.5 / 2 | 0.5 / 2 |
| S6 `updateTrackerObject` | 0.01 / 0.05 | 0.01 / 0.05 |
| S7 Таймер step (20 мс) | 10 / 20 | 10 / 20 |
| S7 Расчёт адаптера | 0.01 / 0.05 | 0.01 / 0.05 |
| S8 Host chain | 0.05 / 0.1 | 0.05 / 0.1 |
| S8 State machine (вероятностно) | 0.7 / 7 | 0.7 / 7 |
| S8 SerialPort queue | 0.5 / 2 | 0.5 / 2 |
| S8 UART 17…18 Б | 1.5 / 1.56 | 1.5 / 1.56 |
| **ИТОГО (нормальный путь)** | **≈ 40.3 / 87.8** | **≈ 28.6 / 64.5** |
| **+ timeout-хвост ГСП (7→62)** | **≈ 43 / 143** | **≈ 31 / 120** |

### 3.2 Сравнение с HW-07 (`<80 мс avg`, `<120 мс max`)

| Сценарий | avg | max | HW-07 |
|---|---|---|---|
| 60 к/с, норма | 28.6 | 64.5 | ✅ проходит с запасом |
| 25 к/с, норма | 40.3 | 87.8 | ✅ проходит (avg −50%, max −27%) |
| 60 к/с + timeout ГСП | 31 | 120 | ⚠️ на грани |
| 25 к/с + timeout ГСП | 43 | **143** | ❌ **max превышает 120 мс** |

**Вывод:** в нормальном режиме контур укладывается в HW-07 с запасом. Единственный реалистичный путь превышения max — **state machine `DeviceCommunicator`**: потеря ответа на статус-запрос добавляет до ~55 мс к уже ~88 мс. Второй путь — задержка ISP до буфера (в таблицу не входит, 필요но измерить на плате: если ISP добавляет 2 кадра @25 к/с = 80 мс, HW-07 не пройдёт даже в норме). Типичный запас по avg (~40 мс) в основном съедает физика кадра (20 мс) + два квантователя (15 мс).

### 3.3 Куда уходят миллисекунды (устранимое)

| Источник | avg | max | Устранимо? |
|---|---|---|---|
| Кадр (сенсор) | 20 | 40 | ❌ физика |
| **Таймер step** | **10** | **20** | ✅ да (правка №1) |
| **Опрос трекера** | **5** | **10** | ✅ да (правка №2) |
| Oчередь/State machine ГСП | 0.7 | 7 (62 вtimeout) | ✅ частично (правка №3) |
| Event-loop переходы (2×) | 1.0 | 4 | частично (DirectConnection) |
| Clone 6.22 МБ | 0.5 | 2 | ✅ zero-copy |
| `msleep(1)` + trackFrame | 1.0 | 3 | частично |
| Эксп. фильтр α=0.85 (фаза) | ~7 | ~7 | tunинг, не «ожидание» |

---

## 4. TOP-3 рекомендации с оценкой риска

| № | Изменение (точная строка) | Выигрыш (avg / max) | Риск | Почему / митигация |
|---|---|---|---|---|
| **1** | `GyroPlatformHandler.cpp:393` — сразу `m_pTrackerAdapter->step()`; убрать запуск таймера `:310` (или перезапускать его на кадре) | **−10 / −20 мс** | **HIGH** | Частота PID 50→25/60 Гц, `dt` нет (`pid_regulator.cpp:49`) → PID-01. Митигация: добавить `dt` в `PIDRegulator::calc()` + перетюнинг; alternative — `m_pTimerAdapter->start(m_adapterStepMs)` на каждом новом кадре (сохранить 50 Гц, но убрать фазу ожидания) |
| **2** | `main_app.cpp:298` — `… ? 10 :` заменить на `… ? 2 :` **или** удалить `:300-307` и испускать сигналы из `tracker_thread.cpp:188-199` | **−4 / −8** (период) или **−5 / −10** (push) | **LOW** / **MEDIUM** | Polling → push убирает и рассинхрон `sig_rdyActiveLockTracking` vs `sig_rdyOutObject` (early return `:324`). Push требует аккуратно сохранить доставку в Network (`main_app.cpp:288`) |
| **3** | `DeviceCommunicator.cpp:334-356` — переход по `userCommandWasAdded` из всех состояний + `SerialPort.cpp:93` убрать `waitForBytesWritten(10)` | **−7 / −55 мс** в коллизии/хвосте; до **−8 мс** при залипании UART | **HIGH** (state machine) / **LOW** (UART) | Единственный путь превысить HW-07 max. Обязательна проверка HW-08: потеря ответов, повторы, `restart` |

**Не вошло в TOP-3, но дешево:** `tracker_thread.cpp:167` `msleep(1)`→`usleep(200)` (−0.4/−0.8, риск LOW); `gst_wrapper.cpp:822-833` слить два mutex-вызова и использовать DirectConnection (−0.5/−2, риск LOW-MED); закешировать `GstVideoInfo` в probe (<0.05 мс).

---

## 5. Ответ на вопрос: «какой SINGLE change даёт максимальный выигрыш?»

**Максимальный выигрыш от одной правки — вызвать `m_pTrackerAdapter->step()` непосредственно в `GyroPlatformHandler::updateTrackerObject()` сразу после `setTrackerStatusUpdate()` (`GyroPlatformHandler.cpp:393`) и остановить периодический `m_pTimerAdapter` (`:310`).**

* Выигрыш: **−10 мс avg / −20 мс max** (устраняется весь 20-мс квант таймера Step_MS).
* Это **самый крупный устранимый кусок** после физики кадра: 10 из ~20 мс «алгоритмической» задержки.
* Цена: частота PID станет 25/60 Гц вместо 50 Гц, PID без `dt` (`pid_regulator.cpp:49`) → риск расшатывания контура (PID-01). Перед включением — добавить `dt` и перетюнить Ki/Kd, либо оставить таймер, но перезапускать его на каждом новом кадре (фаза станет 0, частота останется 50 Гц — выигрыш сохраняется почти полностью, риск ниже).

**Если нужен вариант с минимальным риском:** период опроса `10→2 мс` (`main_app.cpp:298`) — **−4 avg / −8 max**, правка одной строки, контур не трогает.

**Важно:** `Tracker_FPS=60` **увеличивает** задержку (опрос 16 мс вместо 10 мс) — не «ускоряет» контур.

---

## 6. Как подтвердить цифры на железе (HW-07/HW-08)

1. Включить `GyroPlatform.Trace_Speed_Cmd=true` (`main_app.cpp:173-183, 557-563, 581-585`) и снимать метки времени:
   `updateTrackerObject` (`:319`) → `onTrackerSpeed` (`:582`) → `setControlSpeed` (`:176`).
2. Логировать `frameId` публикации (`tracker_thread.cpp:166`) и момент `m_frameSlot.write` (`gst_wrapper.cpp:307`) — даст реальные S0–S3 и частоту кадров.
3. Замерять интервал между `[PLATFORM] onTrackerSpeed` —should be 20 мс при Step_MS=20; если 40 мс — гейт `newValDist` пропускает тики (25 к/с).
4. Включить `setPrintTxRawDataSerialPort(true)` (`main_app.cpp:599`) для точного размера команды (17 или 18 Б) и проверить наличие timeout-хвоста по логам `startAttemptTimer (Timeout CMD)` (`DeviceCommunicator.cpp:291`).
5. Измерить латентность ISP отдельно — её нет в таблице; при >1 кадра @25 к/с HW-07 по max может не пройти.

---

## 7. Итог

* **Путь файла:** `Software/tests/control_analysis/LATENCY.md`
* **Главные цифры:** 25 к/с → **40.3 мс avg / 87.8 мс max** (с timeout-хвостом ГСП **до ~143 мс**); 60 к/с → **28.6 / 64.5 мс** (до ~120 мс).
* **HW-07:** avg проходит везде (запас ~2×); max проходит в норме, но **нарушается при потере ответа ГСП** (25 к/с) — чинить state machine (`DeviceCommunicator.cpp:338`).
* **Где теряются миллисекунды:** 20 мс — физика кадра (не убрать), **10 мс — таймер адаптера**, **5 мс — опрос трекера**, ~7 мс — инерция экспоненциального фильтра, до 62 мс — хвост state machine ГСП.
* **SINGLE change:** `GyroPlatformHandler.cpp:393` → прямой `step()` (−10/−20 мс, риск HIGH без `dt`); безопасная альтернатива — `main_app.cpp:298` период 10→2 мс (−4/−8 мс, риск LOW).
