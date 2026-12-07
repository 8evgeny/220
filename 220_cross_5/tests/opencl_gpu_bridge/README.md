# OpenCL → host NVIDIA GPU bridge for the ARM64 tracker (test-only)

Offloads OpenCL calls made by **the ARM64 `lib_trac_tmml_8_CL.so` running under
`qemu-user`** to the host NVIDIA GeForce RTX 5070. No x86 tracker build is used
anywhere: the tracker `.so` stays ARM64 and under qemu; only OpenCL API traffic
crosses to the x86-64 host server.

Everything here lives in `Software/tests/opencl_gpu_bridge/`. Production code,
`tracker_video`, the visualizer and existing tests are **not modified**.

## Architecture

```
 qemu-aarch64-static -L <sysroot> (ARM64 process)
   lib_trac_tmml_8_CL.so   (the real ARM64 tracker library, unmodified)
            │  cl* calls, 23 versioned symbols
            ▼
   libOpenCL.so.1  = arm_shim/cl_arm_shim.c  (ARM64, built by aarch64-linux-gnu-gcc)
            │  compact binary RPC (protocol.h)
            │  AF_UNIX abstract socket "goen220_ocl_bridge_v1"
            │  fallback: /tmp/goen220_ocl_bridge.sock  (OCLB_FORCE_PATH=1)
            ▼
   gpu_server = host_server/gpu_server.c  (x86-64, host gcc + OpenCL ICD loader)
            │  token table (uint64 handles) + real cl_* objects
            ▼
   NVIDIA CUDA ICD, Platform #1 → NVIDIA GeForce RTX 5070
```

Frames are `[magic 'OCLB'][kind][seq][len][payload]`; integers are little-endian,
blobs are u64-length-prefixed. The shim caches one persistent connection
(guarded by a mutex) and reconnects if the server goes away. The server serves
many requests per connection and is single-threaded.

Opaque OpenCL handles are **host-minted uint64 tokens** (`0x4F4C............`)
stored in the pointer-sized `cl_*` types on the ARM side. The host maps them to
real `cl_context`, `cl_program`, `cl_kernel`, `cl_mem`, `cl_command_queue`,
`cl_device_id`, `cl_platform_id`. `clSetKernelArg` translates 8-byte `cl_mem`
arguments back to the real memory object; other arguments are passed as raw
bytes.

**Execution choice:** kernels are run *synchronously* at
`clEnqueueNDRangeKernel` — the host calls `clEnqueueNDRangeKernel` and then
`clFinish` before replying. `clEnqueueReadBuffer`/`WriteBuffer` are forced
blocking. With the tracker's single in-order queue this preserves ordering and
avoids modelling `cl_event` lifetime across RPC. It costs one round trip per
kernel, but no asynchronous bookkeeping is needed.

## Build

```bash
cmake -S Software/tests/opencl_gpu_bridge \
      -B /tmp/opencode/ocl-bridge-build \
      -DBRIDGE_BUILD_DIR=/tmp/opencode/ocl-bridge-build
cmake --build /tmp/opencode/ocl-bridge-build -j
```

Targets:

* `opencl_arm_shim` → `/tmp/opencode/ocl-bridge-build/libOpenCL.so.1` (ARM64)
* `gpu_server` → `/tmp/opencode/ocl-bridge-build/gpu_server` (host)
* `bench_gpu` → `/tmp/opencode/ocl-bridge-build/bench_gpu` (host profiler)
* `bench_mali_arm` → `/tmp/opencode/ocl-bridge-build/bench_mali` (aarch64 on-board profiler)
* `smoke_test_arm` → `/tmp/opencode/ocl-bridge-build/smoke_arm` (ARM64)

`run.sh` builds these on demand if they are missing.

## On-board Mali benchmark (cross-build → ssh → run)

`bench_mali.c` is the ARM64 counterpart of `bench_gpu.c`: identical kernels
and shapes (1M vecAdd, 512×512 tiled matmul). The clean run uses
`OCLB_MALI_WARMUP=100 OCLB_MALI_ITERS=40` (100 warmup + 40 measured launches per
process, 3 separate processes); defaults are 5 warmup / 40 measured.
It enumerates **all** OpenCL platforms/devices, selects the device whose name
contains `Mali`, reports platform/device name, CU count and clock from
`clGetDeviceInfo`, and times each launch with `CL_EVENT` profiling (host clock
fallback). It is a plain OpenCL client — no bridge, no RPC shim, and **no
platform-motion commands of any kind**.

