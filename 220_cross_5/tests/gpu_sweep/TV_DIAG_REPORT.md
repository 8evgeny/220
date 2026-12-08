# TV=80 budget — who eats it? (diagnostics only, no board, no commit)

Scope honoured: only NEW files in `Software/tests/gpu_sweep/`
(`tv_diagnostics.cpp`, `tv_diagnostics.py`, this report). Production sources,
other tests, QML, thresholds and `run_all.sh` were not touched; nothing was
committed; no `graphify update` was run. The board is unavailable, so all
numbers are **model** numbers, not measurements.

## 1. What was measured and with what authority

- **Plant — only `Software/tests/gsp_plant_sim.h`**: the real
  `GspPlantConfig::defaults()` → `UartGspEmulator` (20 ms tick; 5-tick FIFO
  delay = 0.10 s; τ=0.06 s; wn=25 rad/s, ζ=0.30; bias +0.627131 / −0.307684
  °/s; telemetry quantum q=0.00067° [R26] n=428; ±30 °/s clamp).
  No plant number was invented or retuned.
- **`measured` variant**: the already-disclosed in-service claim
  `wn=2π·12.5 rad/s, ζ=0.02` from `gsp_sweep_core.h::measuredPlant()` and
  `README.md`. It is a disclosure, **not applied to production**; all other
  plant fields stay as in `gsp_plant_sim.h`.
- **Controller — real production code compiled as-is**: `MotionProfile`,
  `PositionController`, `TrackerAdapter`, `PIDRegulator` through the same
  white-box adapters as `cpu_ref.cpp` / `integration/test_large_move.cpp`.
  Baseline is the integration reference `Kp=5, Kd=0, C=0.5, ffGain=1`,
  `vmax=20, amax=200, jerk=600`, slew=30, outLim=20, three moves
  `(+50,+20)`, `(−60,+30)`, `(+120,−40)`. This baseline reproduces the
  integration TABLE exactly (perp 2.6316/3.1255/3.2301; dZ 5/2/6;
  over 1.7173/1.7680/2.0861; final 0.2460/0.2454/0.2462; flip 10/12/3).
- **Metrics — copied verbatim from `cpu_ref.cpp::measure()`**, an exact mirror
  of the integration harness: `TV = Σ|Δcmd|` per axis, reported as max over
  axes; `cmdFlip` = sign flips of cmd (dead band 0.05 °/s) in the 3 s hold;
  `perp` = max deviation from start→finish chord; `finalErr` = max
  |target − last actual|. Thresholds (`TV≤80`, `perp≤0.6`, `dZflip≤2`,
  `over≤1`, `finalErr≤0.6`, `cmdFlip≤2`) are **reported, never changed**.

**Design — 2×2×2 factorial:** plant {fitted, measured} × feedback {full loop,
feedforward only} × telemetry {q=0.00067°, ideal q=0}. Feedforward-only means
the exact same loop with `err=0` and cross-coupling=0 passed to
`stepWithError` (profile feed `v/G(0)` with `G(0)=2` still present); `q=0`
disables quantization inside `GspPlant`.

## 2. Raw results (worst over three moves, unless noted)

| plant | feedback | q | TV | perp | dZflip | over | finalErr | cmdFlip | fails |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| fitted | off | 0 | 17.00 | 2.4788 | 2 | 0.0000 | 34.2434 | 0 | 3/3 |
| fitted | off | 0.00067 | 17.00 | 2.4786 | 2 | 0.0000 | 34.2434 | 0 | 3/3 |
| fitted | on | 0 | **160.35** | 3.2294 | 6 | 2.0848 | 0.2460 | 12 | 3/3 |
| fitted | on | 0.00067 | **159.82** | 3.2301 | 6 | 2.0861 | 0.2462 | 12 | 3/3 |
| measured | off | 0 | 17.00 | 2.4844 | 4 | 0.0000 | 34.2362 | 0 | 3/3 |
| measured | off | 0.00067 | 17.00 | 2.4839 | 4 | 0.0000 | 34.2360 | 0 | 3/3 |
| measured | on | 0 | **226.68** | 2.9883 | 48 | 1.8660 | 0.3004 | 61 | 3/3 |
| measured | on | 0.00067 | **226.67** | 2.9802 | 48 | 1.8636 | 0.3005 | 60 | 3/3 |

