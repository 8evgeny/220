# On-board GSP platform identification harness

**Purpose:** replace the fitted guesses in `Software/tests/gsp_plant_sim.h`
(`GspPlantConfig::defaults()`: delay, rate tau, resonance, drift bias, telemetry
quantization, STATUS timings) with values measured from a real board.

**Scope of this directory only:** scripts, README, result template. Production
sources, existing tests, visualizer, `perf_emulation`, `opencl_gpu_bridge` and
all `CMakeLists.txt` are untouched. Nothing here writes to `gsp_plant_sim.h`.

## 0. CRITICAL SAFETY — read before running anything

The daemon currently running on the board has the **old slew-units bug**:
`Slew_Limit=30` means **30 degrees PER FRAME (~1500 deg/s)**, not 30 deg/s.
Therefore:

* **Do not send any motion command until the slew-fix agent's corrected binary
  is deployed and a deployment marker exists.**
* `collect.sh` refuses to run unless **all** of these are true:
  1. `--armed` is passed explicitly on the command line;
  2. a marker file (default `./.slewfix_deployed`) exists containing
     `slew_units=deg_per_s` and `binary_md5=<hex>`. With `--expect-md5 HEX`
     (and optionally `--binary /path/to/qgst-goen220`) the hashes must match;
  3. a captured log line confirms the corrected binary is **running**: it must
     contain `period=` or the deployed md5 (`slew_units=deg_per_s` also works);
  4. `GOEN_TRACE_PATH=1` is present in the running daemon's `/proc/<pid>/environ`
     (read-only check; the script never restarts the daemon or patches config).
* The **only** commands this harness can emit are `AUTOTUNE_START (0x3A)` and
  `AUTOTUNE_STOP (0x3B)`. `send_cmd.py` refuses any other code, so no
  `SET_SPEED`, `SET_RELATIVE_ANGLE`, `SET_ABSOLUTE_ANGLE` or raw `CONTROL_SPEED`
  experiment is possible. `collect.sh` sends STOP from an EXIT trap
  (try/finally) even on Ctrl-C or error.
* `--dry-run` validates every gate but **sends nothing** — safe on the dev host.

An optional short `±12 deg/s` ID preamble is deliberately **not implemented**:
the daemon does not yet expose it as a safe, bounded primitive. Do not add raw
speed commands until that support exists.

### Excitation and total motion time

| # | Command (516-byte UDP packet to `192.168.1.96:52516`) | When |
|---|---|---|
| 1 | `AUTOTUNE_START`, code `0x3A`, all payload bytes zero | t=0 |
| 2 | *(no commands)* autotune runs with `GOEN_TRACE_PATH=1` | `N` seconds (`--burst-s`, default 6, max 60) |
| 3 | `AUTOTUNE_STOP`, code `0x3B`, all payload bytes zero | t=N, in `finally` |

The daemon itself generates the small `+5 / 0 / −5 / 0` deg step targets
(`[AUTOTUNE] step … DIAG target …`) and drives them through `stepWithError`.
**Total motion time = N seconds** (default 6 s) plus command delivery. No
position commands are sent. After STOP the script copies `/tmp/goen_*.log`
from the board into `runs/id_<timestamp>/`.

## 1. Exact sequence (perform in this order)

1. **Wait for the slew fix.** Do not proceed until the other agent confirms the
   corrected binary is deployed and writes the marker, e.g.:

   ```bash
   cat > /home/khadas/.slewfix_deployed <<'EOF'
   deployed_at=2026-11-26T14:30:00
   slew_units=deg_per_s
   binary_md5=<md5 of the deployed qgst-goen220>
   period=20
   EOF
   md5sum /path/to/qgst-goen220        # must match binary_md5
   ```

2. **Restart the daemon with tracing enabled** (manual step, board side) and
   confirm the new startup line contains `period=` and/or the md5:

   ```bash
   sudo systemctl set-environment GOEN_TRACE_PATH=1
   sudo systemctl restart qgst-goen220
   journalctl -u qgst-goen220 -n 200 | grep -E 'period=|binary_md5|slew_units'
   ```

3. **Enable stabilization** in the normal way (`STAB_EN` code `0x21`, payload
   `en=1`) and verify telemetry `GSP_MODE` bit 3 (`stabilization`) is set.
   Do not use the identification harness for this; it only sends autotune codes.

4. **Validate the gates without motion** (can run on the dev host):

   ```bash
   python3 Software/tests/platform_id/identify.py --help
   bash Software/tests/platform_id/collect.sh --armed --dry-run \
       --marker /home/khadas/.slewfix_deployed \
       --expect-md5 <md5> --binary /path/to/qgst-goen220 \
       --log /tmp/goen_platform_id_latest.log --burst-s 6
   ```

   Note: the `GOEN_TRACE_PATH` gate also applies to `--dry-run`. If a local
   `qgst-goen220` process exists without that variable, the dry-run correctly
   refuses (exit 3); set the variable in that process or run the check where
   the board daemon is not present.