One command does the whole cycle (it deliberately does NOT stop or start any
service — do that explicitly, see below):

```bash
MALI_RUNS=3 MALI_WARMUP=100 MALI_ITERS=40 \
  Software/tests/opencl_gpu_bridge/measure_mali.sh
```

`MALI_RUNS` separate processes are used so drift between invocations is visible;
the script polls GPU clock, DDR (DMC) clock and thermal zones during the run and
aggregates median/min/max/stddev plus per-run medians into
`mali_measurement/bench_mali_clean.json`.

It stages the board's guest `libOpenCL.so.1.0.0` + CL headers via `scp` into
`/tmp/opencode/ocl-bridge-build/mali-sysroot`, cross-compiles with
`aarch64-linux-gnu-gcc` linked against that staged loader, copies `bench_mali`
to the board, runs it via ssh, and fetches raw JSON/log into
`/tmp/opencode/ocl-bridge-build/mali_measurement/`.

Equivalent manual commands (all paths exact):

```bash
B=/tmp/opencode/ocl-bridge-build
S=$B/mali-sysroot
BOARD=khadas@192.168.1.95

# 1) stage guest libOpenCL + headers from the board
mkdir -p $S/usr/lib/aarch64-linux-gnu $S/usr/include/CL
scp -o BatchMode=yes $BOARD:/usr/lib/aarch64-linux-gnu/libOpenCL.so.1.0.0 \
    $S/usr/lib/aarch64-linux-gnu/
scp -o BatchMode=yes $BOARD:/usr/include/CL/cl.h $S/usr/include/CL/
scp -o BatchMode=yes $BOARD:/usr/include/CL/cl_platform.h $S/usr/include/CL/

# 2) cross-build (aarch64 ELF, links staged libOpenCL.so.1, NOT the x86 ICD)
cmake -S Software/tests/opencl_gpu_bridge -B $B \
  -DBRIDGE_BUILD_DIR=$B -DMALI_SYSROOT=$S
cmake --build $B --target bench_mali_arm -j$(nproc)
file $B/bench_mali        # ELF 64-bit LSB pie executable, ARM aarch64

# 3) run ON THE BOARD (read-only OpenCL benchmark)
scp -o BatchMode=yes $B/bench_mali $BOARD:/tmp/bench_mali
ssh -o BatchMode=yes $BOARD 'chmod +x /tmp/bench_mali && \
  /tmp/bench_mali > /tmp/bench_mali.json 2> /tmp/bench_mali.log'
ssh -o BatchMode=yes $BOARD 'cat /tmp/bench_mali.log'
scp -o BatchMode=yes $BOARD:/tmp/bench_mali.json /tmp/opencode/bench_mali.json

# 4) inspect raw samples
jq '.kernels' /tmp/opencode/bench_mali.json
```

The Mali ICD prints `arm_release_ver: ...` to stdout before the JSON; the
helper script strips that banner, so its saved `bench_mali.json` is strict JSON.

### Clean-measurement conditions (daemon stopped) and service restart

The first measurement was contaminated by a running daemon and ISP server:
matmul drifted 15.6 → 29.7 ms and vecAdd had two regimes (0.58 / 2.1 ms).
For the clean numbers **both** `qgst-goen220` and `isp-goen220`
(`vlx_isp_server`) were stopped; `pgrep -x qgst-goen220` and
`pgrep -x vlx_isp_server` returned nothing for the whole run. GNOME/gdm was
left running (unrelated service), `uptime` load average ≈ 1.8–2.0. GPU clock
was 300 MHz when idle and 1 GHz during the run (`simple_ondemand`), DMC clock
528–2112 MHz, thermal zone1 33.3–35.2 °C, zone4 32.4–34.2 °C.