Per-case baseline (fb on, q on) TV: fitted `107.97 / 123.62 / 159.82`;
measured `143.37 / 169.26 / 226.67`. The threshold is 80 on every case.

## 3. Contribution table (2×2 factorial, `TV_full − TV_variant`)

`FB(q)` = with feedback − feedforward only, q on; `FB(q0)` = same at q=0;
`Q(fb)` = q on − q=0 with feedback; `Q(noFB)` = same without feedback;
`interact` = `FB(q) − FB(q0)` (small ⇒ the factors are nearly additive).

| plant | case | TV_full | TV_noFB | TV_q0 | TV_noFB_q0 | FB(q) | FB(q0) | Q(fb) | Q(noFB) | interact |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| fitted | +50/+20 | 107.97 | 17.00 | 108.16 | 17.00 | +90.97 | +91.16 | −0.19 | 0.00 | −0.19 |
| fitted | −60/+30 | 123.62 | 17.00 | 124.60 | 17.00 | +106.62 | +107.60 | −0.98 | 0.00 | −0.98 |
| fitted | +120/−40 | 159.82 | 17.00 | 160.35 | 17.00 | +142.82 | +143.35 | −0.53 | 0.00 | −0.53 |
| measured | +50/+20 | 143.37 | 17.00 | 143.33 | 17.00 | +126.37 | +126.33 | +0.04 | 0.00 | +0.04 |
| measured | −60/+30 | 169.26 | 17.00 | 169.61 | 17.00 | +152.26 | +152.61 | −0.35 | 0.00 | −0.35 |
| measured | +120/−40 | 226.67 | 17.00 | 226.68 | 17.00 | +209.67 | +209.68 | −0.01 | 0.00 | −0.01 |

Worst case: feedback accounts for **142.82 / 159.82 = 89.4 %** (fitted) and
**209.67 / 226.67 = 92.5 %** (measured) of TV. Telemetry quantization
accounts for **−0.3 %** and **−0.0 %** (q=0 slightly *increases* TV),
i.e. effectively zero. Interaction is below 0.6 %.

## 4. Accumulated variation by phase

Buckets are assigned by the **profile** virtual speed vs acceleration:
`v·a > 0` → accel, `v·a < 0` → brake, otherwise cruise; `one_axis_done` =
profile done on one axis, `hold` = 3 s tail. Values are from the axis that attains
the reported TV; bucket sums equal TV exactly.

| plant | case | axis | accel | cruise | brake | one_done | hold |
|---|---|:--:|---:|---:|---:|---:|---:|
| fitted | +50/+20 | X | 28.11 | 39.26 | 27.29 | 0.00 | 13.31 |
| fitted | −60/+30 | X | 25.77 | 60.78 | 22.28 | 0.00 | 14.79 |
| fitted | +120/−40 | Z | 5.42 | **121.99** | 24.27 | 0.00 | 8.15 |
| measured | +50/+20 | X | 27.75 | 20.00 | 20.95 | 0.00 | **74.67** |
| measured | −60/+30 | X | 25.65 | 45.48 | 25.09 | 0.00 | **73.04** |
| measured | +120/−40 | X | 33.57 | **87.96** | 30.71 | 0.00 | **74.44** |

Dominant phase: **cruise** for the fitted plant (76 % of TV on the long move —
the loop oscillates while the virtual setpoint is constant, because the 5-tick
delay + τ + 4 Hz mode build phase), and **cruise + hold** for the disclosed
12.5 Hz / ζ=0.02 plant (hold alone ≈74 of 143–227). Pure accel and brake are
only ~5–34 each; they are close to the feedforward-only TV=17 and are not the
budget problem.

## 5. Histogram of |Δcmd| (both axes, bin edges in q=0.00067° units)

`Kp·q = 0.00335 °/s` is one quantum-equivalent command step;
`15·Kp·q = 0.05 °/s` is the integration cmdFlip dead band.

