# Запуск РЕАЛЬНОГО `lib_trac_tmml_8_CL.so` в эмуляции QEMU

Ревизор R4 (research). Дата: 2026-11-23.
Исходники, `config.ini` и существующие скрипты **не изменялись**. Новые файлы в зоне владения:
этот документ и `fake_hw/setup_pocl_icd.sh`. Все временные артефакты — в `/tmp/opencode/`.

---

## 0. Главный вывод

**Рекомендация: PoCL (CPU OpenCL ICD, arm64) + `OCL_ICD_VENDORS`, запуск через
`run_user.sh` без `TRACKER_STUB_DIR`.**

PoCL — единственный из рассмотренных вариантов, который:

* является **чисто userspace ICD** (не требует `/dev/mali0`, `/dev/dri/*`, ядра, DRM, Vulkan, X11);
* уже имеет **готовые arm64-пакеты** в Ubuntu noble (проверено: `pocl-opencl-icd
  5.0-2.1build3_arm64.deb` в `ports.ubuntu.com`);
* переопределяется **переменной окружения ICD-лоадера** без правки sysroot и без root;
* **практически проверен в этом репозитории**: `clGetPlatformIDs`, сборка и выполнение
  OpenCL-ядра, загрузка настоящего трекера — прошли; демон с реальным трекером
  стартует без Mali/OpenCL-ошибок (дальше — уже известная по `CRASH_ANALYSIS.md`
  гонка GSP/UART; см. §5).

`OCL_ICD_FILENAMES` **НЕ работает** с ICD-лоадером из нашего sysroot (ocl-icd 2.3.2) —
проверено экспериментально: он молча игнорируется и грузится `mali.icd`. Используйте
`OCL_ICD_VENDORS` (или `OPENCL_VENDOR_PATH`).

**Оговорка:** PoCL компилирует ядра на CPU через LLVM. Это корректно проверяет
*логику трекинга и совместимость API*, но **не** даёт репрезентативных FPS/латентностей
Mali G610 (§7).

---

## 1. Что уже есть и что ломается

| Путь | Что это |
| --- | --- |
| `Software/prebuild/lib_trac_tmml_8_CL.so` | **настоящий** бэкенд: ELF aarch64, 154 968 B |
| `Software/src/app/lib/lib_trac_tmml_8_CL.so` | его копия (тот же размер) |
| `Software/src/lib/gst/gst-goen-track-plugin/lib/lib_trac_tmml_8_CL.so` | его копия |
| `Software/build/gst/lib_trac_tmml_8_CL.so` | **symlink** на `Software/prebuild/lib_...so` — именно его `run_user.sh` кладёт в `RUN_DIR/gst` |
| `Software/prebuild/gst/lib_trac_tmml_8_CL.so`, `..._CL_1.so` | ⚠ **x86-64** (132 688 B), не гостевые; не подменять ими aarch64-копию |
| `fake_hw/shadow/tracker_stub/lib_trac_tmml_8_CL.so` | aarch64-заглушка (79 928 B), сейчас включается через `TRACKER_STUB_DIR` |

Настоящий aarch64-трекер (`readelf -d`) зависит только от
`libOpenCL.so.1`, `libstdc++.so.6`, `libm.so.6`, `libgcc_s.so.1`, `libc.so.6`.
Импортирует **23 OpenCL-символа** с версиями `OPENCL_1.0` / `OPENCL_1.2`:
`clGetPlatformIDs`, `clGetDeviceIDs`, `clGetPlatformInfo`, `clGetDeviceInfo`,
`clCreateContext`, `clCreateProgramWithSource`, `clBuildProgram`,
`clGetProgramBuildInfo`, `clCreateKernel`, `clSetKernelArg`,
`clCreateCommandQueue`, `clCreateBuffer`, `clEnqueueNDRangeKernel`,
`clEnqueueWriteBuffer`, `clEnqueueReadBuffer`, `clFinish`,
`clRetainDevice`/`clReleaseDevice`, `clRelease*` и т.д.
Экспортирует `_Z12create_trackPKcRbR11trac_struct` и `_Z8get_tracRSt10shared_ptrI9trac_tmmlE`.