```bash
BOARD=khadas@192.168.1.95

# stop for measurement (ISP is an unrelated service: stopped only for the benchmark)
ssh -o BatchMode=yes $BOARD 'pgrep -a -x qgst-goen220; pgrep -a -x vlx_isp_server'
ssh -o BatchMode=yes $BOARD 'sudo systemctl stop qgst-goen220.service isp-goen220.service; \
  sudo pkill -x qgst-goen220 || true; sudo pkill -x vlx_isp_server || true; \
  pgrep -a -x qgst-goen220 || echo NO_DAEMON; \
  pgrep -a -x vlx_isp_server || echo NO_ISP; uptime'

# ... run MALI_RUNS=3 MALI_WARMUP=100 MALI_ITERS=40 measure_mali.sh here ...

# restart both services
ssh -o BatchMode=yes $BOARD 'sudo systemctl start isp-goen220.service qgst-goen220.service; \
  sleep 8; systemctl is-active qgst-goen220.service isp-goen220.service; \
  pgrep -a -x qgst-goen220; pgrep -a -x vlx_isp_server'
```

The board binary is the OLD one (no automatic stabilization on GSP link), so
after restart send `STAB_EN` (CODE `0x0021`, DST `0x0103`, `PAYLOAD[0]=1`) once
the GSP link is up and verify it in the journal:

```bash
ssh -o BatchMode=yes $BOARD 'python3 -c "
import socket, struct
p = bytearray(516)
struct.pack_into(\"<HHBBHHHH\", p, 0, 0, 0x0100, 0, 0, 0, 0x0103, 126, 0x0021)
p[16] = 1
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.sendto(bytes(p), (\"127.0.0.1\", 52516))
print(\"STAB_EN sent\")
"'
ssh -o BatchMode=yes $BOARD 'sudo journalctl -u qgst-goen220 --since "-3 min" --no-pager | \
  grep -E "Связь с ГироПлатформой: Установлена|STAB EN:  STAB_ON|setMode.*Stabilization" | tail -10'
```

`STAB_EN` only enables stabilization (it is not a motion command); no
`setpos`/speed/AUTOTUNE command is sent at any point.

Observed after this measurement (board clock 2026-10-05 10:18–10:20):
`qgst-goen220.service` active, MainPID **37995** (`/home/khadas/qt_projects/
qgst-goen220/qgst-goen220`), `isp-goen220.service` active (vlx_isp_server PID
38330), `pgrep -x qgst-goen220` returns 37995. The journal shows GSP link
`Установлена`, then `STAB EN: "STAB_ON"` followed by `setMode(...)
Stabilization`. The restart was performed concurrently by another session on
the board; STAB_EN was re-sent here at 10:20:30 and the PIDs/log lines verified.

## Verify

```bash
# Starts server, runs ARM smoke under qemu with shim FIRST on LD_LIBRARY_PATH,
# stops server.
BRIDGE_BUILD_DIR=/tmp/opencode/ocl-bridge-build \
  Software/tests/opencl_gpu_bridge/run.sh --smoke
```

Observed (this host, 2026-11-26):

```
[bridge] SELECTED platform: NVIDIA CUDA (OpenCL 3.0 CUDA 13.0.84)
[bridge] SELECTED device[0]: NVIDIA GeForce RTX 5070
PLATFORM[1/1]: NVIDIA CUDA (size_ret=12)
DEVICE[1]: NVIDIA GeForce RTX 5070
ELAPSED: ~3.17 ms
RESULT: PASS (bridge reached NVIDIA CUDA)
```

For comparison, the same ARM smoke with the existing PoCL ICD and **no shim**
(source `/tmp/opencode/pocl_icd_arm64/env.sh`, `qemu-aarch64-static -L "$SYSROOT"
smoke_arm`):

```
PLATFORM[1/1]: Portable Computing Language (size_ret=28)
DEVICE query: err=-1 n=0 (non-fatal)      # PoCL exposes CPU only
ELAPSED: ~193–197 ms
```

So the smoke is roughly **60× faster** through the bridge, and — more
importantly — reports `NVIDIA CUDA` / `RTX 5070` instead of PoCL.

Additional validation performed (not part of the smoke target):

* A full kernel pipeline (context with `CL_CONTEXT_PLATFORM`, two buffers,
  `clCreateProgramWithSource`, `clBuildProgram`, `clCreateKernel`, two
  `clSetKernelArg` calls with memory-object tokens, NDRange, blocking read)
  executed `b[i] = a[i] + 1` for 1024 ints on the RTX 5070 and returned
  `CHECK: PASS (0 bad)` in ~238 ms including PTX compilation.
