# CPU performance emulation (host x86 → RK3588)

This directory makes synthetic timings taken under `qemu-user` on the x86 host
comparable to timings on the RK3588 board. It is **performance equivalence**,
not functional emulation: no ARM behaviour is changed.

**Two explicit modes. The default is `full` (no throttling) so that every
existing functional test stays fast. Timing tests must opt in to `rk3588`.**

| Mode | Set with | Effect |
|------|----------|--------|
| `full` (DEFAULT) | `GOEN_PERF_MODE=full` or `--full` | Native host speed: no affinity change, no quota, no signals. `exec` only. |
| `rk3588` | `GOEN_PERF_MODE=rk3588` or `--emulate` / `--rk3588` | Pin to one host core + throttle the duty cycle so compute rate ≈ RK3588. |

## Which tests need which mode

| Test / scenario | Mode | Why |
|-----------------|------|-----|
| Timing, latency, throughput, benchmark, CPU/energy/FPS-vs-time measurements | **`rk3588`** | Numbers must reflect board CPU speed, otherwise they are meaningless. |
| SIM-01 … SIM-05 smoke/functional runs | **`full`** | Correctness only; no wall-clock assertions. |
| `tracker_video` variants (`rect`, `circle`, TV/IR, different channels) | **`full`** | Video/decoder variants test functionality, not rate. |
| Autotune (SIM-04), reset / re-acquire logic | **`full`** | These depend on timeouts; artificially slowing them changes test duration, not correctness. |
| GUI, SettingsManager, CMD parser, unit tests, integration tests | **`full`** | No performance model needed. |
| Any test that asserts a *duration* against a board budget | **`rk3588`** | Only here is the slow-down wanted. |

> **WARNING:** running a timing/benchmark test in `full` mode produces
> meaningless numbers (the development host's idle core is ~2.47× faster than
> the **measured, clean** board rate in `profile.json`, and qemu adds its own
> translation overhead). Conversely, running functional tests in `rk3588` mode
> only makes them slower; it does not improve coverage.

Every run prints exactly one startup line to stderr, e.g.:

```
[perf] mode=rk3588 profile=/.../perf_emulation/profile.json estimated=false
```

## 1. Build the benchmark (host + aarch64)

```bash
cd Software/tests/perf_emulation
make                                   # -> ./bench_cpu (host x86) + ./bench_cpu_arm64 (static ARM64)
make CROSS=aarch64-linux-gnu-          # same, with the cross prefix stated explicitly

# or directly:
gcc -O2 -std=c11 -ffp-contract=off -fno-fast-math -o bench_cpu bench_cpu.c
aarch64-linux-gnu-gcc -O2 -std=c11 -ffp-contract=off -fno-fast-math -static -o bench_cpu_arm64 bench_cpu.c
```

`-ffp-contract=off -fno-fast-math` are required: they guarantee that x86 and
ARM produce the same IEEE-754 result. The printed `checksum` must be identical
for the same iteration count on both architectures.

## 2. Measure the host (fresh, effectively idle)

```bash
taskset -c 0 ./bench_cpu 20000000
# ops_per_sec=...   checksum=0x4f83464fbf795ecb
```

Pin to the same core that `rk3588` mode uses (`PERF_CPU`, default 0). On this
host an unpinned run is ~13 % slower than a pinned one, which would bias the
calibration. Idle conditions before the 2026-11-26 run: `load average
2.79 3.14 2.71`, `top` = 88.9 % idle / 8.4 % user; an unrelated desktop app was
using ~236 % CPU but on other cores, and core-0 runs varied by <0.07 %.

```
3704730296, 3705561092, 3703812418, 3703875081, 3703370009
median = 3703875081   mean = 3704269779
```

`profile.json` now stores this measured median as `host_ops_per_sec`, with
`host.measured=true`, `host.example_value=false` and
`host.cpu_model="Intel(R) Core(TM) Ultra 9 285K"`. The old `3.8e9` was an
unmeasured example value and is superseded. All five runs share the board's
checksum, so the work definition is identical on both architectures.

## 3. Measure the board CLEAN (2026-11-26), then fill the profile

### 3.0 Board topology (8 cores, big.LITTLE)

`/proc/cpuinfo` on the board:

* `cpu0-3`: `CPU part : 0xd05` → **Cortex-A55** (little), 1.800 GHz
* `cpu4-7`: `CPU part : 0xd0b` → **Cortex-A76** (big), 2.304 GHz

`profile.json` stores this explicitly as
`topology: {a76:[4,5,6,7], a55:[0,1,2,3], cores:8}`.
`target_ops_per_sec` is deliberately **one A76 core** (`taskset -c 4`) so that
it matches the single-threaded host bench.

### 3.1 Stop the daemon and the camera pipeline — no motion commands

The earlier measurement was **contaminated**: `qgst-goen220` used ~195 %
CPU and `vlx_isp_server` ~101 %, both with affinity 0-7. Both belong to the
camera pipeline and both were stopped for the clean run. Use `systemctl stop`
rather than a bare `kill -9`, because `qgst-goen220.service` has
`Restart=on-failure` (a SIGKILL would be respawned after 5 s).

```bash
ssh -o BatchMode=yes khadas@192.168.1.95
# record the dirty state first
pgrep -a -x qgst-goen220          # was PID 1139, ~215% CPU
pgrep -a -x vlx_isp_server        # was PID 2223, ~102% CPU
ps -eo pid,pcpu,comm --sort=-pcpu | head

sudo systemctl stop qgst-goen220.service
sudo systemctl stop isp-goen220.service
sleep 2
systemctl is-active qgst-goen220.service isp-goen220.service   # inactive / inactive
pgrep -a -x qgst-goen220 || echo NONE
pgrep -a -x vlx_isp_server || echo NONE
```

`vlx_isp_server` is supervised by `isp-goen220.service` →
`run_isp_server.sh` / `run_proc.sh`, so stopping the whole service is
necessary; killing the single process would only make the supervisor restart
it. Unrelated system services (e.g. `accounts-daemon`, ~18 % of one core) were
**not** stopped. No PID survived the clean stop, so `kill -9` was not needed;
if a stray PID had remained, `kill -9 <pid>` would have been the next step.

Verify idle before the bench (and wait ~2 s):

```bash
uptime
top -bn1 | head
head -10 /proc/stat
sleep 2
```

Observed: `load average 4.15 4.65 3.10` (decaying from the busy session),
`top`: 84.5 % idle, 11.9 % user, 2.4 % system; governor `performance`;
`cpu0=1800000 kHz`, `cpu4/cpu5=2304000 kHz`, `cpu6/cpu7=2256000 kHz`;
thermal zones `35153 36076 36076 36076 34230 34230 34230` m°C.

### 3.2 Run the benchmark

```bash
cd Software/tests/perf_emulation
sha256sum bench_cpu_arm64
# 03d53ae271bd804f224f47047ba78102e16972fc6a938012eeb8dbc9e3b2605e
scp -o BatchMode=yes bench_cpu_arm64 khadas@192.168.1.95:/tmp/bench_cpu_arm64
# on the board:
chmod +x /tmp/bench_cpu_arm64
for i in $(seq 1 7); do taskset -c 4 /tmp/bench_cpu_arm64 20000000; done   # PRIMARY A76
for i in $(seq 1 5); do taskset -c 0 /tmp/bench_cpu_arm64 20000000; done   # A55
for i in $(seq 1 5); do taskset -c 7 /tmp/bench_cpu_arm64 20000000; done   # A76 cross-check
for i in $(seq 1 5); do /tmp/bench_cpu_arm64 20000000; done                # unpinned
```

`bench_cpu` is **strictly single-threaded** (one serial integer/FP dependency
chain). It cannot use 4 threads by itself, so no fake multicore numbers are
reported: the cluster figures below come from **4/8 independent processes**,
one pinned per core, with their ops/sec summed.

```bash
# 4 x A76, three repetitions:
for rep in 1 2 3; do
  for c in 4 5 6 7; do (taskset -c $c /tmp/bench_cpu_arm64 20000000 > /tmp/p76_$c.txt) & done
  wait; cat /tmp/p76_*.txt
done
# all 8 cores, three repetitions (same loop with c in 0 1 2 3 4 5 6 7)
```

### 3.3 Results (every checksum `0x4f83464fbf795ecb`, identical to x86 host)

