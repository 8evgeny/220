# CPU reference sweep — REPORT (parallel CPU agent, no board, no commit)

Scope honoured: only NEW files in `Software/tests/gpu_sweep/`. Production,
other tests and QML were not modified; the GPU-owned `gsp_sweep_core.h` and
`gsp_sweep.cu` were only read. No `graphify update`, no `run_all.sh`.

## 1. Verdict

- **No candidate passes the hard contract** on any CPU reference or in the GPU
  log: `0 / 448140` GPU-core evaluations and `0 / 360` real-loop evaluations.
  The binding violations are `perp` (best ≈1.25–2.1° vs 0.6°) and `over`
  (best ≈1.0–2.4° vs 1.0°); `finalErr`, `cmdFlip` and `TV` are usually within
  bounds.
- The GPU kernel **disagrees with its own host implementation**: the CUDA
  binary prints `GPU/CPU reference cross-check: MISMATCH` for both plant
  variants (`max |diff|=0.0717` fitted, `999` sentinel measured). An
  independent host compile of the same shared core (`cpu_ref_core.cpp`)
  reproduces the CUDA side's `hostEval()` reference values **exactly**, so the
  deviation is in the device kernel, not in the model host code.

## 2. Real production loop (byte-exact integration replay)

`cpu_ref.cpp`, `Kp={0.5,1,2,3,5,8} × Kd={0,2,4,6} × C={0,0.05,0.1,0.2,0.5} ×
ffGain(profile feed)={0.5,1,1.5}` = **360 candidates × 3 moves**,
**0.254 s on host (≈1415 candidates/s)**.
Thresholds: perp≤0.6, dZflip≤2, over≤1.0, finalErr≤0.6, cmdFlip≤2, TV≤80.
Ranking: passing moves desc, then worst normalized score asc.

| # | Kp/Kd/C/ff | pass | score | perp | dZflip | over | finalErr | cmdFlip | TV |
|--:|-----------|-----:|------:|-----:|-------:|-----:|---------:|--------:|---:|
| 1 | 0.5/0/0/0.5 | 0/3 | 2.4826 | 1.2505 | 1 | 1.0754 | 1.4896 | 1 | 26.86 |
| 2 | 0.5/0/0.05/0.5 | 0/3 | 2.4826 | 1.2814 | 1 | 1.0761 | 1.4896 | 1 | 26.84 |
| 3 | 0.5/0/0.1/0.5 | 0/3 | 2.4837 | 1.3391 | 1 | 1.0774 | 1.4902 | 1 | 26.81 |
| 4 | 0.5/0/0.2/0.5 | 0/3 | 2.4943 | 1.4966 | 1 | 1.0808 | 1.4896 | 1 | 26.75 |
| 5 | 1/6/0/0.5 | 0/3 | 2.5695 | 1.5417 | 1 | 0.7454 | 0.7506 | 2 | 25.69 |
| 6 | 1/4/0/0.5 | 0/3 | 2.5817 | 1.5490 | 1 | 0.7481 | 0.7492 | 2 | 25.01 |
| 7 | 1/2/0/0.5 | 0/3 | 2.6022 | 1.5613 | 1 | 0.7491 | 0.7492 | 1 | 24.63 |
| 8 | 1/6/0.05/0.5 | 0/3 | 2.6198 | 1.5719 | 1 | 0.7454 | 0.7506 | 2 | 25.67 |
| 9 | 0.5/2/0/0.5 | 0/3 | 2.6267 | 1.2450 | 1 | 1.0051 | 1.5760 | 1 | 26.81 |
| 10 | 0.5/2/0.2/0.5 | 0/3 | 2.6267 | 1.4701 | 1 | 1.0125 | 1.5760 | 1 | 26.70 |

Fidelity check: `Kp=5/Kd=0/C=0.5/ffGain=1` gives exactly the current
integration TABLE: `2.6316/5/1.7173/0.2460/10`,
`3.1255/2/1.7680/0.2454/12`, `3.2301/6/2.0861/0.2462/3`.

## 3. Shared GPU core compiled on the host (apples-to-apples)

`cpu_ref_core.cpp --gpu-grid=both --plant=both`:
**448 140 candidates**, **59.471 s on host (≈7535 candidates/s)**.
The CUDA log reports kernels 25.2 ms + copies 2.3 ms = **27.5 ms** for the same
448 140 evaluations (≈2160× faster than this host replay).
Ranking here is `gsweep::scoreOf()` ascending, as in `gsp_sweep.cu`.

### fitted plant, Stage A (Kp/Kd/C/Kff), 53 295 candidates

