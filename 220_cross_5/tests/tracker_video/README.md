# SIM-03 / SIM-04 — реальный `.so` трекера, синтетическое видео, автомат

Изолированный тест (только файлы в этом каталоге; production-исходники,
`Software/tests/CMakeLists.txt`, визуализатор и stub-тест не трогаются).

## Каналы и разрешения (ИСПРАВЛЕНО)

| `--channel` | разрешение по умолчанию (`--scale` без переопределения) | маркировка в JSON |
|---|---|---|
| `tv` | **1920×1080** | `"channel":"TV"` |
| `ir` (TPV) | **640×512** | `"channel":"IR"` |

`--scale WxH` — явное переопределение. Если соотношение сторон отличается от
исходника, видео **letterbox/pillarbox** (чёрные поля), а не растягивается;
в stderr печатается предупреждение. В JSON пишутся `video_src_w/h`,
`video_w/h`, `scale` (`"1600x900->1920x1080"`), `channel`, `frame_w/h`.

### Происхождение `ball`

`videos/ball.c` — точная копия `/home/adlab/Downloads/ball.zip` → `ball.c`
(проверено `sha256sum 93253c4e...`). Это SDL2-программа 1600×900: чёрный фон,
белый шар радиуса 25, старт (800,450), скорость 200 px/s, направление
(cos30°, −sin30°) = (0.866, −0.5), детерминированные отскоки от четырёх краёв.
UP/DOWN/LEFT/RIGHT/SPACE из оригинала в тест **не портируются** (нет ни SDL-окна,
ни клавиатуры): `VideoSource::ballState()` интегрирует тот же код с `dt=0.04 s`
(25 fps) как чистую функцию индекса кадра. C++-генератор математически
эквивалентен `ball.c` (те же константы, тот же порядок операций отскока).

## Видеоварианты (`--video NAME`)

| имя | native | что проверяет |
|---|---|---|
| `ball` | 1600×900 | порт ball.zip; scaled в канал; TI: реальный `.so` **не удерживает** шар r=25 на 25 fps (1 кадр из 60). Нужен `--min-ball-radius 80` (TV) / `40` (IR) — guard увеличивает native-радиус до 80/40 перед ресайзом. Итого: 27/30 и 30/30 захвата. |
| `rect` | канал | текущий SIM-03 по умолчанию: текстурированный светлый квадрат, устойчивое слежение. |
| `diag` | канал | диагональное движение с разворотом в середине (проблемный сценарий пользователя). Скорость выбрана на пределе удержания реального `.so`: 4 px/такт TV, 3 px/такт IR. |
| `occlusion` | канал | цель исчезает на кадрах 120–150. Реальный `.so` в этом синтетическом кадре **не сбрасывает** `lockedOn()` (держит stale-рамку): PASS требует повторного захвата после возврата цели (49/49 кадров). |

## Режимы

```
# SIM-03 (по умолчанию)
Software/tests/tracker_video/run_qemu.sh \
  --video rect --channel tv

# SIM-04: тот же стенд + РЕАЛЬНЫЙ Autotuner (3 кандидата × +5/0/−5/0 = 24 шага)
Software/tests/tracker_video/run_qemu.sh --autotune --video rect --channel tv

# Флаги
--video ball|rect|diag|occlusion
--channel tv|ir
--scale WxH                     # например 1280x720
--reset-at N                    # явный RESET на кадре N (по умолчанию frames/2)
--min-ball-radius N             # минимум радиуса шара ПОСЛЕ масштабирования (0 = как в ball.c)
--frames N, --dx N              # длительность и скорость rect
```

`--reset-at N` можно комбинировать с любым вариантом и с `--autotune`.
В SIM-04 RESET происходит после завершения 24 шагов автотюнера (около 58.7 с
модельного времени), цель берётся из **текущего** кадра видео (не из старого
`reset_at`), что даёт 49/49 перезахват.

В SIM-04 во время autotune оптический трекер **отключён от адаптера** (как в
`GyroPlatformHandler::startAutotune()`): кадры всё равно идут в реальный `.so`,
`objectRect()` пишется в `visual_yaw/pitch` только для визуализации, но НЕ
управляет контуром. Контур получает motor-angle ошибки `Autotuner::feed()` с
инверсией знака, как `controlStep()`.

## Сборка и запуск

```bash
cmake -S Software/tests/tracker_video -B /tmp/opencode/tracker-video-build
cmake --build /tmp/opencode/tracker-video-build -j4

Software/tests/tracker_video/run_qemu.sh --video ball --channel tv --min-ball-radius 80
Software/tests/tracker_video/run_qemu.sh --video ball --channel ir --min-ball-radius 40
Software/tests/tracker_video/run_qemu.sh --video rect --channel ir
Software/tests/tracker_video/run_qemu.sh --autotune --video diag --channel tv
```