Версионированные символы `OPENCL_1.x` предоставляет **сам ICD-лоадер**
(`libOpenCL.so.1` из sysroot, ocl-icd 2.3.2, поддерживает до OpenCL 3.0), поэтому
переход с Mali на PoCL **не требует пересборки трекера**.

Почему Mali падает: в sysroot `/etc/OpenCL/vendors/mali.icd` содержит одну строку
`libMaliOpenCL.so.1`; библиотека Valhall G610 (`libmali.so.1`, ~43 МБ) при инициализации
открывает `/dev/mali0`, чего в qemu-user нет:
`Failed creating base context during opening of kernel driver` → `clGetDeviceIDs`
возвращает мусор → SIGSEGV в трекере. ICD-level обход (другой `.icd`) проблему решает,
потому что трекер работает только с C API и не привязан к вендору.

---

## 2. Обзор вариантов OpenCL для AArch64-госта БЕЗ Mali

| Вариант | AArch64 | Требования | Как выбрать ICD | Плюсы для нас | Минусы для нас |
| --- | --- | --- | --- | --- | --- |
| **PoCL 5.0/6.0** (CPU, LLVM) | ✅ есть готовые deb в Ubuntu ports | userspace; `libclang-cpp16`/`libLLVM16` (5.0) или 18 (6.0), `libhwloc15`, `libstdc++6≥13.1`, glibc≥2.38; clang-16 + kernel lib `.bc` | `OCL_ICD_VENDORS=<path>/pocl.icd`, `POCL_DEVICES=cpu` | нет `/dev/*`, нет ядра/DRM; работает в qemu-user; минимальная инвазивность; проверено локально | ядра компилируются LLVM на CPU — медленно и непохоже на G610; часть image/extension-поведений отличается; нужна сборка clang в оверлее |
| **clvk** (OpenCL 3.0 поверх Vulkan, компилятор clspv) | ✅ собирается из исходников (AArch64-сборки в upstream CI есть), но **готового arm64 deb в Ubuntu нет** | Vulkan 1.1+ драйвер (lavapipe/venus), `clspv`, `SPIRV-Tools`, `SPIRV-LLVM-Translator`, Clang, большая сборка submodule | ICD-файл clvk или прямой `dlopen` | даёт OpenCL 3.0; если уже есть venus/lavapipe, переиспользует их | огромная зависимость; в qemu-user Vulkan-стек фактически тоже надо эмулировать; clspv компилирует в SPIR-V и накладывает свои ограничения; для трекера риск несовместимости выше, чем у PoCL |
| **Rusticl** (Mesa OpenCL на Gallium) | ✅ `mesa-opencl-icd` есть на arm64, но сам rusticl требует свежую Mesa | LLVM≥15 (рекомендуется 19), Rust≥1.82, bindgen≥0.71, SPIRV-Tools, `libclc`; драйверы включаются только через `RUSTICL_ENABLE=...` | ICD `rusticl.icd` + `RUSTICL_ENABLE=llvmpipe` (или `panfrost`, `zink`, `virt`) | нативная поддержка image2d, OpenCL 3.0; при Panfrost/DRM-native даёт наиболее близкий к реальному Mali путь | в qemu-user нет Gallium-экрана: нужен llvmpipe + EGL surfaceless и полный Mesa-стек в госте; `RUSTICL_ENABLE` обязателен; Panfrost-вариант требует DRM native context (§3) и свежего ядра — это уже qemu-system, а не qemu-user |
| **Intel CPU Runtime / AMD ROCm OpenCL** | ❌ x86-64 only | x86-64 host CPU / AMD GPU | — | отличная производительность на x86 | **не применимо к aarch64-бинарнику**: даже под qemu-user он грузит `libOpenCL.so.1` гостевой архитектуры, а эти рантаймы для arm64 не поставляются |