| Condition | Runs (ops/sec) | Median | Mean |
|-----------|----------------|--------|------|
| **A76, `taskset -c 4` (PRIMARY)** | 1496543919, 1496145089, 1498630156, 1497741686, 1498368178, 1497687939, 1496910278 | **1497687939** | 1497432464 |
| A76, `taskset -c 7` (cross-check) | 1497127389, 1496182400, 1494994100, 1494845120, 1494547232 | 1494994100 | 1495539248 |
| **A55, `taskset -c 0`** | 280412323, 280469178, 280445827, 280441157, 280465818 | **280445827** | 280446861 |
| Unpinned, single task | 1367022850, 1499716463, 1381189634, 1363863024, 1383119886 | 1381189634 | 1398982371 |
| 4×A76 (4 processes, summed) | 5717119925, **5972171310**, 5651179934 | 5717119925 | 5780157056 |
| 4×A55 (summed from the 8-core runs) | 1119440151, 1120062879, 1118610333 | 1119440151 | 1119371121 |
| All 8 cores (8 processes, summed) | 6355735616, 6371215058, 6134502677 | 6355735616 | 6287151117 |

Primary elapsed times (s), in run order:
`0.187097750, 0.187147625, 0.186837292, 0.186948125, 0.186869959,
0.186954834, 0.187051959`.
A55 elapsed times:
`0.998529584, 0.998327167, 0.998410292, 0.998426917, 0.998339126`.

The unpinned single-task result is **bimodal**: the scheduler usually put the
task on an A55 (~1.37-1.38e9; 1.4997e9 was the one run landing on an A76), so
an unpinned number is not a stable reference. In a few parallel repetitions one
A76 process fell to 0.78-1.23e9 ops/s because of interrupt/accounts-daemon
contention on that core; that is why the cluster sums are reported as raw
repetitions plus a conservative median rather than a single idealised figure.
The cleanest 4×A76 repetition reached 5.972e9 ops/s (≈3.99× one A76).

After the runs: all clocks unchanged, thermal zones at most ~1 °C higher
(36076 36076 36076 36076 34230 34230 35153 m°C), load average
3.51 4.41 3.08, `top` 86.9 % idle — **no throttling, no timeout artifacts**.

### 3.4 Clean vs contaminated, and profile update

| Metric | Contaminated (daemon+ISP running) | Clean (services stopped) | Ratio |
|--------|-----------------------------------|--------------------------|-------|
| A76 core4 median | 1327571301 | **1497687939** | **1.128 (+12.8 %)** |
| A55 core0 median | 233612679 | 280445827 | 1.200 (+20.0 %) |
| Unpinned median | 1277540307 | 1381189634 | 1.081 (+8.1 %) |

The clean A76 spread is <0.17 % (old spread ~5 %), confirming that the earlier
outliers were scheduler/load noise rather than thermal effects.

`profile.json` was updated from the clean measurement:

* `target_ops_per_sec = 1497687939.0` (median of the seven core-4 runs);
* `target.estimated = false`, `target.source` records **SERVICE STOPPED**,
  `target.topology`-equivalent top-level `topology` records the 8-core layout;
* all raw samples (single-core, unpinned, 4×A76 and 8-core parallel sums) and
  before/after load, governor, clocks and thermals are stored under
  `target.samples` / `target.measurement_conditions`;
* `host_ops_per_sec = 3703875081.0` (fresh idle measurement),
  `cpuScale = 3703875081 / 1497687939 = 2.473061967416965`,
  `duty_cycle = 1 / cpuScale = 0.4043570331739274`.

One A76 at 2.304 GHz: 1497687939 ops/s ≈ 106.98e6 mixed blocks/s ≈ 21.5
cycles/block. The old 1.26e9 was only a conservative estimate and the
1.3276e9 was load-contaminated; both are superseded.

### 3.5 Restart the board afterwards (and re-enable stabilization)

Stabilization is re-enabled explicitly with the standard 516-byte command
packet. This is a **stabilization-only command**, not a motion command.
(The board binary also auto-selects Stabilization when the GSP link comes up,
but the explicit command was still sent and verified as requested.)

First, the camera pipeline (stopped for the measurement):

```bash
sudo systemctl start isp-goen220.service
sleep 8
pgrep -a -x vlx_isp_server
```