| # | Kp/Kd/C/Kff | score | perp | dZflip | over | finalErr | cmdFlip | TV | pRise |
|--:|------------|------:|-----:|-------:|-----:|---------:|--------:|---:|------:|
| 1 | 2.5/6/0.05/0.3 | 2522.97412 | 2.1750 | 2 | 2.1521 | 0.2509 | 1 | 58.80 | 245 |
| 2 | 2.5/6/0.05/0.4 | 2522.97437 | 2.1750 | 2 | 2.1521 | 0.2514 | 1 | 58.89 | 245 |
| 3 | 2/7.5/0.05/1 | 2523.78784 | 2.1451 | 2 | 2.2118 | 0.3139 | 1 | 55.70 | 245 |
| 4 | 1/7/0.35/0.9 | 2530.70581 | 2.3391 | 2 | 2.7786 | 0.6393 | 1 | 47.54 | 243 |
| 5 | 2.5/6/0/1 | 2532.03271 | 2.1452 | 2 | 2.1521 | 0.2509 | 1 | 59.50 | 246 |
| 6 | 2/8/0/1 | 2532.03516 | 2.1085 | 1 | 2.1943 | 0.3137 | 1 | 56.14 | 246 |
| 7 | 2/7.5/0/0.8 | 2532.67651 | 2.1119 | 1 | 2.2118 | 0.3139 | 1 | 55.53 | 246 |
| 8 | 2/7.5/0/0.85 | 2532.68359 | 2.1121 | 1 | 2.2118 | 0.3139 | 1 | 55.57 | 246 |
| 9 | 2/7.5/0/0.9 | 2532.69092 | 2.1124 | 1 | 2.2118 | 0.3139 | 1 | 55.65 | 246 |
| 10 | 2/7.5/0/0.95 | 2532.69800 | 2.1126 | 1 | 2.2118 | 0.3139 | 1 | 55.68 | 246 |

### fitted plant, Stage B (two-phase), 170 775 candidates

| # | Kp/Kd/C/Kff | dBrake | slowKp | slowKd | score | perp | dZflip | over | finalErr | cmdFlip | TV |
|--:|------------|-------:|-------:|-------:|------:|-----:|-------:|-----:|---------:|--------:|---:|
| 1 | 5/0/0.15/1 | 0.5 | 0.3 | 1 (…3) | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 2 | 5/0/0.15/1 | 0.5 | 0.3 | 1.25 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 3 | 5/0/0.15/1 | 0.5 | 0.3 | 1.5 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 4 | 5/0/0.15/1 | 0.5 | 0.3 | 1.75 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 5 | 5/0/0.15/1 | 0.5 | 0.3 | 2 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 6 | 5/0/0.15/1 | 0.5 | 0.3 | 2.25 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 7 | 5/0/0.15/1 | 0.5 | 0.3 | 2.5 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 8 | 5/0/0.15/1 | 0.5 | 0.3 | 2.75 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 9 | 5/0/0.15/1 | 0.5 | 0.3 | 3 | 233.45129 | 3.0409 | 5 | 2.4246 | 0.4184 | 2 | 285.04 |
| 10 | 5/0/0.15/0.85 | 0.5 | 0.3 | 1 | 246.49547 | 3.0394 | 5 | 2.5244 | 0.4184 | 2 | 285.72 |

The whole top-10 here has `pRise≈12` (vs 245 in Stage A) but `perp≈3.04°`
and `over≈2.42°`, so the hard gates still fail. `slowKdMul` is effectively
inactive at `dBrake=0.5°` (brake latches almost at once/almost never changes
the trajectory).

### measured (12.5 Hz, ζ=0.02) plant — top-1 only (full tables in the log)

- Stage A: `Kp=1/Kd=0/C=0.15/Kff=0.9`, score `3011.41211`,
  `perp=2.2246 dZ=4 over=2.8583 finalErr=0.6295 flip=2 TV=49.43 pRise=290`.
- Stage B: `Kp=5/Kd=0/C=0.5/Kff=0.3/dBrake=2.25/slowKp=0.3/slowKd=1…3`,
  score `1925.25903`, `perp=2.7809 dZ=35 over=2.4070 finalErr=0.4218
  flip=1 TV=322.87 pRise=166`.

## 4. GPU ↔ CPU comparison

| group | GPU top-1 score (`gpu_sweep_run.log`) | host-core top-1 score | Δ |
|------|--------------------------------------:|----------------------:|--:|
| fitted / A | 2522.9717 (2.5/6/0.05/0.30) | 2522.97412 (same params) | 0.0024 |
| fitted / B | 233.4717 (5/0/0.15/1, db=0.5, skp=0.30) | 233.45129 (same params) | 0.0204 |
| measured / A | 3021.4373 (1/0/0.15/0.95) | 3011.41211 (1/0/0.15/0.9) | 10.025 |
| measured / B | 1959.8046 (5/0/0.45/0.3, db≈2.25) | 1925.25903 (5/0/0.5/0.3, db=2.25) | 34.546 |

Reference point `Kp=5/Kd=0/C=0.5/Kff=0.5/dBrake=0`:
host core = `5529.03467` (fitted) and `5797.26660` (measured), **exactly**
the values printed as `REF(prod)` by the CUDA binary. Its own cross-check
still says `max |diff|=0.0717` (fitted) and `999` (measured), so the kernel
output deviates from its host twin. The fitted deviation is small (rank order
preserved); the measured deviation is large and changes the top-1 candidate,
consistent with a numerical divergence in the CUDA kernel on the 12.5 Hz /
ζ=0.02 plant. The host core stays finite and reproducible on both plants.

## 5. Files and logs

- CPU sources: `Software/tests/gpu_sweep/cpu_ref.cpp`,
  `cpu_ref_core.cpp`, `run_cpu_ref.sh`, `run_cpu_core_ref.sh`,
  `SWEEP_SPEC.md`, this report.
- Logs: `/tmp/opencode/cpu_sweep.log`, `/tmp/opencode/cpu_core_sweep.log`,
  `/tmp/opencode/cpu_core_gpu_grids.log`, GPU `/tmp/opencode/gpu_sweep_run.log`.
- The GPU agent should fix the kernel/host mismatch before treating its
  rankings as valid; no threshold was relaxed on either side to obtain a pass.