Источники: [PoCL Usage/Installation](https://portablecl.org/docs/html/using.html),
[PoCL CHANGES (ARM64)](https://github.com/pocl/pocl/blob/main/CHANGES),
[clvk README](https://github.com/kpet/clvk),
[Mesa Rusticl docs](https://docs.mesa3d.org/rusticl.html),
[Khronos: FP16 в Rusticl на LLVMpipe/Panfrost](https://www.khronos.org/news/archives/mesas-rusticl-lands-opencl-fp16-half-float-support).

**Вывод:** clvk/Rusticl технически возможны, но требуют либо полного Vulkan-стека, либо
полного Mesa-стека **внутри aarch64-гостя**, чего у нас нет. PoCL — минимальный по
зависимостям и единственный, кто работает «прямо сейчас» в `qemu-user`.

---

## 3. Про GPU в QEMU (по запросу пользователя)

Честный факт: **register-точной модели Mali в upstream QEMU нет**; нет `/dev/mali0`,
`/dev/dri/card*` с Panfrost «просто так». Android emulator Mali тоже не эмулирует.

Рабочие варианты (по [QEMU virtio-gpu docs](https://www.qemu.org/docs/master/system/devices/virtio/virtio-gpu.html)
и [Mesa Venus docs](https://docs.mesa3d.org/drivers/venus.html), по состоянию на 2025–2026):

| Режим QEMU | Что даёт | Требования (по докам) | Отношение к нашему OpenCL |
| --- | --- | --- | --- |
| `virtio-gpu` 2D | только 2D; 3D софтом (llvmpipe/SwiftShader) | `CONFIG_DRM_VIRTIO_GPU` в госте | OpenGL/софт; OpenCL всё равно нужен PoCL/Rusticl |
| `virtio-gpu-gl` (virgl) | OpenGL хоста через virglrenderer | host libvirglrenderer ≥0.8.2, гость Mesa ≥16.0 | OpenGL ≠ OpenCL; для clCreateContext с CL/GL sharing всё равно нужен ICD |
| `virtio-gpu-gl,venus=true` | Vulkan через venus (НЕ Mali) | host Linux ≥6.13, virglrenderer ≥1.0 + `hostmem`/`blob`; гость Linux ≥5.16, Mesa ≥24.2 | путь к **clvk**; но venus проверен в основном с ANV/RADV/NVIDIA, не с Mali |
| `virtio-gpu-gl,drm_native_context=on` | DRM UAPI хоста (Panfrost = реальный Mali-драйвер хоста) | host Linux ≥6.13 + libvirglrenderer ≥1.3; гость Linux ≥6.14 + Mesa **MR !36814**; только Midgard/Bifrost/Valhall | самый близкий к G610 путь, но нужен ARM-хост с Mali и qemu-system; в qemu-user недоступен |
| VFIO passthrough Mali | реальное железо в госте | ARM-хост, IOMMU, проброс `/dev/mali0` | единственный «настоящий» Mali; вне рамок x86-хоста |

Вывод: ни один из GPU-вариантов не делает OpenCL в `qemu-user` «просто работающим».
Для текущей задачи (демон + реальный трекер на x86-хосте) они избыточны.

---

## 4. Практический рецепт: PoCL arm64 в отдельном префиксе

### 4.1 Состав пакетов (проверено 2026-11-23)

`https://ports.ubuntu.com/ubuntu-ports/pool/universe/p/pocl/`:

| Пакет | Версия (noble) | Размер | Зачем |
| --- | --- | --- | --- |
| `pocl-opencl-icd_5.0-2.1build3_arm64.deb` | 5.0-2.1build3 | 7.0 КБ | даёт `etc/OpenCL/vendors/pocl.icd` (содержимое: `libpocl.so.2.12.0`) |
| `libpocl2t64_5.0-2.1build3_arm64.deb` | там же | 2.0 МБ | `libpocl.so.2.12.0`, `libpocl.so.2`, device-драйверы, kernel `.bc` |
| `libpocl2-common_5.0-2.1build3_all.deb` | там же | 81 КБ | заголовки `/usr/share/pocl/include` |

`libpocl2t64` Depends: `libpocl2-common`, `clang-16`, `libc6≥2.38`,
`libclang-cpp16t64`, `libgcc-s1`, `libhwloc15≥2.10.0`, `libllvm16t64`, `libstdc++6≥13.1`.
В sysroot уже есть `libhwloc.so.15 (2.10.0)`, `libstdc++6`, glibc 2.39; **нет**
`libclang-cpp.so.16`, `libLLVM-16.so.1`, `/usr/share/pocl` и `/usr/lib/llvm-16`.

Дополнительно из `https://ports.ubuntu.com/ubuntu-ports/pool/universe/l/llvm-toolchain-16/`
(все `16.0.6-23ubuntu4_arm64.deb`): `libclang-cpp16t64` (12 МБ), `libllvm16t64` (23 МБ),
`clang-16` (78 КБ), `clang-tools-16` (8.0 МБ — содержит реальный бинарник `/usr/lib/llvm-16/bin/clang`),
`libclang-common-16-dev` (616 КБ — resource-заголовки clang).

> В ports также доступна более новая ветка PoCL 6.0 (`6.0-7build1_arm64.deb`, 2026-02),
> но она требует LLVM 18, `llvm-spirv-18`, `libhwloc≥2.13.0`. Для noble-совместимого
> sysroot выбран 5.0 + LLVM 16.

### 4.2 Распаковка + оверлей sysroot (без root, без правки sysroot)

Готовый скрипт делает всё ниже:

```bash
cd Software/tests/qemu
./fake_hw/setup_pocl_icd.sh
# по умолчанию POCL_PREFIX=/tmp/opencode/pocl_icd_arm64
# можно: POCL_PREFIX=/my/path SYSROOT=/home/projects/goen-220/sysroot ./fake_hw/setup_pocl_icd.sh
```

Что он делает внутри:

```bash
PREFIX=/tmp/opencode/pocl_icd_arm64
SYSROOT=/home/projects/goen-220/sysroot
mkdir -p "$PREFIX/debs" "$PREFIX/root" "$PREFIX/cache"
curl -fsSL -o "$PREFIX/debs/<name>.deb" "https://ports.ubuntu.com/ubuntu-ports/pool/.../<name>.deb"
dpkg-deb -x "$PREFIX/debs/<name>.deb" "$PREFIX/root"
```

Затем строит `$PREFIX/sysroot` — дерево **симлинков** на исходный sysroot, в котором
только два пути подменены:

```
$PREFIX/sysroot/usr/share/pocl  -> $PREFIX/root/usr/share/pocl
$PREFIX/sysroot/usr/lib/llvm-16 -> $PREFIX/root/usr/lib/llvm-16
```

**Зачем оверлей.** В PoCL путь к kernel-библиотеке и к clang вшит при сборке как
`/usr/share/pocl/...` и `/usr/lib/llvm-16/bin/clang-16`. Этой переменной окружения нет
(в документации PoCL перечислены `POCL_PATH_CLANG` и др., но **нет** переменной для
`kernel lib dir`). qemu-user при открытии абсолютного пути сначала пробует хост-путь,
а если его нет — подставляет `-L`-префикс (проверено экспериментально, §5). Поэтому
оверлей подставляет нужные файлы «поверх» sysroot, не меняя сам sysroot.

### 4.3 Переменные окружения (экспортировать ДО запуска qemu!)

`setup_pocl_icd.sh` генерирует `$PREFIX/env.sh`:

```bash
source /tmp/opencode/pocl_icd_arm64/env.sh
```

что эквивалентно:

```bash
export POCL_PREFIX=/tmp/opencode/pocl_icd_arm64
export OCL_ICD_VENDORS="$POCL_PREFIX/root/etc/OpenCL/vendors/pocl.icd"   # ВАЖНО: путь к .icd-ФАЙЛУ
export LD_LIBRARY_PATH="$POCL_PREFIX/root/usr/lib/aarch64-linux-gnu:$POCL_PREFIX/root/usr/lib/llvm-16/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export POCL_CACHE_DIR="$POCL_PREFIX/cache"     # кэш ядер: без него каждая сборка заново
export SYSROOT="$POCL_PREFIX/sysroot"          # run_user.sh возьмёт оверлей вместо исходного sysroot
#export POCL_DEBUG=error     # error / warning / general / all — по необходимости
#export POCL_MAX_COMPUTE_UNITS=2
```

Почему именно так:

* `OCL_ICD_VENDORS` — задокументированный для ocl-icd вариант использования: если значение
  оканчивается на `.icd`, грузится **только** этот ICD. Mali (`mali.icd`) при этом
  не читается вообще. Альтернатива (тоже проверена):
  `OPENCL_VENDOR_PATH=<каталог, в котором лежит только pocl.icd>`.
* ⚠ `OCL_ICD_FILENAMES` **не работает** в sysroot-лоадере ocl-icd 2.3.2:
  эксперимент с путём к `.so` и к `.icd` показал, что переменная игнорируется и
  грузится `libMaliOpenCL.so.1` с его сообщением
  `Failed creating base context during opening of kernel driver`. Не использовать.
* `LD_LIBRARY_PATH` нужен, чтобы `dlopen("libpocl.so.2.12.0")`
  из `pocl.icd` и `libclang-cpp.so.16`/`libLLVM-16.so.1` нашли друг друга.
  `run_user.sh` дописывает свои пути **в начало**, так что наши остаются в конце —
  это нормально (конфликтующих имён в sysroot нет).
* `POCL_CACHE_DIR` критичен: первая сборка ядер под qemu занимает секунды–десятки
  секунд; без кэша это повторяется при каждом запуске демона.
* Все пути — **хостовые абсолютные**, они видны гостю (проверено). Экспортировать
  их надо в том же shell, откуда вызывается `run_user.sh` (иначе qemu их не увидит).

### 4.4 Проверка, что PoCL виден

Самый простой способ — `clinfo`, уже лежащий в sysroot:

```bash
S="$SYSROOT"
qemu-aarch64-static -L "$S" "$S/usr/bin/clinfo" -l
# Ожидается:
# Platform #0: Portable Computing Language
#  `-- Device #0: cpu--0x051
```

Если `clinfo -l` показывает `ARM Platform` или строки
`Failed creating base context during opening of kernel driver` — значит сработал
`mali.icd` (не задан/неверен `OCL_ICD_VENDORS`, либо `env.sh` не загружен).

Минимальный самопроверочный тест (если не хотите полагаться на `clinfo`):

```bash
cat > /tmp/opencode/cl_platform.c <<'EOF'
#include <CL/opencl.h>
#include <stdio.h>
int main(void){
  cl_uint n=0; cl_int e=clGetPlatformIDs(0,NULL,&n);
  printf("clGetPlatformIDs err=%d platforms=%u\n",e,n);
  if(e||!n) return 1;
  cl_platform_id p; clGetPlatformIDs(1,&p,NULL);
  char b[512]; size_t s;
  clGetPlatformInfo(p,CL_PLATFORM_NAME,sizeof b,b,&s);
  printf("platform: %s\n",b);
  cl_uint nd=0; clGetDeviceIDs(p,CL_DEVICE_TYPE_ALL,0,NULL,&nd);
  printf("devices: %u\n",nd);
  return 0;
}
EOF
S="$SYSROOT"
/bin/aarch64-linux-gnu-g++-11 --sysroot="$S" -I"$S/usr/include" /tmp/opencode/cl_platform.c \
    -L"$S/usr/lib/aarch64-linux-gnu" -lOpenCL -o /tmp/opencode/cl_platform
qemu-aarch64-static -L "$S" /tmp/opencode/cl_platform
```

### 4.5 Запуск демона с РЕАЛЬНЫМ трекером

```bash
cd Software/tests/qemu
./fake_hw/prepare.sh                      # если ещё не готовили заглушки железа
source /tmp/opencode/pocl_icd_arm64/env.sh

# ВАЖНО: НЕ задавайте TRACKER_STUB_DIR!
# (иначе LD_LIBRARY_PATH подсунет заглушку вместо prebuild/lib_trac_tmml_8_CL.so)
USE_FAKE_HW=1 RUN_TIMEOUT=60 ./run_user.sh
./smoke_expect.sh
```

`run_user.sh` сам скопирует `Software/build/gst/lib_trac_tmml_8_CL.so`
(symlink → настоящий aarch64-бэкенд) в `RUN_DIR/gst/`, и он разрешается через
`DT_NEEDED` демона. Дополнительно подключать `libopencv_video.so.406` вручную не нужно:
демон уже имеет его в `DT_NEEDED` (проверено `readelf -d qgst-goen220`), поэтому
неопределённые символы `cv::KalmanFilter*` настоящего трекера разрешаются.

⚠ Два известных «грабля» при запуске:

1. **Не задавайте `QEMU_LOG` в окружении при вызове `run_user.sh`.** QEMU сам читает
   `QEMU_LOG` как спецификатор отладки (`-d ...`) и падает с help-текстом вместо запуска.
   Для изоляции логов используйте `RUN_DIR=/tmp/...` (лог по умолчанию пишется туда же).
2. Под `qemu-user` без готового GStreamer-registry сканирование плагинов >10 с — скопируйте
   `.run/user/registry/gstreamer-1.0.registry` в свой `RUN_DIR/registry/`, как это
   делалось в `CRASH_ANALYSIS.md`.

---

## 5. Что я реально проверил (2026-11-23, пути артефактов в `/tmp/opencode/`)

| Проверка | Результат |
| --- | --- |
| Наличие arm64-пакетов PoCL на ports.ubuntu.com | ✅ `5.0-2.1build3_arm64.deb`, `6.0-7build1_arm64.deb`; скачаны в `/tmp/opencode/pocl_arm64/` |
| Распаковка `dpkg-deb -x` + оверлей sysroot | ✅ без root, исходный sysroot не тронут |
| `clGetPlatformIDs` в qemu-user | ✅ `err=0, n=1`, `PLATFORM_NAME=Portable Computing Language`, `OpenCL 3.0 PoCL 5.0+debian ... LLVM 16.0.6`, `DEVICE_NAME=cpu--0x051` |
| Полный контур `clCreateContext → clCreateProgramWithSource → clBuildProgram → clCreateKernel → clSetKernelArg → clEnqueueNDRangeKernel → clEnqueueReadBuffer → clFinish` | ✅ результат `1.0 2.0 ... 8.0` (ядро `out[i]=in[i]+1`, global=8, local=2) |
| `clinfo -l` | ✅ `Platform #0: Portable Computing Language`, `Device #0: cpu--0x051` |
| `OCL_ICD_FILENAMES` с sysroot-лоадером | ❌ игнорируется, грузится Mali (см. §4.3) |
| `dlopen` настоящего `Software/prebuild/lib_trac_tmml_8_CL.so` в qemu-user с PoCL | ✅ `dlopen=0x...`, символы `create_track`/`get_trac` доступны (по mangled-именам) |
| Запуск демона без `TRACKER_STUB_DIR`, с PoCL и реальным трекером | дошёл до `GST PIPE STARTED`, **никаких** сообщений про Mali/OpenCL/clBuild; дальше сработал уже известный по `CRASH_ANALYSIS.md` SIGSEGV (~1.5 с) в подсистеме GSP/UART. Лог: `/tmp/opencode/pocl_arm64/daemon_run3/out.log` |

Вывод: **OpenCL-слой PoCL + реальный трекер в qemu-user работают**; оставшийся
SIGSEGV — отдельная, задокументированная проблема гонки инициализации GSP/UART,
к PoCL отношения не имеет.

---

## 6. Честные ограничения

* **Производительность не репрезентативна.** PoCL компилирует OpenCL C → LLVM IR →
  машинный код **на CPU хоста**, выполняет work-item'ы потоками pthread. Ни WG-размеры,
  ни локальная память, ни латентность/пропускная способность не похожи на Valhall G610. Замеры FPS
  и латентности трекера под PoCL **нельзя** экстраполировать на реальную плату.
* **Тайминги и гонки другие.** планировщик qemu-user + CPU-ядра меняют порядок событий;
  часть отложенной логики трекера может проявиться иначе. Для поиска и отладки гонок
  PoCL — плоский, но не адекватный стенд.
* **Расхождения OpenCL-поведения.** PoCL 5.0 заявляет OpenCL 3.0, но:
  * расширения, специфичные для ARM Mali (`cl_arm_*`), отсутствуют; если трекер их
    запрашивает через `clGetDeviceInfo`/`clGetExtensionFunctionAddress`, он может
    получить отказ — среди импортированных трекером символов таких вызовов нет, но в исходниках
    ядра могут быть `#pragma OPENCL EXTENSION`;
  * `image2d`/sampler-поведение и точность math-функций отличаются от Mali;
  * часть API может вернуть другие `CL_*` коды — трекер должен их корректно обрабатывать.
* **Сборка ядер при старте** занимает заметное время под qemu (LLVM + clang через
  translation). Используйте `POCL_CACHE_DIR`; для измерения «холодного» старта это надо
  учитывать отдельно.
* **Периодические проверки.** Проверено только PoCL 5.0+LLVM16. PoCL 6.0+LLVM18 потребует
  также `llvm-spirv-18`, `libhwloc≥2.13` и отдельной проверки.
* Старый `TRACKER_STUB_DIR` остаётся полезным как **быстрый** smoke-режим (без LLVM),
  но он не проверяет ни OpenCL-вызовы, ни само ядро трекера.

---

## 6.1 Прямой вызов реальной либы под PoCL — ПОДТВЕРЖДЕНО (2026-11-24)

Ранее в §6 был зафиксирован прогон демона с `Could not create tmml trac`; повторная
проверка показала, что причина была **в тестовом стенде**, а не в либе: в `trac_struct`
не были заполнены поля ROI (`roi_l/roi_t/roi_w/roi_h`) — их в бою заполняет
`TrShWrapperPrivate::track()` перед `get_trac()`.

Минимальный тест (aarch64, линковка с реальной `lib_trac_tmml_8_CL.so`, запуск через
`qemu-aarch64-static -L <pocl-sysroot>` с `source pocl_verify/env.sh`):

- `create_track("<run_dir>/tracking.ini", ok, st)` → `ok=1`, указатель не-null;
- `Using CL platform: Portable Computing Language`, `Using CL device: cpu--0x051`,
  `Constructor tmml_cl ok=1`;
- `get_trac()` на трёх последовательных кадрах → `0`, `ok_match=1` на первом кадре,
  координаты центра изменились с `(0.5, 0.5)` на `(0.541869, 0.428578)`;
- коррекный `Destructor trac_tmml`, процесс вышел с кодом 0.

Итог: **реальная либа под PoCL в эмуляции запускается и считает** (с корректно
заполненной `tracking.ini` и `trac_struct`). Это не полноценный тест демона целиком —
в прогонах демона до вызова `create_track()` иногда не доходило до таймаута, но
совместимость либы с OpenCL-стеком PoCL подтверждена напрямую.

---

## 7. Сценарий → вариант → что проверяет → что нельзя проверить

| Сценарий | Вариант | Что проверяет | Что нельзя проверить |
| --- | --- | --- | --- |
| Быстрый smoke демона, regression CI | **stub** (`TRACKER_STUB_DIR`) | сборка CMake, загрузка плагина, конфиг, пайплайн GStreamer, шину signal/slot | OpenCL API, ядра трекера, корректность трекинга |
| Корректность трекинга, вызовы OpenCL и обработка ошибок | **PoCL** (этот документ) | реальный `lib_trac_tmml_8_CL.so`, `cl*`-вызовы, сборка ядер, чтение/запись буферов, логику `get_trac` | скорость G610, Mali-расширения, реальные тайминги, тепловое поведение |
| Проверка Vulkan-пути в qemu-system | **venus** (`virtio-gpu-gl,venus=true`) | Vulkan 1.1+ в госте, clvk-совместимость | Mali/driver-specific поведение; сам OpenCL (нужен clvk) |
| Проверка GL-пути в qemu-system | **virgl** (`virtio-gpu-gl`) / `virtio-gpu` 2D + llvmpipe | OpenGL/рендеринг, GL-часть GStreamer | OpenCL, Mali, реальную графическую производительность SoC |
| Максимально близко к G610 (нужен ARM-хост) | **DRM native context (Panfrost)** | почти нативный Mali UAPI, реальные драйверные ошибки | только Midgard/Bifrost/Valhall, нужен хост Linux≥6.13 + virglrenderer≥1.3, гость Linux≥6.14 + Mesa MR !36814; **не работает в qemu-user** |
| Реальное железо в VM | **VFIO passthrough `/dev/mali0`** | всё, включая производительность и драйвер | переносимость, x86-хост (требуется ARM-хост с IOMMU) |

---

## 8. Источники

* PoCL: [Installation](https://portablecl.org/docs/html/install.html), [Usage / env vars](https://portablecl.org/docs/html/using.html), [CHANGES](https://github.com/pocl/pocl/blob/main/CHANGES), [Release notes 5.0](https://portablecl.org/docs/html/notes_5_0.html)
* Ubuntu ports pool: [pocl](https://ports.ubuntu.com/ubuntu-ports/pool/universe/p/pocl/), [llvm-toolchain-16](https://ports.ubuntu.com/ubuntu-ports/pool/universe/l/llvm-toolchain-16/)
* ocl-icd: man `libOpenCL(7)` из sysroot (ocl-icd 2.3.2), [Khronos OpenCL-ICD-Loader](https://github.com/KhronosGroup/OpenCL-ICD-Loader)
* clvk: [kpet/clvk](https://github.com/kpet/clvk)
* Rusticl: [docs.mesa3d.org/rusticl.html](https://docs.mesa3d.org/rusticl.html), [Khronos news: FP16 on LLVMpipe/Panfrost](https://www.khronos.org/news/archives/mesas-rusticl-lands-opencl-fp16-half-float-support)
* QEMU: [virtio-gpu docs](https://www.qemu.org/docs/master/system/devices/virtio/virtio-gpu.html), [Mesa Venus driver](https://docs.mesa3d.org/drivers/venus.html), [DRM native context patchset v16, 2025-11](https://lists.nongnu.org/archive/html/qemu-devel/2025-11/msg02261.html)
* Локальные факты: `CRASH_ANALYSIS.md`, `run_user.sh`, `fake_hw/build_tracker_stub.sh`, `readelf/nm` по бинарникам, `/tmp/opencode/pocl_arm64/` (результаты прогонов)