* The real ARM tracker `.so` was `dlopen()`ed under qemu with this shim first on
  `LD_LIBRARY_PATH` and loaded successfully (`DLOPEN OK`) — all 23 versioned
  OpenCL imports resolve.
* `objdump -T libOpenCL.so.1` shows exactly the 23 required symbols with the
  required versions: 21 × `OPENCL_1.0`, 2 × `OPENCL_1.2`
  (`clReleaseDevice`, `clRetainDevice`).
* Both transports verified: abstract socket by default and
  `OCLB_FORCE_PATH=1` filesystem fallback.

## Running an arbitrary qemu command

```bash
BRIDGE_BUILD_DIR=/tmp/opencode/ocl-bridge-build \
Software/tests/opencl_gpu_bridge/run.sh \
  /usr/bin/qemu-aarch64-static -L "$SYSROOT" /path/to/arm64/binary ARGS...
```

`run.sh` prepends the shim directory to the caller's `LD_LIBRARY_PATH`, so any
PoCL / sysroot library paths you already set remain available for non-OpenCL
libraries but cannot intercept the `cl*` calls. Server stdout/stderr goes to
`/tmp/opencode/ocl_bridge_server.log` (`BRIDGE_SERVER_LOG` overrides).
`OCLB_VERBOSE=1` logs every RPC on the host side (NDRange lines also show
`native_ms` and `synth_extra_ms`). Performance mode is selected with
`OCLB_PERF_MODE=full|mali` (default `full`); see the section above.

The original PoCL path is unaffected: if you do not run `run.sh` (or do not put
the shim directory on `LD_LIBRARY_PATH`), qemu keeps using `libpocl` exactly as
before.

## Performance modes: `full` (default) vs `mali`

`gpu_server` reads `OCLB_PERF_MODE` once at startup and logs the active mode
once, before it starts listening:

```
[bridge] perf_mode=full slowdown=off (native RTX 5070)
[bridge] perf_mode=mali slowdown=factor=106.0000,fixed=0us
```

* **`full` (default)** — **no synthetic slowdown whatsoever**. The NDRange path
  is the original `clEnqueueNDRangeKernel` + `clFinish` sequence; the only added
  work is a diagnostic `clock_gettime()`. Any `OCLB_GPU_SLOWDOWN` /
  `OCLB_SYNTH_DELAY_US` found in the environment is actively ignored, so stale
  shell settings cannot change functional-test results. `run.sh --full` also
  unsets them for the whole qemu child. All existing functional tests keep
  their measured 8–17× speedup.
* **`mali`** — after each NDRange completes and `clFinish` returns, the server
  waits `extra = (factor − 1) × native_ms + fixed_us / 1000` **before replying
  to the ARM client**. Kernel bytes, buffer bytes and return codes are
  untouched — only observed latency changes. `factor` comes from
  `OCLB_GPU_SLOWDOWN`; `OCLB_SYNTH_DELAY_US` is an additive absolute per-kernel
  delay (useful if on-board measurements show an unbounded ratio for very short
  kernels).

`run.sh --emulate` selects `mali` and, if no slowdown variable is set, reads
`slowdownFactor` from `gpu_profile.json` with `jq`. `run_qemu.sh --gpu` passes
`OCLB_PERF_MODE` through unchanged, so
`OCLB_PERF_MODE=mali Software/tests/tracker_video/run_qemu.sh --gpu ...` works.

### Which tests need which mode

| Test / scenario | Mode | Reason |
|---|---|---|
| SIM-01…05 functional checks | `full` | Correctness, capture/lock/reacquire logic; Mali timing would only slow them down |
| `tracker_video` functional runs (video variants, JSON equivalence) | `full` | Compare results, not wall time; keep the 8–17× speedup |
| `--autotune`, RESET / re-acquisition scenarios | `full` | Functional/state checks; native speed makes long sequences practical |
| Smoke (`run.sh --smoke`) | `full` | Platform/device/link check only |
| `bench_gpu` native characterization | `full` | Need the real RTX 5070 baseline |
| Any FPS / per-frame / per-kernel **timing** or convergence measurement | `mali` | Only mode in which the guest sees Mali-G610-like latency |
| `bench_gpu` convergence check | `mali` | Verify reported per-kernel ms ≈ measured Mali target (`gpu_profile.json`) |