| plant | case | total steps | ≤Kp·q | ≤0.05 °/s | >150q | hold steps (≤0.05) |
|---|---|---:|---:|---:|---:|---:|
| fitted | +50/+20 | 586 | 105 (17.9 %) | 189 (32.3 %) | 346 | 300 (182) |
| fitted | −60/+30 | 636 | 100 (15.7 %) | 148 (23.3 %) | 441 | 300 (144) |
| fitted | +120/−40 | 936 | 94 (10.0 %) | 379 (40.5 %) | 490 | 300 (213) |
| measured | +50/+20 | 586 | 2 (0.3 %) | 30 (5.1 %) | 528 | 300 (11) |
| measured | −60/+30 | 636 | 2 (0.3 %) | 25 (3.9 %) | 589 | 300 (7) |
| measured | +120/−40 | 936 | 6 (0.6 %) | 43 (4.6 %) | 856 | 300 (10) |

There **is** quantum-scale dither on the fitted plant, but it is almost
entirely a *hold-phase* phenomenon (85–105 of the ≤Kp·q steps occur in the
3 s hold) and it carries ≪1 % of TV. The measured-resonance plant has
essentially no quantum-scale steps at all, yet its TV is larger: the large
increments (>150q) dominate. So "many quantum-sized increments" is real but
is not the cause of TV>80.

## 6. Honest verdict — physics or implementation?

**TV>80 is a property of the control implementation, not an unavoidable cost
of the plant physics and not telemetry quantization.**

1. With the same plant and the same profile, feedforward-only TV = **17 < 80**.
   The S-profile itself needs only ~17 °/s of total command variation; the
   remaining **143–210** appears only when the feedback path is enabled.
2. Setting q=0 (perfect measurement) leaves TV **unchanged within ±0.6 %**
   and even slightly *increases* it in the fitted case. The quantized telemetry
   cannot be blamed for crossing the budget; it only adds small hold-time
   dither (§5).
3. The plant supplies the *preconditions* — 100 ms delay, τ=0.06 s and a lightly
   damped mode (4 Hz fitted; 12.5 Hz / ζ=0.02 disclosed) — but it does not
   force a large command sequence by itself. The high-gain, no-derivative
   implementation (`Kp=5, Kd=0`, cross-coupling 0.5, no settle/anti-windup)
   converts that lag into persistent cruise/hold oscillation. The disclosed
   plant raises TV from 160 to 227 only *through* the feedback loop (q stays
   irrelevant), which is why "physics" is an amplifier here, not the source.

**Important caveat on the factorization:** the feedforward-only run does **not**
reach the target (`finalErr≈34°`, `cmdFlip=0`): the adapter's profile feed is
`v/G(0)` with `G(0)=2`, while the plant in `gsp_plant_sim.h` integrates
`angle += cmd·dt` (DC gain ≈1), so the P-term supplies most of the drive.
Therefore `FB(q)=+143` is the *whole contribution of the feedback path*
(necessary positioning work **plus** oscillation), **not** a clean "chatter
only" number. The experiment isolates who generates command variation; it
does not prove that all of that variation is waste. What it does prove is
that neither the quantization nor the open-loop profile crosses 80 — the
budget is spent inside the implemented feedback controller.

## 7. Reproduction

```bash
python3 Software/tests/gpu_sweep/tv_diagnostics.py
# or, directly:
g++ -std=c++17 -O2 -o /tmp/opencode/tv_diagnostics \
  -ISoftware/src/app/gpf/tracker_adapter -ISoftware/src/app/gpf \
  -ISoftware/tests/unit \
  Software/tests/gpu_sweep/tv_diagnostics.cpp \
  Software/tests/unit/white_box_adapter.cpp \
  Software/tests/unit/white_box_pid.cpp \
  Software/src/app/gpf/motion_profile.cpp \
  Software/src/app/gpf/position_controller.cpp
/tmp/opencode/tv_diagnostics --json=/tmp/opencode/tv_diag.json
```

The Python driver compiles, runs the 8 configurations and prints the tables
above; the JSON holds per-case `phaseWorst`, histograms and all four metrics.
No threshold is modified in either file. No candidate is declared PASS — the
model is not the board, and the in-service resonance claim remains a
disclosure only.