5. **Collect on the board** (only after steps 1–4 pass):

   ```bash
   bash Software/tests/platform_id/collect.sh --armed \
       --marker /home/khadas/.slewfix_deployed \
       --expect-md5 <md5> --binary /path/to/qgst-goen220 \
       --log /tmp/goen_platform_id_latest.log --burst-s 6
   ```

6. **Identify from the captured logs** (no board access needed, repeatable):

   ```bash
   python3 Software/tests/platform_id/identify.py \
       --log runs/id_<timestamp>/goen_*.log \
       --out runs/id_<timestamp>/model.json
   ```

7. **Review `model.json`.** Only fields whose `validity[name].valid == true`
   may be used. `historical: true` means the log came from the old slew-unit
   firmware; **none** of its values may be copied. `null` fields mean "not
   measured" and must never be silently substituted.

8. **COPY INTO `gsp_plant_sim.h` — MANUAL ONLY.** Open
   `Software/tests/gsp_plant_sim.h`, locate `gsp_board` / `GspPlantConfig`, and
   hand-edit the constants one by one from the reviewed `model.json`. No script
   in this directory performs that copy. Re-run the existing unit/integration
   suites afterwards and commit the header change separately.

## 2. What is parsed

All log text is decoded with `errors=replace` (the historical logs contain
stray bytes). The following lines are recognised:

| Log line | Use |
|---|---|
| `[PATH] target=… actual=… err=… axis=YAW/PITCH/DIAG gspSpeed(…)` | 50 Hz angle samples (primary, high precision); `axis=DIAG` gives yaw/pitch, single-axis gives one |
| `[PATH] after stepWithError… cmdToGsp=yaw/pitch` | raw wire command, fallback when host-speed trace is absent |
| `[PATH] onTrackerSpeed -> host.setControlSpeed yaw=… pitch=…` | **wire command including bias** (primary for edges/bias) |
| `[PATH] onTrackerSpeed bias=… corr=…` | context (bias compensation enabled) |
| `[PLANT] id=… t=… cmd=…/… actual=…/… err=…/… axis=AUTO` | aligned `(t,cmd,actual)` samples, parsed and kept as an explicit cross-check (3-decimal print resolution) |
| `[PLANT] SUMMARY … edges=… auto=…` | excitation sanity check |
| `[METRIC] axis=… settle=… TV=… cmdFlip=…` | closed-loop context only |
| `[PATH] UART TX func=0x5(STATUS) …` | STATUS request timestamps |
| `[AUTOTUNE] started/step/RESULT/stopped` | excitation context |

## 3. Estimators (exact definitions, implemented in `identify.py`)

Let `dt` be the median `[PATH]` sample period (expected 20 ms), `cmd` the wire
command, `angle` the telemetry angle, and `v = d(angle)/dt` the speed.

1. **delayTicks** — command edges are `|Δcmd| > 5 deg/s` with a sustained
   command `|cmd| >= 8 deg/s` and a near-stationary pre-edge angle (so PID
   micro-flips are rejected). For each edge, take the first `|Δangle| >
   max(0.02 deg, 2 quanta)` **in the direction of the new command**; delay is
   `t(first change) − t(edge)`. Median over **≥6 edges**; `delayTicks =
   round(median_ms/dt)`. A differenced cross-correlation of `Δcmd` vs `Δv`
   (signed and absolute) is reported as a **cross-check only**: under closed
   loop the signed correlation is often inverted by feedback, so it does not
   veto the edge-based estimate.
2. **rateTauS** — for each edge, after the measured delay, smooth `v` with a
   3-sample moving average (resonance pre-smoothing), set `v_inf = median(last
   4 samples)`, and fit `ln|v_inf − v(t)|` vs `t` by least squares. `tau =
   −1/slope`; keep fits with `R² >= 0.60`, report median tau and median R².
3. **resonanceWn / resonanceZeta** — detrend `v` in the post-step window with a
   centered 9-sample moving average; count zero crossings of the residual
   (**<3 crossings ⇒ invalid/null**). Half-period = median crossing spacing,
   `wn = 2π/period`. Fit `ln(peak |residual|)` vs half-cycle index; log
   decrement `δ = −2·slope`, `zeta = δ / sqrt(4π² + δ²)`.
4. **biasYawDegS / biasPitchDegS** — stationary Hold windows: ≥10 consecutive
   samples where peak-to-peak angle rate `< 0.01 deg/s` (`--hold-rate`). Take the
   mean wire command per axis in each window, discard windows with
   `|cmd| > 3 deg/s` (stalled, not Hold), then median across ≥3 windows.
   Spread (stdev) is reported. A relaxed 0.30 deg/s diagnostic is stored in
   `raw` but never used as the field value.