> **Warning:** timing/FPS numbers collected in `full` mode are **meaningless for
> the RK3588 target** — they describe a much faster RTX 5070, not a Mali G610.
> Conversely, do not run long functional suites in `mali` mode: every kernel
> gets ~106× extra latency, so a 48-frame run takes ~106× longer in kernel time.

`bench_gpu` compares device event times; `gpu_server` applies the factor to its
host `clEnqueueNDRangeKernel`+`clFinish` window (a few microseconds longer), so
live guest latency can be a few percent above the table below.

### Profile and the measured Mali slowdown

`gpu_profile.json` contains **real board measurements** with source string
`"board measurement 2026-11-26 SERVICE STOPPED"`, from `bench_mali.c` running
natively on the Khadas RK3588: ARM Platform / `Mali-G610 r0p0`, 4 compute units,
1000 MHz, `clGetEventProfilingInfo`, 100 warmup + 40 measured launches in each
of 3 separate processes (120 raw samples per kernel). The earlier contaminated
run (daemon + ISP live, 3+20 launches) and the original 62× spec estimate are
both superseded.

| Kernel | RTX 5070 native (x86) | Mali-G610 clean median (SERVICE STOPPED) | min / max / stdev | Ratio |
|---|---|---|---|---|
| `vec_add_1m` (2.1 MFLOP) | 0.008160 ms | 0.601872 ms (3.484 GFLOPS) | 0.584608 / 0.933436 / 0.094818 ms | 73.758× |
| `matmul_512` (268 MFLOP) | 0.148992 ms | 15.663189 ms (17.138 GFLOPS) | 15.620544 / 15.824296 / 0.053559 ms | 105.128× |

Per-run medians: vecAdd 0.592229 / 0.667734 / 0.598500 ms; matmul 15.634840 /
15.649778 / 15.663918 ms — repeatable within a few percent once the GPU/DMC
DVFS has settled (the 100-launch warmup is essential; with only 5 warmups
vecAdd had 0.58 and 2.1 ms regimes).

Ratios differ because vecAdd is bandwidth-bound while matmul is compute-bound.
The larger ratio is chosen and rounded up (conservative, never under-slowing
the timing tests): **`slowdownFactor = 106.0`**, derived as
`15.663189 / 0.148992 = 105.128 → 106` using the **unchanged measured RTX
5070 numbers**. FP32 peak spec values remain in the file but are flagged
`"estimated": true` and are no longer used for the factor.

### Validation: native vs emulated per-kernel time

```bash
B=/tmp/opencode/ocl-bridge-build

# 1) native RTX 5070 baseline (full mode)
$B/bench_gpu > /tmp/opencode/bench_full.json

# 2) same kernels with the profile factor (mali mode)
OCLB_PERF_MODE=mali OCLB_GPU_SLOWDOWN=106 \
  $B/bench_gpu > /tmp/opencode/bench_mali_emulated.json

# 3) compare against the MEASURED Mali numbers in the profile
jq '{factor: .slowdownFactor,
     measured: .mali_g610.measured_kernel_ms}' \
   Software/tests/opencl_gpu_bridge/gpu_profile.json
```

Observed (medians; RTX 20 launches after 3 warmups, Mali 40 launches after 100
warmups × 3 processes, `clGetEventProfilingInfo`):

| Kernel | Native RTX (full) | Mali clean measured (board) | Emulated (`mali`, factor 106) | Convergence |
|---|---|---|---|---|
| `vec_add_1m` (2.1 MFLOP) | 0.008160 ms | 0.601872 ms | 0.864960 ms | +43.7 % (over-slow; conservative factor) |
| `matmul_512` (268 MFLOP) | 0.148992 ms | 15.663189 ms | 15.793152 ms | +0.83 % |

Effective throughput drops from ~257 / 1802 GFLOPS to ~3.5 / 17.1 GFLOPS
(measured on the board). With
`OCLB_PERF_MODE=full OCLB_GPU_SLOWDOWN=106` the reported numbers are identical
to the native baseline (the env var is ignored), confirming the default path
is unchanged.

## Why symbol versions matter

`nm -D lib_trac_tmml_8_CL.so` shows imports such as
`clGetPlatformIDs@OPENCL_1.0` and `clRetainDevice@OPENCL_1.2`. The dynamic
linker matches **both name and version**. A `libOpenCL.so.1` that exports
unversioned `clGetPlatformIDs` does not satisfy a `@OPENCL_1.0` reference — the
tracker fails to load. `arm_shim/cl_arm_shim.map` therefore defines two version
nodes (`OPENCL_1.0`, `OPENCL_1.2` inheriting from the former) and a `local: *;`
rule so helper symbols stay private. The 2 OpenCL 1.2 symbols are exactly the
two the tracker imports at that version.