Direct `setsid` restart (as originally specified) — verified once, but **not
durable over SSH**:

```bash
cd /home/khadas/qt_projects/qgst-goen220
sudo env QT_DEBUG_PLUGINS=0 \
  QT_PLUGIN_PATH=/home/khadas/qt-projects/plugins \
  GST_PLUGIN_PATH=/home/khadas/gst \
  LD_LIBRARY_PATH=/home/khadas/gst:/home/khadas/gst/lib \
  setsid ./qgst-goen220 > /tmp/qgst-goen220-clean-restart.log 2>&1 < /dev/null &
# wait for the TCP listener AND the GSP link, then send STAB_EN:
python3 send_stab_en.py 127.0.0.1 52517
```

This produced PID **32406**, `[TCP] Listening on port 52517`,
`Связь с ГироПлатформой: "Установлена"`, `proc_STAB_EN()` → `STAB_ON` →
`setMode(...) Stabilization`. However, when the originating SSH session
closed, sshd/session-cgroup teardown delivered SIGTERM to the daemon
(`Handling termination event, signal: 15` at 10:16:34 in
`/tmp/qgst-goen220-clean-restart.log`), even though `setsid` had detached its
session. **The durable restart is therefore via systemd**, which runs the same
binary with the same environment and survives SSH disconnect:

```bash
sudo systemctl start qgst-goen220.service
# wait for TCP listener + GSP link in the journal
journalctl -u qgst-goen220.service -b -f
# from the dev host (or on the board with 127.0.0.1):
python3 send_stab_en.py 192.168.1.95 52517
journalctl -u qgst-goen220.service --no-pager -b | \
  grep -E 'proc_STAB_EN|STAB EN|setMode.*Stabilization'
```

Observed in the fresh journal on 2026-11-26 (board clock 2026-10-05):

```
[TCP] Listening on port 52517
GSP: Связь с ГироПлатформой:  "Установлена"
qint32 CMD_Parser::proc_STAB_EN()
STAB EN:  "STAB_ON"
virtual void Calculator::setMode(...) Stabilization "aa 00 00 00 00 01 01 01 00 c1 ee"
```

**Final state (verified in a separate SSH session after disconnect):**
`qgst-goen220.service` **active**, daemon PID **37995**, `STAT Ssl`, TCP 52517
and UDP 52516 listening, GSP link established, stabilization ON;
`isp-goen220.service` **active** with `vlx_isp_server` PID 38330. `send_stab_en.py`
can be reused any time a link is re-established.

## 4. Run any qemu command under a mode

```bash
# Functional test (default: full, no throttling) -- SIM-01..05, tracker_video,
# autotune/reset, GUI:
GOEN_PERF_MODE=full ./throttle_cpu.sh \
    qemu-aarch64-static -L "$SYSROOT" "$BIN" "$OUT" "$INI" --video rect

# Timing test -- same command, explicitly emulated CPU rate:
GOEN_PERF_MODE=rk3588 ./throttle_cpu.sh \
    qemu-aarch64-static -L "$SYSROOT" "$BIN" "$OUT" "$INI" --video rect --frames 120

# CLI flags also work and override the env:
./throttle_cpu.sh --full     qemu-aarch64-static ...
./throttle_cpu.sh --emulate  qemu-aarch64-static ...
```

Throttling is applied to the whole process group (qemu **and** its children),
so wrapper scripts such as `opencl_gpu_bridge/run.sh` can be used as the
command as well. The wrapper itself is never stopped.

Mechanism selection (no root needed on the host):

1. cgroup v2 `cpu.max` in a private child cgroup, if writable without root;
2. `cpulimit -l <pct>`, if installed;
3. **fallback**: `taskset -c <core>` plus periodic `SIGSTOP`/`SIGCONT` of the
   command's private process group (fork-free timing via bash `read -t`).

Force one with `PERF_THROTTLE=cgroup|cpulimit|sigstop|none`, change the core
with `PERF_CPU=3`, and change the SIGSTOP period with `PERF_PERIOD_US=10000`.
`PERF_DEBUG_TIMING=1` prints every STOP/CONT timestamp for diagnosing duty
cycle. The SIGSTOP fallback applies `sigstop_duty_correction` (0.88 in the
profile) to compensate for controller overhead and CPU boost; override it with
`PERF_DUTY_CORRECTION=1.0` if your host behaves differently.