5. **angleQuantDeg** — histogram of `|Δangle|` in **micro-degrees** (bin
   default 10 µdeg). Choose the smallest bin with ≥3 hits whose integer
   multiples explain ≥80% of nonzero diffs (Qt's `<<` print rounding is
   allowed for: `--print-resolution`, default 100 µdeg). Refine with the median
   of one-quantum diffs.
6. **STATUS timings** — median gap between consecutive `[PATH] UART TX
   func=0x5` lines ⇒ `statusPollMs`; p95/max gaps ⇒ `statusGapP95Ms`,
   `statusGapMaxMs`; for each poll, first angle change within 100 ms ⇒
   `statusReplyMs` (median), `statusReplyP95Ms`, `statusReplyCount`. Reply time
   is limited by the 50 Hz angle trace resolution.

Known limitation: tau/resonance are measured through the running PID loop, not
with an open-loop plant step. They are real board observations, but if the fit
quality gates fail the fields are `null` rather than guessed.

## 4. `model.json` shape

Top-level keys are exactly the `GspPlantConfig::defaults()` field names —
`dtS`, `delayTicks`, `resonanceWn`, `resonanceZeta`, `rateTauS`, `biasYawDegS`,
`biasPitchDegS`, `angleQuantDeg`, `cmdLimitDegS`, `crossCoupling`, `dir` — plus
STATUS timing fields (`statusPollMs`, `statusReplyMs`, `statusReplyP95Ms`,
`statusGapP95Ms`, `statusGapMaxMs`, `statusReplyCount`), plus `_meta`,
`validity` and `rawSamples`.

Each field object is:

```json
"delayTicks": {
  "value": 4,
  "unit": "control ticks",
  "source": "board measurement 2026-11-26",
  "estimated": false,
  "rawSamples": { "edges": [ ... ] }
}
```

`cmdLimitDegS` and `crossCoupling` are always `null`: measuring them would
require direct motion commands, which this harness deliberately never sends.
`dir` is measured from the sign of the angle response after an edge. Every
unmeasurable field is `null` with `estimated:false`; `model.template.json` is
the empty starting shape. Raw arrays are bounded (240 per field, 300 global)
and `rawSamples.rawTruncated` says whether the global array was cut.

## 5. Dry-run on historical logs (no board access)

Both historical logs were captured with the **old slew units**; `identify.py`
detects this from peak rates >80 deg/s at `|cmd| ≈ 30 deg/s` and marks **every**
validity entry `false` with `historicalInvalid: true`. The numbers below are
therefore diagnostics, **not constants to copy**:

```bash
python3 Software/tests/platform_id/identify.py \
    --log /tmp/goen_diag2.log --out /tmp/goen_diag2_model.json
python3 Software/tests/platform_id/identify.py \
    --log /tmp/goen_damp.log --out /tmp/goen_damp_model.json
```

| Field | `/tmp/goen_diag2.log` | `/tmp/goen_damp.log` | Usable? |
|---|---|---|---|
| `dtS` | 0.020 s | 0.020 s | no (historical) |
| `delayTicks` | 4 (12 edges, median ≈81 ms) | 4 (10 edges) | no |
| `rateTauS` | 0.08936 s (R²≥0.6, 3 fits) | 0.12799 s (2 fits) | no |
| `resonanceWn` | 157.08 rad/s | 104.72 rad/s | no |
| `resonanceZeta` | 0.0435 | 0.0293 | no |
| `biasYawDegS` / `biasPitchDegS` | `null` (no 0.01 deg/s Hold); relaxed diagnostic ≈ +0.55 / −0.29 | `null` | no |
| `angleQuantDeg` | 0.000671 deg | 0.000680 deg | no (but consistent between logs) |
| `dir` | +1 (15/15 edges) | +1 (10/10 edges) | no |
| `statusPollMs` | 16.0 ms | 16.0 ms | no |
| `statusReplyMs` / p95 | 16.0 / 25.0 ms | 16.0 / 25.8 ms | no |
| `statusGapP95Ms` / max | 54 / 87 ms | 64 / 81 ms | no |

The fitted header guesses (`delay=5 ticks`, `tau=0.06 s`, `wn=25 rad/s`,
`zeta=0.30`, `bias=+0.627131/−0.307684`, `quant=0.0013 deg`) are **not**
confirmed by these logs: the old firmware's violent motion makes tau/resonance
and Hold-bias unmeasurable. Re-run steps 1–7 after the slew fix.

## 6. Verification performed for this harness

* `identify.py` parsed both historical logs (binary bytes tolerated), produced
  the table above, and wrote JSON with the exact field set and `validity` map.
* `model.template.json` and `identify.py --out` were compared key-by-key.
* `send_cmd.py --dry-run` was exercised; `collect.sh --dry-run` without a marker
  correctly refuses with exit 3. **No UDP packet was sent and no daemon or
  config was touched.**