## Limitations

* Only the 23 imported functions exist. Any other `cl*` symbol (images,
  samplers, `clEnqueue*Rect`, profiling, events, `clGetKernelInfo`, …) is not
  exported: you get a load/link error rather than silent CPU execution.
* RPC overhead: each call is a round trip under qemu (~0.5 ms for an info
  query). Fine for kernel launches; bad if the tracker issues thousands of
  tiny `clSetKernelArg`/`clEnqueueWriteBuffer` calls per frame. A future
  optimisation would batch calls or pass a shared-memory ring.
* `cl_event` is not supported: wait lists are ignored and `event` outputs are
  set to NULL. NDRange, reads and writes are made synchronous on the host.
* `clCreateBuffer` with a non-NULL `host_ptr` is implemented as
  `CL_MEM_COPY_HOST_PTR` (`CL_MEM_USE_HOST_PTR` is cleared): the host cannot
  coherently use a guest pointer.
* `clGetPlatformIDs` / `clGetDeviceIDs` expose only the selected NVIDIA
  platform and its GPU devices. Requesting CPU devices returns
  `CL_DEVICE_NOT_FOUND`.
* Build-program notification callbacks are ignored; build errors and logs are
  printed to the server log.
* `clRetainDevice` / `clReleaseDevice` use a synthetic reference count so
  guest releases cannot destroy a device the server still needs.
* The server is single-threaded and processes requests sequentially; a client
  that splits one OpenCL sequence across multiple connections is not supported
  (tokens live in the server process).
* The RTX 5070 kernel compilation happens in the host process; the first build
  of each kernel includes PTX compilation cost.

## Integrating with `Software/tests/tracker_video/run_qemu.sh` LATER

That script is intentionally **not modified** here. When ready, use it as a
template for a new script (or wrap it):

1. Build the bridge as above.
2. Before invoking qemu, start `gpu_server` and wait for it to bind.
3. Prepend the shim directory to `LD_LIBRARY_PATH`, i.e.
   `export LD_LIBRARY_PATH="$BRIDGE_BUILD_DIR:$LD_LIBRARY_PATH"` **after**
   `source $POCL_PREFIX/env.sh`. The shim must be first; PoCL/Qt/sysroot
   paths may remain after it for non-OpenCL libraries.
4. Run the same qemu command as `run_qemu.sh` (same `-L "$SYSROOT"`, the same
   real ARM tracker binary, the same INI/video arguments). Do **not** set
   `TRACKER_STUB_DIR`.
5. On exit, kill the server and restore the environment.

The tracker also needs its OpenCV/Qt runtime libraries; those come from the
existing `QT_STAGE` / sysroot paths. A `dlopen()` check with
`libopencv_video.so.406` preloaded confirmed the tracker `.so` loads with the
shim, so no x86 replacement is required. Expect the first tracker frame to be
slower because of kernel compilation; subsequent frames benefit from the GPU.

## Files

```
Software/tests/opencl_gpu_bridge/
├── CMakeLists.txt
├── README.md
├── protocol.h                 wire format + framing helpers (shared)
├── arm_shim/
│   ├── cl_arm_shim.c          ARM64 RPC stubs (23 exported functions)
│   └── cl_arm_shim.map        OPENCL_1.0 / OPENCL_1.2 version script
├── host_server/
│   ├── gpu_server.c           x86-64 NVIDIA platform selection + dispatcher
│   └── gpu_server.h           shared OCLB_PERF_MODE / slowdown helper
├── bench_gpu.c                x86-64 RTX 5070 kernel profiler (full|mali)
├── bench_mali.c               aarch64 on-board Mali kernel profiler (CL_EVENT)
├── measure_mali.sh            stage libOpenCL → cross-build → ssh → run → fetch JSON
├── gpu_profile.json           measured RTX numbers + MEASURED Mali-G610 numbers
├── smoke/smoke.c              ARM64 platform-name smoke test
└── run.sh                     server lifecycle + qemu launcher (--full/--emulate)
```