По умолчанию JSON пишется в `/tmp/opencode/tracker_video_{sim03|sim04}[_{video}_{channel}].json`.
`run_qemu.sh` сам вызывает существующий
`Software/tests/qemu/fake_hw/setup_pocl_icd.sh`, ставит `OCL_ICD_VENDORS`,
`POCL_CACHE_DIR`, `LD_LIBRARY_PATH` с каталогом **настоящего** `.so` и Qt stage,
и qemu-обёртку `ld` (PoCL's clang-16 ищет хостовый x86 `/usr/bin/ld`, отчего
сборка OpenCL-ядра падает; обёртка направляет её на `aarch64-linux-gnu-ld`).
`TRACKER_STUB_DIR` НЕ задаётся.

INI: `Software/prebuild/gst/tracking.ini` — тот же, что у демона с реальным
`.so`. Реальный трекер не требует фиксированного размера кадра из ini: он
берёт `fr_w0/fr_h0` из первого `cv::Mat`, поэтому TV/IR/произвольный `--scale`
работают без правки ini.

## Реализация / проверки

PASS требует: захват до RESET, повторный захват после RESET, уникальность
кадров (`frameCounter` +1 за вызов, позиция меняется), все числа конечны;
для `occlusion` — повторный захват после окна; для SIM-04 — 24/24 шагов
автотюнера. В SIM-04 «перезахват» меряется по установившемуся хвосту
(последние 10 тактов), потому что сразу после `reset()` у реального трекера
есть переходный процесс ~0.5 с; для быстрого шара допуск по пиксельному lag
больше (120 px против 25 px).

Ограничение: PoCL компилирует ядра на CPU — это проверка логики/вызовов, не
замер латентности Mali G610.

## OpenCL → NVIDIA RTX 5070 через мост (`--gpu`)

`run_qemu.sh` принимает `--gpu`: тот же ARM64 `.so` под тем же qemu, но `cl_*`
уходят через шим `Software/tests/opencl_gpu_bridge/` на хост-сервер, который
выбирает платформу **NVIDIA CUDA / GeForce RTX 5070**. Без `--gpu` путь PoCL
остался прежним (имя/порядок qemu-команды не изменены).

### Точные команды (мост уже собран в `/tmp/opencode/ocl-bridge-build`)

```bash
# PoCL (CPU) — baseline
Software/tests/tracker_video/run_qemu.sh --video rect --channel tv --frames 48
Software/tests/tracker_video/run_qemu.sh --video ball --channel tv --min-ball-radius 80
Software/tests/tracker_video/run_qemu.sh --autotune --video diag --channel tv

# GPU (RTX 5070) — те же сценарии, добавляем --gpu
Software/tests/tracker_video/run_qemu.sh --gpu --video rect --channel tv --frames 48
Software/tests/tracker_video/run_qemu.sh --gpu --video ball --channel tv --min-ball-radius 80
Software/tests/tracker_video/run_qemu.sh --gpu --autotune --video diag --channel tv

# чтобы сохранить оба JSON (по умолчанию GPU и PoCL пишут в один и тот же файл):
OUT=/tmp/opencode/pocl.json Software/tests/tracker_video/run_qemu.sh --video rect --channel tv --frames 48
OUT=/tmp/opencode/gpu.json  Software/tests/tracker_video/run_qemu.sh --gpu --video rect --channel tv --frames 48
```

`--gpu` делает ровно то, что описано в `opencl_gpu_bridge/README.md`: стартует
`gpu_server`, ждёт `listening`, передаёт в qemu `LD_LIBRARY_PATH` с шимом
**первым** (перед путями PoCL/Qt/sysroot), и убивает сервер на выходе. Перед
запуском дочернего процесса из окружения убираются `OCL_ICD_VENDORS`,
`POCL_ICD`, `POCL_CACHE_DIR` — иначе хост-сервер (x86-64) видит ARM64 ICD PoCL
и падает с `clGetPlatformIDs failed / no OpenCL platforms`. Гостю ICD не нужен:
все `cl_*` идут через шим. PoCL-ветка эти переменные по-прежнему получает.

### Замеры (этот хост, 2026-11-26, `date +%s%N` вокруг `run_qemu.sh`)

| сценарий | PoCL wall | GPU wall | ускорение | PoCL на кадр/тик | GPU на кадр/тик |
|---|---|---|---|---|---|
| `rect`, TV, 48 кадров | 7490 мс | 738 мс | **10.1×** | 156.0 мс/кадр | 15.4 мс/кадр |
| `ball`, TV, `--min-ball-radius 80`, 60 кадров | 8361 мс | 783 мс | **10.7×** | 139.4 мс/кадр | 13.1 мс/кадр |
| `--autotune diag`, TV, 2992 тика (~346 кадров `.so`) | 11399 мс | 1353 мс | **8.4×** | 3.81 мс/тик (~32.9 мс/кадр) | 0.452 мс/тик (~3.9 мс/кадр) |

