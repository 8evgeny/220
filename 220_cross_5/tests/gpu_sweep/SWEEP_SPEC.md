# gpu_sweep — contract between the CUDA worker and the CPU validator

NEW FILES ONLY. Production sources, the existing tests and QML are untouched;
no board is used. The GPU agent owns `gsp_sweep_core.h` and `gsp_sweep.cu`;
the CPU agent owns `cpu_ref.cpp`, `cpu_ref_core.cpp`, the two run scripts,
`SWEEP_SPEC.md` and `CPU_REPORT.md`. No common header was created by the CPU
agent, and the GPU-owned files were only read, never edited.

## Two CPU references (different ff semantics — do not mix them)

1. `cpu_ref.cpp` (+ `run_cpu_ref.sh`) — **byte-exact replay of the integration
   harness**. Compiles the real `MotionProfile`, `PositionController`,
   `TrackerAdapter`, `PIDRegulator` as-is (white-box adapters) plus the exact
   `gsp_plant_sim.h` UART plant. Here `ffGain` multiplies the **analytical
   virtual-setpoint speed** (`vy`, `vp`) passed to `stepWithError`; `1` is the
   production baseline. This is the ground truth versus
   `integration/test_large_move.cpp` (verified exact, see below).
2. `cpu_ref_core.cpp` (+ `run_cpu_core_ref.sh`) — **host compile of the shared
   `gsp_sweep_core.h`**, i.e. the exact host/device code the CUDA kernel uses.
   Here `ff` is the **tracker velocity-FF gain Kff** (`u += ff*v_hat*Tlead*
   ffWeight(...)`), *not* the profile-feed multiplier. This is the
   apples-to-apples validator for GPU numbers.

`gsp_sweep_core.h` additionally has the two-phase knobs `dBrake`, `slowKpMul`,
`slowKdMul` (`0,1,1` = disabled). `cpu_ref_core.cpp` exposes them via
`--dbrake`, `--slowkp`, `--slowkd`; `--gpu-grid=A|B|both` reproduces the CUDA
grid loops verbatim (including float accumulation).

## Circuit and knobs in the GPU core

S-profile (v=20, a=200, jerk=600) → stretch to common T → profileError →
PID(Kp,Kd) + 0.75·dt damping + pitch structural Td=0.10 s → Kff velocity FF →
Koren cross `C·e_c·n` → slew 30 °/s → profile FF `v/G(0)`, G(0)=2 →
sign inversion → GSP plant (20 ms, 5-tick FIFO delay, tau=0.06 s, 25 rad/s
ζ=0.30 resonant mode, quantum 0.00067°, bias +0.627131/−0.307684 °/s,
±30 °/s clamp) → quantized STATUS → next tick. Three moves:
`(+50,+20)`, `(−60,+30)`, `(+120,−40)`. Both plant variants are swept:
`fittedPlant()` (25 rad/s, ζ=0.30, the production plant) and
`measuredPlant()` (in-service 12.5 Hz, ζ=0.02 claim, disclosed only).

## Metrics and hard thresholds (never relaxed)

`perp≤0.6°`, `dZflip≤2`, `finalErr≤0.6°`, `over≤1.0°`, `cmdFlip≤2`, `TV≤80`,
plus the core-only extra gate `perpRise≤3` and `pathRatio≥0.90` (no standstill).
Definitions in `gsp_sweep_core.h::simulateMove` / this repo's integration test:
perp = max deviation from the start→finish chord; dZflip = dZ sign changes
(dead band 0.002°) while dX advances; over = max signed overshoot over both
axes on the whole trajectory; finalErr = max |target − last hold actual|;
cmdFlip = command sign changes (dead band 0.05 °/s) in the 3 s hold;
TV = Σ|Δcmd|. Ranking in the CUDA binary is `gsweep::scoreOf()` ascending.

## Grids (exact loops from `gsp_sweep.cu`, read 2026-11-27)

- Stage A (single phase): `Kp=1..10 step 0.5` × `Kd=0..8 step 0.5` ×
  `C=0..0.5 step 0.05` × `ff=0.3..1.0 step 0.05` → **53 295** candidates.
- Stage B (two phase): `Kp=5, Kd=0` × `dBrake=0.5..6.0 step 0.25` ×
  `slowKpMul=0.3..0.5 step 0.05` × `slowKdMul=1..3 step 0.25` ×
  `ff=0.3..1.0 step 0.05` × `C=0..0.5 step 0.05` → **170 775** candidates.
- ×2 plant variants = **448 140** evaluations.

## Fidelity checks

- `cpu_ref.cpp` baseline `Kp=5, Kd=0, C=0.5, ffGain=1` reproduces the current
  `integration/test_large_move.cpp` TABLE exactly:
  `2.6316 / 5 / 1.7173 / 0.2460 / 10`,
  `3.1255 / 2 / 1.7680 / 0.2454 / 12`,
  `3.2301 / 6 / 2.0861 / 0.2462 / 3` (perp/dZ/over/finalErr/cmdFlip).
  The `3.89/4.25/4.28` numbers in a comment there are stale.
- `cpu_ref_core.cpp` reference `Kp=5, Kd=0, C=0.5, ff=0.5, dBrake=0` matches
  the CUDA binary's `hostEval()` numbers exactly:
  fitted `perp=3.1259 dZ=10 over=1.9433 finalErr=0.4249 cmdFlip=16 TV=382.13
  pRise=530 score=5529.03467`; measured `perp=2.7750 dZ=54 over=1.7926
  finalErr=0.1784 cmdFlip=54 TV=454.82 pRise=517 score=5797.26660`.
- The CUDA binary's own GPU/CPU cross-check reported `MISMATCH`: max diff
  `0.0717` (fitted) and sentinel `999` (measured). The host core is finite on
  both plants, so the GPU kernel deviates from its own host implementation —
  see `CPU_REPORT.md` for the top-1 deltas.

## Reproduction commands

```bash
Software/tests/gpu_sweep/run_cpu_ref.sh          # real loop, 360 candidates
Software/tests/gpu_sweep/run_cpu_core_ref.sh     # shared core, 600 candidates
/tmp/opencode/cpu_ref_core --gpu-grid=both --plant=both  # exact CUDA grids
```
Logs: `/tmp/opencode/cpu_sweep.log`, `/tmp/opencode/cpu_core_sweep.log`,
`/tmp/opencode/cpu_core_gpu_grids.log`; GPU log `/tmp/opencode/gpu_sweep_run.log`.