`PERF_SCALE_OVERRIDE=<float>` replaces the profile's `cpuScale` for one run —
handy for calibrating qemu translation overhead (see caveats).

## 5. Validate convergence (both modes)

```bash
./validate.sh
```

It runs `bench_cpu` natively, then under `mode=full`, then under
`mode=rk3588`, and prints e.g.:

```
[host]    ops/sec=3300000000  ref=3300000000  ratio=1.0000 checksum=0x... -> BASELINE
[full]    ops/sec=3295000000  ref=3300000000  ratio=0.9985 checksum=0x... -> PASS
[rk3588]  ops/sec=1260000000  ref=...         ratio=1.0000 checksum=0x... -> PASS
[validate] result: PASS
```

`full` must be within ±20 % of the native host rate; `rk3588` must be within
±20 % of `target_ops_per_sec`. All three checksums must match. Use
`VALIDATE_ITERS=5000000` for a faster smoke check.

Actual run with the **new clean profile** (`estimated=false`,
`cpuScale=2.473061967416965`, iters=20000000):

```
[validate] profile=.../profile.json estimated=false iters=20000000
[native  ] ops/sec=3205282452  ref=3205282452     ratio=1.0000 checksum=0x4f83464fbf795ecb -> BASELINE
[full    ] ops/sec=3219815147  ref=3205282452     ratio=1.0045 checksum=0x4f83464fbf795ecb -> PASS
[rk3588  ] ops/sec=1442254338  ref=1497687939.0   ratio=0.9630 checksum=0x4f83464fbf795ecb -> PASS
[validate] result: PASS
```

The native baseline happened to be lower than the quiet-core host measurement
in §2 because other desktop work was running at validation time; the emulated
rate still converged to the clean board target within 3.7 %.

> **Tooling note:** `validate.sh` and `throttle_cpu.sh` use
> `jq -r '<key> | select(. != null)'` to read the profile. jq's `//` treats a
> JSON `false` as empty, so a calibrated profile (`estimated: false`) was
> reported as `estimated=unknown` with a bogus "uncalibrated profile" warning.
> Both helpers now use `select(. != null)`, which preserves `false` while still
> treating a missing field as empty. No throttling arithmetic changed.

## Caveats

* `cpuScale` is defined as `host_ops / target_ops` and the duty cycle is
  `1 / cpuScale`. This is calibrated with the **native x86 bench**, as
  specified. `qemu-user` translates ARM instructions on the fly, so an ARM
  binary at full host speed is *slower* than the native bench (measured here:
  ~0.68e9 vs ~3.3e9 ops/s — about 5× overhead). For timing of the real qemu
  workload, measure the ARM bench both natively-on-board and under qemu and
  use `PERF_SCALE_OVERRIDE` to compensate if needed.
* SIGSTOP duty cycling reduces wall-clock CPU availability uniformly; it is an
  approximation for workloads that block on I/O or sleep.
* `full` mode deliberately does not even call `taskset`, so multi-threaded
  functional tests keep all host cores.
* Host and board measurements were both made in effectively idle
  single-core conditions on 2026-11-26, but "idle" is not perfectly zero:
  `accounts-daemon` (~18 % of one core) remained on the board and a desktop app
  used a few host cores. No unrelated services were stopped.
* `target_ops_per_sec` is the rate of **one** A76 core (matching the
  single-threaded bench definition), **not** the 4-core A76 aggregate or the
  A55 cluster. A single A55 core measured ~280e6 ops/s; 4×A76 summed to
  ~5.7-6.0e9 and all 8 cores to ~6.36e9 (see §3.3).
* The board measurement required stopping `qgst-goen220.service` and
  `isp-goen220.service` via `sudo systemctl` (service control only — no config
  files, packages or root changes outside this procedure), then restarting
  both and explicitly sending STAB_EN after the GSP link came up (§3.5).
  No platform motion commands were sent at any point.
* `profile_template.json` is still the original blank/example template. Do
  **not** `cp profile_template.json profile.json` after calibration — that
  would restore the old estimate.