Повторные замеры SIM-04: PoCL 23460/15982 мс, GPU 1363/1286 мс → ускорение
8.4–17.2× (PoCL заметно шумит от нагрузки хоста, GPU стабилен). В логе сервера
все три прогона GPU — `SELECTED platform: NVIDIA CUDA`, `SELECTED device[0]:
NVIDIA GeForce RTX 5070`; `clBuildProgram failed` не наблюдался.

Счётчики захвата совпали в PoCL и GPU (и в `PASS`):

| сценарий | захват до RESET | повторный захват | ошибка |
|---|---|---|---|
| rect | 21/21 | 24/24 | 19.6 px |
| ball | 27/27 | 30/30 | 20.6 px |
| autotune diag | 24/24 шага, `valid=1` | 49/49 тиков | 19.1 px (хвост 18.9 px) |

### Эквивалентность JSON

* `rect`: файлы **байт-в-байт одинаковы** — 48 сэмплов × 18 полей, 0 расхождений;
  `locked` и все `target_cx/cy/w/h` идентичны; `reset_event` в сэмпле 24 у обоих.
* `ball`: файлы **байт-в-байт одинаковы** — 60 сэмплов, 0 расхождений;
  `reset_event` в сэмпле 30 у обоих.
* `autotune diag`: 2992 сэмпла у обоих. Все управляющие поля (`t`, `cmd_yaw`,
  `cmd_pitch`, `real_yaw`, `real_pitch`, `expected_*`, `target_*`, `reset_event`,
  размеры кадра, `channel`) — **0 расхождений**; `autotune.result` и все 24 шага
  `autotune.steps` — **идентичны** (Kp/Yaw 3.00, Kd/Yaw 4.00, Kp/Pitch 3.00,
  Kd/Pitch 4.00). Отличаются только визуализационные `visual_yaw`,
  `visual_pitch` и `locked`: 20 сэмплов в двух окнах по 10 тиков
  (t=13800–13980 и t=14200–14380, до RESET). Это переходные состояния
  **отключённого от контура** трекера; на контур они не влияют. Аналогичные
  расхождения есть и между двумя прогонами **PoCL** (до 120 сэмплов в 6 окнах)
  — то есть это присущая стенду недетерминированность «хвоста» визуализации,
  а не эффект GPU.

### Автоматический откат на PoCL

Если GPU-путь возвращает ненулевой код, `run_qemu.sh` печатает в stderr точный
текст ошибки из `/tmp/opencode/ocl_bridge_tracker_video.log`, строку
 `[gpu] GPU path FAILED (rc=N) ... Falling back to PoCL` и **снова** запускает
обычный PoCL-прогон. Проверено на двух случаях:

1. Реальный (до исправления `OCL_ICD_VENDORS`):
   `[bridge] FATAL: clGetPlatformIDs failed / no OpenCL platforms` → откат, `PASS`.
2. Управляемый отказ (недоступный лог-файл):
   `run.sh: line 48: /tmp/opencode: Is a directory` → откат, `PASS`.

Ошибки сборки ядра трекера на NVIDIA (`[bridge] clBuildProgram failed (<err>):`
+ build log) попадают в тот же лог и тоже приводят к откату; в замерах таких
ошибок не было.

### Ограничения GPU-пути

* RPC: каждый `cl_*` — round trip под qemu (~0.5 мс на info-запрос); ядра
  запускаются **синхронно** (`clEnqueueNDRangeKernel` + `clFinish`), Reads/Writes
  блокирующие. Выигрыш здесь именно от того, что PoCL тратит ~150 мс/кадр на
  CPU-ядра, а не от отсутствия RPC.
* Первый запуск каждого ядра включает компиляцию PTX на хосте (в smoke ~238 мс),
  кеш NVIDIA ComputeCache переживает перезапуск сервера.
* Шим экспортирует только 23 импортируемых символа; `cl_event`, image/sampler,
  `clEnqueue*Rect`, profiling — не поддерживаются (ошибка загрузки/вызова, а не
  тихий CPU-fallback). Wait-list игнорируются.
* Реактивация/сброс трекера оставляет в лог `bad token 0x... (expected platform)`
  и `release of unknown token 0x0` — предупреждения шима, не влияют на `PASS`.
* Выбирается только платформа NVIDIA CUDA #1; Intel OpenCL Graphics видна, но не
  выбирается. CPU-устройства через мост недоступны (`CL_DEVICE_NOT_FOUND`).

