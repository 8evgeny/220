/*
 * sim_core.js — shared, pure-JavaScript simulation core for the tracking visualizer.
 *
 * Models: PID (legacy discrete form) + rest-to-rest trapezoidal/triangle reference
 * profile + calibrated GSP platform (command delay, first-order rate lag, lightly
 * damped 2nd-order resonance, drift bias, quantization, rate integration).
 * Also models the FINAL production autotuner (auto_tuner.cpp): with the
 * quality hook it DISCOVERS a Kp/Kd pair via a 4x3 grid (one alternating
 * probe step per pair), then runs +5/0/-5/0 on that pair on YAW and PITCH
 * (32 steps / 16 diagonal). Without the hook the legacy 3-candidate path
 * (24 / 12) is preserved. Command-quality cost, +1e7 disqualification and
 * early CAND REJECT mirror auto_tuner.cpp/.h. Optional cfg.chatter injects
 * the host-style command chatter into the hook (the plant stays clean).
 *
 * Runtime constraints (important for both targets):
 *   - no DOM, no Qt, no console, no Date, no Math.random
 *   - no ES modules, no import/export, ES5 syntax only
 *   - a single top-level `var GoenSim = (function(){ ... })();`
 *
 * Browser:  <script src="sim_core.js"></script>  -> GoenSim.run(cfg)
 * QML:      import "sim_core.js" as Sim          -> Sim.GoenSim.run(cfg)
 *           (QML exposes top-level vars of an imported JS file as properties
 *           of the import namespace; the very same file therefore works in both.)
 *
 * Public API: run(cfg), compare(cfg), runAutotune(cfg), runAutotuneCheck(cfg),
 * acceptanceSuite(cfg), defaults, selftest.
 *
 * R27 option `modelSource: "fitted" | "in_service"` affects ONLY the
 * theoretical bound (`theoreticalMin()` / `boundCheck()`); it never changes
 * the plant simulation, any threshold, or the default. Default "fitted" is
 * byte-identical to the pre-R27 baseline (no new result fields at all).
 * In "in_service" mode the measured board values are read from the JS mirror
 * of fixtures/platform_model_v2.json (this file has no filesystem access by
 * design; run_acceptance.js verifies the mirror against the fixture).
 * tauMs stays PROVISIONAL: the n=3 value 0.103405 ms is being reworked by
 * another agent, so the honest fitted 60 ms fallback is used and flagged.
 * Every returned value is JSON-compatible (plain objects/arrays/numbers/strings).
 */

var GoenSim = (function () {
    "use strict";

    /* Exact defaults from the API contract. */
    var DEFAULTS = {
        dtMs: 20,
        stepDeg: 10,
        /* Clean pair from the calibrated-plant sweep: Kp=3/Kd=6 still shows
           cmdFlip=2 / over=1.99°, Kp=2/Kd=6 is clean (0 flips, 0 over). */
        kp: 2,
        kd: 6,
        ki: 0,
        /* FITTED, NOT MEASURED (slew/accel absent from every board log). */
        slewDegS: 30,
        /* FITTED, NOT MEASURED: identify.py delayTicks valid=false, n=0. */
        delayMs: 100,
        /* FITTED, NOT MEASURED: identify.py rateTauS valid=false, n=0. */
        tauMs: 60,
        /* FITTED, NOT MEASURED: identify.py resonanceWn valid=false, n=0.
           Preliminary 130.9 rad/s had n=2 and is deliberately NOT applied. */
        resHz: 4,
        /* FITTED, NOT MEASURED: identify.py resonanceZeta valid=false, n=0. */
        zeta: 0.3,
        /* FITTED, NOT MEASURED: config.ini / relaxed diagnostic only,
           identify.py bias* valid=false, n=0. */
        biasYaw: 0.627131,
        biasPitch: -0.307684,
        /* AUTHORITY [R26] on board 2026-10-05: identify.py angleQuantDeg
           valid=true, n=428, raw journald [PATH] actual (6 significant digits)
           = QUANTUM OF THE 6-DIGIT TEXTUAL ANGLE REPRESENTATION. Was 0.0013
           (fitted). NOT changed to influence any verdict. The in-service
           platform_model.json `quantDeg` (0.000732 -> 0.001404 -> 0.001373 deg,
           alt cluster 0.003418) is a DIFFERENT observable — the |delta angle|
           between consecutive 20 ms STATUS frames during a P0-P3 excitation
           sweep — renamed IN THE PRODUCER to angleStatusIncrementDeg (same
           precedent as statusGapInternalMs). It is NOT a second measurement
           of this quantum and is NEVER substituted for it. */
        quantDeg: 0.00067,
        useTrapezoid: true,
        /* Velocity feedforward from the REFERENCE trapezoid trajectory.
           Units: PID output and v_ref are both deg/s (scaleV = 1), so kffV=1
           maps velocity 1:1; a_ref is deg/s^2 and scaleA = dtMs/1000 [s]. */
        useFeedForward: true,
        /* Node sweep (kffV 0/0.5/1/1.5 x Kp 2/3/5, Kd=6): kffV=1 causes
           1.17° trajectory overshoot at Kp=2; 0.3 is the largest sampled
           gain with zero overshoot and the shortest settle (1420 ms). */
        kffV: 0.3,
        kffA: 0.0,
        /* R25 (Фаза 3, «Новый закон управления») — ОПЦИЯ, дефолт = текущее
           поведение. controlLaw выбирает закон формирования команды в simulate():
             "pid"          — ПИД без FF (эквивалент useFeedForward:false);
             "ff"           — текущий закон: FF по v_ref(t) из theoreticalMin()
                              (траектория УЖЕ задержана на deadTimeMs), ПИД по
                              ошибке refY-measY. ДЕФОЛТ — байт-идентичен R24.
             "ff_lead"      — FF по v_ref(t+leadMs) (упреждение на dead time),
                              ПИД без коррекции предсказания;
             "ff_lead_pred" — то же + Smith-predictor: ПИД работает только по
                              остатку err - lagPred, где lagPred = refY(t) -
                              refY(t-leadMs) — предсказанное отставание.
           leadMs (мс) — величина упреждения для законов "ff_lead"/"ff_lead_pred";
           0 = упреждения нет. Ни один порог/константа модели не меняется. */
        controlLaw: "ff",
        leadMs: 0,
        /* FITTED, NOT MEASURED: formula argument only. a_real has NO certified
           board value (50..90 deg/s^2 is an unstable estimate). This conflicts
           with slewDegS=30 (~30 deg/s^2 ramp) — see MODEL_PROVENANCE and the
           `a_assumption` field of theoreticalMin(). NOT changed to force PASS. */
        accelDegS2: 200,
        /* FITTED, NOT MEASURED: no safe speed saturation was excited. */
        vmaxDegS: 30,
        durationMs: 4000,
        diagonal: false,
        action: "step",
        /* Production sends `applied + bias` on the wire to cancel a REAL
           platform drift of the opposite sign. Model that drift explicitly. */
        compensateDrift: true
    };

    /* ------------------------------------------------------------------
     * MODEL_PROVENANCE — ONE honest provenance table for every plant number.
     *
     * TWO real sources now exist and are BOTH recorded here:
     *   [R26] identify.py, board run 2026-10-05, raw journald [PATH]/[PLANT]
     *         trace (Software/tests/platform_id/BOARD_RUN.md). This is the
     *         authority for every value actually applied below, so far.
     *   [SVC] in-service platform_identifier.cpp -> platform_model.json,
     *         captured 2026-10-05T11:20:21Z (snapshot tests/unit/data/).
     *         Its measured claims are DISCLOSED via `inService` but are NOT
     *         applied while the disagreement is unresolved.
     * `measured:true` is used ONLY when validity[field].valid === true in
     * the authoritative source; every other numeric plant constant is
     * `fitted:true, measured:false` and is a host-model assumption, NOT a
     * board value. No field is fitted here to make a verdict PASS. No
     * numeric plant constant in this file was changed by adding provenance.
     *
     * quantDeg has NO dual-measured conflict any more. R26=0.00067 (n=428)
     * is the quantum of the 6-digit TEXTUAL angle representation in the
     * [PATH] trace (stable 0.000671..0.000680); the in-service STATUS-frame
     * |delta angle| (which drifted 0.000732 -> 0.001404 -> 0.001373 deg, alt
     * cluster 0.003418) is a DIFFERENT observable and has been RENAMED IN THE
     * PRODUCER to angleStatusIncrementDeg (the same precedent as
     * statusGapInternalMs / statusReplyProxyMs). Two different quantities must
     * never be cross-compared, so neither the stale 0.001404 constant nor a
     * "conflict / explained / relativeDiffPct" disclosure belongs here. R26
     * stays the single applied authority; no number was substituted.
     *
     * STATUS timing: R26 statusPollMs=16 (n=4968 UART TX interval) and
     * statusReplyMs=16 (n=626) stay authoritative. The in-service dump measures
     * different quantities — statusGapInternalMs=24 (n=255 marker gaps) and
     * statusReplyProxyMs=24 (n=140 first angle change = reply + mechanical lag).
     * They are disclosed under their own names, NOT compared with or
     * substituted into the R26 TX/reply fields.
     *
     * a_real is deliberately `value:null`: the 50..90 deg/s^2 figure is an
     * unstable estimate (A_REAL_ANALYSIS.md, IQR/median > 0.9), not a result.
     * ------------------------------------------------------------------ */
    var MODEL_PROVENANCE = {
        source: "R26 offline identify.py, board 2026-10-05 (authoritative for applied values)",
        inServiceSource: "in-service platform_identifier.cpp / platform_model.json (STATUS-frame |delta angle| renamed in the producer to angleStatusIncrementDeg; DIFFERENT observable, NOT applied and NOT compared)",
        dtMs: {
            value: 20, unit: "ms", measured: true, fitted: false,
            valid: true, n: 749, field: "dtS",
            authority: "R26 offline identify.py (valid=true, n=749)",
            source: "R26 offline: raw journald control-sample cadence",
            inService: "SVC 20 ms n=732, measured=true — same value, no conflict"
        },
        quantDeg: {
            value: 0.00067, unit: "deg", measured: true, fitted: false,
            valid: true, n: 428, field: "angleQuantDeg",
            /* SINGLE authority: the quantum of the 6-significant-digit TEXTUAL
               angle representation in the raw journald [PATH] trace (stable
               0.000671..0.000680). The in-service STATUS-frame |delta angle| is
               a DIFFERENT observable, renamed in the producer to
               angleStatusIncrementDeg (cf. statusGapInternalMs); it is NOT a
               second measurement of this quantum, so no conflict / altValue /
               relativeDiffPct / explained disclosure belongs here and no
               number was substituted. */
            authority: "R26 offline identify.py (valid=true, n=428, raw journald [PATH] actual, 6 significant digits) — applied value; in-service STATUS increment is a different observable, NOT adopted and NOT compared",
            method: "histogram80 on raw journald [PATH] actual, 6 significant digits (n=428)",
            source: "R26 offline identify.py (valid=true, n=428)"
        },
        delayMs: {
            value: 100, unit: "ms", measured: false, fitted: true,
            valid: false, n: 0, field: "delayTicks",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 delayTicks valid=false, n=0",
            inService: "SVC claims measured 100 ms n=11 (disclosed, NOT applied)"
        },
        tauMs: {
            value: 60, unit: "ms", measured: false, fitted: true,
            valid: false, n: 0, field: "rateTauS",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 rateTauS valid=false, n=0",
            inService: "SVC claims 225.618579 ms n=1 (below n>=3 floor, NOT applied)"
        },
        resHz: {
            value: 4, unit: "Hz", measured: false, fitted: true,
            valid: false, n: 0, field: "resonanceWn",
            note: "preliminary 130.9 rad/s had n=2 and is NOT applied",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 resonanceWn valid=false, n=0",
            inService: "SVC claims 12.5 Hz n=4 (disclosed, NOT applied)"
        },
        zeta: {
            value: 0.3, unit: "-", measured: false, fitted: true,
            valid: false, n: 0, field: "resonanceZeta",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 resonanceZeta valid=false, n=0",
            inService: "SVC claims 0.041478 n=4 (disclosed, NOT applied)"
        },
        biasYaw: {
            value: 0.627131, unit: "deg/s", measured: false, fitted: true,
            valid: false, n: 0, field: "biasYawDegS",
            note: "config.ini / relaxed diagnostic, not a valid Hold measurement",
            authority: "FITTED host assumption — both sources mark valid=false",
            source: "R26 biasYawDegS valid=false; SVC fitted default",
            inService: "SVC valid=false, n=0, fitted=true — agrees on 'not measured'"
        },
        biasPitch: {
            value: -0.307684, unit: "deg/s", measured: false, fitted: true,
            valid: false, n: 0, field: "biasPitchDegS",
            note: "diagnostic only, valid=false",
            authority: "FITTED host assumption — both sources mark valid=false",
            source: "R26 biasPitchDegS valid=false; SVC fitted default",
            inService: "SVC valid=false, n=0, fitted=true — agrees on 'not measured'"
        },
        slewDegS: {
            value: 30, unit: "deg/s", measured: false, fitted: true,
            valid: false, n: 0, field: null,
            note: "host drive slew limit; no accel/slew field exists in board logs",
            authority: "FITTED host assumption — no board field in either source",
            source: "host drive limit; neither R26 nor SVC measured it",
            inService: "SVC slewDegS valid=false, fitted=true"
        },
        accelDegS2: {
            value: 200, unit: "deg/s^2", measured: false, fitted: true,
            valid: false, n: 0, field: null,
            note: "theoreticalMin() argument; NOT substituted with the estimate",
            authority: "FITTED formula assumption — conflicts with slewDegS=30 ramp",
            source: "theoreticalMin() formula argument, not a board field",
            inService: "SVC accelDegS2 valid=false, fitted=true"
        },
        aReal: {
            value: null, unit: "deg/s^2", measured: false, fitted: true,
            valid: false, n: 0, field: null,
            note: "estimate 50..90 deg/s^2 is NOT certified; never applied",
            authority: "NONE — value:null, no certified measurement exists",
            source: "A_REAL_ANALYSIS.md (unstable estimate, never applied)",
            inService: "SVC aReal null, valid=false, not certified"
        },
        vmaxDegS: {
            value: 30, unit: "deg/s", measured: false, fitted: true,
            valid: false, n: 0, field: "cmdLimitDegS",
            note: "no safe saturation excited on the board",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 cmdLimitDegS valid=false, n=0",
            inService: "SVC cmdLimitDegS valid=false, fitted=true — agrees"
        },
        crossCoupling: {
            value: 0, unit: "-", measured: false, fitted: true,
            valid: false, n: 0, field: "crossCoupling",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 crossCoupling valid=false, n=0",
            inService: "SVC claims 0.012001 n=2 (below n>=3 floor, NOT applied)"
        },
        dir: {
            value: 1, unit: "+1/-1", measured: false, fitted: true,
            valid: false, n: 0, field: "dir",
            authority: "FITTED host assumption — no authoritative measurement applied",
            source: "R26 dir valid=false, n=0",
            inService: "SVC claims +1 n=11 (disclosed, NOT applied)"
        },
        statusPollMs: {
            value: 16, unit: "ms", measured: true, fitted: false,
            valid: true, n: 4968, field: "statusPollMs",
            authority: "R26 offline identify.py (raw journald STATUS TX interval) — authoritative; in-service markers do NOT measure this quantity",
            source: "R26 statusPollMs valid=true, n=4968, median UART TX func=0x5(STATUS) interval",
            inService: "v3 marker ring reports statusGapInternalMs=24 (n=255, spread=21): a DIFFERENT quantity, NOT compared with this TX interval"
        },
        statusReplyMs: {
            value: 16, unit: "ms", measured: true, fitted: false,
            valid: true, n: 626, field: "statusReplyMs",
            note: "resolution limited by the 50 Hz angle trace",
            authority: "R26 offline identify.py (raw journald STATUS TX trace) — authoritative; in-service markers do NOT measure this quantity",
            source: "R26 statusReplyMs valid=true, n=626",
            inService: "v3 marker ring reports statusReplyProxyMs=24 (n=140, spread=21): first angle change after STATUS = reply + mechanical lag, NOT a clean reply"
        },
        /* v3 in-service marker metrics. Both are honest measurements of
           quantities OTHER than the R26 TX interval / reply latency above;
           they are reported under their own names and never compared as if
           they were statusPollMs / statusReplyMs. */
        statusGapInternalMs: {
            value: 24, unit: "ms", measured: true, fitted: false,
            valid: true, n: 255, field: "statusGapInternalMs",
            method: "median gap of internal STATUS RX frame markers (spread=21 ms)",
            authority: "in-service platform_identifier.cpp marker ring only — not authority for statusPollMs",
            source: "platform_model.json v3: statusPollMs key renamed to statusGapInternalMs (internal marker gaps)",
            inService: "snapshot key 'statusPollMs' (v3) is a gap between internal markers, NOT the R26 UART TX interval"
        },
        statusReplyProxyMs: {
            value: 24, unit: "ms", measured: true, fitted: false,
            valid: true, n: 140, field: "statusReplyProxyMs",
            method: "median first motor-angle change after a STATUS frame (spread=21 ms) — proxy, reply + mechanical lag",
            authority: "in-service platform_identifier.cpp marker ring only — not authority for statusReplyMs",
            source: "platform_model.json v3: statusReplyMs key renamed to statusReplyProxyMs (reply proxy)",
            inService: "snapshot key 'statusReplyMs' (v3) includes mechanical lag, NOT the clean R26 reply latency"
        },
        statusReplyP95Ms: {
            value: 60, unit: "ms", measured: true, fitted: false,
            valid: true, n: 626, field: "statusReplyP95Ms",
            authority: "R26 offline identify.py (diagnostic percentile, not substituted)",
            source: "R26 statusReplyP95Ms valid=true, n=626",
            inService: "SVC has no STATUS reply percentile"
        },
        statusGapP95Ms: {
            value: 22, unit: "ms", measured: true, fitted: false,
            valid: true, n: 4968, field: "statusGapP95Ms",
            authority: "R26 offline identify.py (diagnostic percentile, not substituted)",
            source: "R26 statusGapP95Ms valid=true, n=4968",
            inService: "SVC has no STATUS gap trace"
        },
        statusGapMaxMs: {
            value: 49, unit: "ms", measured: true, fitted: false,
            valid: true, n: 4968, field: "statusGapMaxMs",
            authority: "R26 offline identify.py (diagnostic maximum, not substituted)",
            source: "R26 statusGapMaxMs valid=true, n=4968",
            inService: "SVC has no STATUS gap trace"
        },
        statusReplyCount: {
            value: 626, unit: "count", measured: true, fitted: false,
            valid: true, n: 626, field: "statusReplyCount",
            authority: "R26 offline identify.py (usable poll/reply pairs)",
            source: "R26 statusReplyCount valid=true, n=626",
            inService: "SVC has no STATUS reply count"
        },
        metricCmdFlip: {
            value: 1, unit: "count", measured: true, fitted: false,
            valid: true, n: 5, field: "metricCmdFlip",
            authority: "R26 offline [METRIC] trace (closed-loop quality observation)",
            source: "R26 metricCmdFlip valid=true, n=5",
            inService: "SVC has no [METRIC] field"
        },
        metricTvDegS: {
            value: 5.1, unit: "deg/s", measured: true, fitted: false,
            valid: true, n: 5, field: "metricTvDegS",
            authority: "R26 offline [METRIC] trace (closed-loop quality observation)",
            source: "R26 metricTvDegS valid=true, n=5",
            inService: "SVC has no [METRIC] field"
        },
        conflict: {
            fieldFormula: "accelDegS2",
            formulaValueDegS2: 200,
            fieldPlant: "slewDegS",
            plantRampDegS2: 30,
            measured: false,
            note: "200 deg/s^2 (formula) vs ~30 deg/s^2 (modelled drive ramp); " +
                  "a_real NOT measured. T_phys is conditional on the unmeasured " +
                  "200 assumption; no number was substituted to change a verdict."
        },
        /* NO dual-measured conflict remains. R26 angleQuantDeg (0.00067 deg)
           is the quantum of the 6-digit TEXTUAL angle representation; the
           in-service STATUS-frame |delta angle| (0.000732 -> 0.001404 ->
           0.001373 deg, alt 0.003418) is a DIFFERENT observable and was RENAMED
           IN THE PRODUCER to angleStatusIncrementDeg (the same precedent as
           statusGapInternalMs / statusReplyProxyMs). Two different quantities
           must never be cross-compared: there is no >25% disagreement to
           explain, no authority tie, and no value was substituted. The generic
           25% dual-measured gate is UNCHANGED for genuinely comparable fields;
           it simply never applies to this pair. */
        measuredFieldConflicts: []
    };

    /* ------------------------------------------------------------------
     * R27 — IN-SERVICE MEASURED MODEL (JS mirror of the fixture).
     *
     * Canonical source: fixtures/platform_model_v2.json (copied verbatim from
     * the in-service platform_identifier.cpp run 2026-10-05T11:42:49Z).
     * sim_core.js must stay pure ES5 with no I/O, so only the fields used by
     * the theoretical bound are mirrored here; run_acceptance.js checks the
     * mirror against the fixture on every CLI run (informational check).
     *
     * HONEST LIMITS — none of these was "upgraded" to a certified value:
     *  - tauMs: valid=true but n=3 and 0.103405 ms is PROVISIONAL (another
     *    agent is fixing it). The fitted 60 ms fallback stays in the bound;
     *    `tauProvisional:true` is returned with every in_service result.
     *  - aReal: null / valid=false / aRealCertified=false. The 30 °/s² slew
     *    ramp and accelDegS2=200 remain FITTED and are merely reported as an
     *    alternative, never substituted into the nominal verdict.
     *  - vmaxLowerBound=0 (valid=false) is not a certified vmax; vmax=30 stays
     *    fitted. Status 24/24, delay 80, resHz 12.5, zeta 0.013627 and
     *    quantDeg 0.000732 are measured=true, valid=true in the fixture.
     *  - the v2 fixture keys statusPollMs/statusReplyMs are kept below ONLY as
     *    a byte-identical mirror for run_acceptance.js. Semantically they are
     *    statusGapInternalMs / statusReplyProxyMs (different quantities), so
     *    theoreticalMin() must NOT substitute them for the R26-authoritative
     *    TX interval / reply latency.
     * ------------------------------------------------------------------ */
    var IN_SERVICE_MODEL = {
        fixture: "fixtures/platform_model_v2.json",
        generatedUtc: "2026-10-05T11:42:49Z",
        aRealCertified: false,
        measured: {
            delayMs: 80,            /* field delayTicks, valid=true, n=21 */
            resHz: 12.5,            /* field resonanceWn, valid=true, n=6 */
            zeta: 0.013627,         /* field resonanceZeta, valid=true, n=6 */
            /* LEGACY v2 mirror keys: same numbers, correct semantic names are
               the two fields below. Kept for the fixture-mirror check only. */
            statusPollMs: 24,       /* -> statusGapInternalMs, n=255 */
            statusReplyMs: 24,      /* -> statusReplyProxyMs, n=130 */
            statusGapInternalMs: 24, /* marker gaps, n=255, spread=21 */
            statusReplyProxyMs: 24,  /* first angle change after STATUS, n=140 */
            quantDeg: 0.000732      /* field angleQuantDeg, valid=true, n=4136 */
        },
        statusTimingSemantics: {
            authorityPollMs: "R26 statusPollMs=16 (UART TX interval, n=4968)",
            authorityReplyMs: "R26 statusReplyMs=16 (raw journald reply, n=626)",
            statusGapInternalMs: "in-service internal STATUS marker gaps: 24 ms, n=255, spread=21 — different quantity",
            statusReplyProxyMs: "in-service first motor-angle change after STATUS: 24 ms, n=140, spread=21 — reply + mechanical lag"
        },
        tauProvisional: {
            valueMs: 0.103405, n: 3, valid: true, halfIqrMs: 0.013858,
            certified: false,
            note: "PROVISIONAL: under correction by another agent; NOT substituted"
        },
        tauFallbackMs: 60,          /* DEFAULTS.tauMs, fitted */
        uncertified: {
            aReal: null,            /* valid=false, n=0 */
            vmaxLowerBound: { value: 0, valid: false, n: 8,
                              note: "attained speed only; no plateau => not certified" }
        },
        fittedKept: ["tauMs (provisional fallback 60 ms)", "accelDegS2=200",
                     "slewDegS=30", "vmaxDegS=30", "loopJitterMs=5", "biasYaw/biasPitch"],
        note: "in_service substitutes measured delay/resHz/zeta/status/quant " +
              "into the theoretical bound ONLY; aReal and drive ramp stay unfitted."
    };

    function hasOwn(obj, key) {
        return !!obj && Object.prototype.hasOwnProperty.call(obj, key);
    }

    /* Defaults from production auto_tuner.h (plant defaults are inherited from
       DEFAULTS above; stepDeg is overridden to 5 for the autotune scenarios). */
    var AUTOTUNE_DEFAULTS = {
        stepDeg: 5,
        maxApproachMs: 2500,
        holdMs: 900,
        bandDeg: 0.4,
        settleDwellMs: 200,
        angleTolDeg: 0.6,
        // Стартовая точка демонстрации: единичные коэффициенты (ещё не настроены).
        initialKpYaw: 1, initialKdYaw: 0,
        initialKpPitch: 1, initialKdPitch: 0,
        /* Production host test (cfgForChatter): base Kd=1, kdMax=6 so the
           grid's kdMul=6 reaches exactly Kd=6. The tuner is NOT told that
           this is the clean pair — it measures every grid pair itself. */
        baseKpYaw: 5,
        baseKdYaw: 1,
        baseKpPitch: 5,
        baseKdPitch: 1,
        /* FINAL production tuner: NO clean pair is hard-coded. With the
           quality hook connected it DISCOVERS one via a two-stage grid:
           4 Kp multipliers x 3 Kd multipliers = 12 probe steps per axis,
           then the full +5/0/-5/0 pattern on the best compliant pair.
           Without the hook the legacy 3-candidate path (24/12) is kept. */
        /* Production auto_tuner.cpp: kGridKpMul {0.2,0.4,0.6,1.0} and
           kGridKdMul {0,2,6}; Kp 1/2/3/5, Kd ×0/×2/×6 at base 5/1, stepDeg=5.
           Kp·stepDeg is capped by kpCap = 30/stepDeg in sanitizeAutotune(). */
        gridKpMuls: [0.2, 0.4, 0.6, 1.0],   // Kp 1/2/3/5 at stepDeg=5
        gridKdMuls: [0.0, 2.0, 6.0],        // Kd x0/x2/x6
        legacyKpMuls: [0.6, 1.0, 1.2],
        legacyKdMuls: [1.0, 1.0, 1.0],
        kdMax: 6,
        /* Deterministic surrogate of unit/test_auto_tuner.cpp: the quality
           hook sees a +/-modeAmp command mode once the raw command is inside
           +/-0.5 deg/s (settled). modeAmp = max(0, 4*Kp - 0.3*Kd - 6); the
           plant itself is NOT modified. Set chatter:false for a clean hook. */
        chatter: true,
        bothChannels: false,
        diagonal: false,
        /* Early rejection: a completed step with cmdFlip>2, TV>80 °/s or
           over>1° rejects the WHOLE candidate — its remaining steps are
           recorded but NOT driven through the plant. Probe pairs are never
           skipped; Final candidates are (32/16 accounted, 24/12 legacy). */
        rejectUnstableCandidates: true,
        rejectOverDeg: 1.0,
        /* Legacy field, kept for config compatibility; no longer used:
           settle time does NOT reject a candidate in the production tuner. */
        rejectSettleMs: 1500
    };

    /* ------------------------------------------------------------------
     * Platform profiles — TARGET (RK3588 + Mali G610) vs HOST emulators.
     *
     * Honesty rules:
     *  - values present in the board traces / config are marked as such via
     *    `source: "board-derived"`; anything NOT independently measured is
     *    listed in `estimated` with value true (no invented precision);
     *  - host OpenCL numbers are SETUP / PLATFORM-DEVICE-QUERY smokes, NOT
     *    control-loop latency (opencl_gpu_bridge/README.md, 2026-11-26);
     *  - board measurement is still required to validate every `estimated`
     *    field before using this bound as a hardware criterion.
     * ------------------------------------------------------------------ */
    var PLATFORMS = {
        rk3588_mali: {
            source: "board-derived",
            cpuScore: 1.0,                  /* FITTED, NOT MEASURED: no benchmark */
            gpuOpenCL: "Mali G610 (Valhall)",
            delayMs: 100,                   /* FITTED, NOT MEASURED (identify.py
                                               delayTicks valid=false, n=0) */
            /* All STATUS fields below are MEASURED on board 2026-10-05,
               identify.py valid=true. They are NOT in `estimated`. */
            statusPollMs: 16,               /* n=4968; matches config.ini Status_Poll_MS */
            statusReplyMs: 16,              /* n=626 (was 4.9 from byte arithmetic) */
            statusReplyP95Ms: 60,           /* n=626; diagnostic percentile */
            statusGapP95Ms: 22,             /* n=4968; diagnostic percentile */
            statusGapMaxMs: 49,             /* n=4968; diagnostic maximum */
            statusReplyCount: 626,          /* n=626 usable poll/reply pairs */
            uartTxMs: 1.56,                 /* FITTED, NOT MEASURED: byte arithmetic */
            loopJitterMs: 5,                /* FITTED, NOT MEASURED: measured gap p95=22 /
                                               max=49 ms is a different quantity and is
                                               reported verbatim above, NOT substituted. */
            emulationOverheadMs: 0,         /* native target: no emulation tax */
            estimated: {
                /* Only still-FITTED fields remain. Measured STATUS fields were
                   removed, not relabelled: they are listed in `measured` below. */
                cpuScore: true, delayMs: true,
                uartTxMs: true, loopJitterMs: true
            },
            measured: {
                statusPollMs:       { value: 16, valid: true, n: 4968, fitted: false, source: "identify.py statusPollMs" },
                statusReplyMs:      { value: 16, valid: true, n: 626,  fitted: false, source: "identify.py statusReplyMs" },
                statusReplyP95Ms:   { value: 60, valid: true, n: 626,  fitted: false, source: "identify.py statusReplyP95Ms" },
                statusGapP95Ms:     { value: 22, valid: true, n: 4968, fitted: false, source: "identify.py statusGapP95Ms" },
                statusGapMaxMs:     { value: 49, valid: true, n: 4968, fitted: false, source: "identify.py statusGapMaxMs" },
                statusReplyCount:   { value: 626, valid: true, n: 626, fitted: false, source: "identify.py statusReplyCount" }
            },
            fitted: {
                cpuScore:            { value: 1.0, measured: false, fitted: true, source: "host reference, no benchmark" },
                delayMs:             { value: 100, measured: false, fitted: true, source: "delayTicks valid=false, n=0" },
                uartTxMs:            { value: 1.56, measured: false, fitted: true, source: "byte arithmetic @115200" },
                loopJitterMs:        { value: 5, measured: false, fitted: true, source: "not independently measured" },
                emulationOverheadMs: { value: 0, measured: false, fitted: true, source: "native target, no emulation tax" }
            },
            notes: "statusPollMs=16, statusReplyMs=16, statusReplyP95Ms=60, " +
                   "statusGapP95Ms=22, statusGapMaxMs=49 MEASURED 2026-10-05 " +
                   "(platform_id/identify.py, BOARD_RUN.md round 2, raw journald log). " +
                   "statusPollMs is the request interval already included in the " +
                   "16 ms reply latency: deadTimeMs does NOT add it a second time; " +
                   "p95/max are diagnostic percentiles, not nominal substitutions. " +
                   "delayMs=100 and loopJitterMs=5 are STILL FITTED (not measured); " +
                   "tauMs, resonance, zeta, bias, drive accel/slew/vmax NOT measured; " +
                   "Mali kernel timing NOT measured (PoCL is not representative). " +
                   "accelDegS2=200 is an unmeasured formula assumption conflicting " +
                   "with slewDegS=30 (~30 deg/s^2 ramp); see theoreticalMin().a_assumption."
        },
        x86_pocl: {
            source: "host-opencl-bridge-report",
            cpuScore: 1.0,                  /* reference host */
            gpuOpenCL: "PoCL 5.0 (CPU/LLVM, no real GPU)",
            delayMs: 100,                   /* same modelled plant delay */
            statusReplyMs: 0,               /* no real GSP UART on host */
            statusPollMs: 0,
            uartTxMs: 0,
            loopJitterMs: 0,                /* no measured host-loop jitter */
            openClSmokeMs: 193,             /* 193-197 ms platform/device query */
            emulationOverheadMs: 193,       /* charged once in the host bound */
            estimated: {
                delayMs: true, loopJitterMs: true, statusReplyMs: true,
                statusPollMs: true, uartTxMs: true
            },
            fitted: {
                /* Host emulator: no GSP UART, so ALL timing fields below are
                   assumptions, never presented as measured platform values. */
                cpuScore:            { value: 1.0, measured: false, fitted: true, source: "host reference, no benchmark" },
                delayMs:             { value: 100, measured: false, fitted: true, source: "same fitted plant delay" },
                statusReplyMs:       { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                statusPollMs:        { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                uartTxMs:            { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                loopJitterMs:        { value: 0, measured: false, fitted: true, source: "no measured host-loop jitter" },
                openClSmokeMs:       { value: 193, measured: false, fitted: true, source: "SETUP/device-query smoke, not loop latency" },
                emulationOverheadMs: { value: 193, measured: false, fitted: true, source: "charged once in the host bound" }
            },
            notes: "PoCL smoke ~193-197 ms is SETUP/PLATFORM-QUERY time, " +
                   "NOT control-loop latency; PoCL compiles OpenCL on CPU"
        },
        x86_rtx5070: {
            source: "host-opencl-bridge-report",
            cpuScore: 1.0,                  /* host reference, no benchmark */
            gpuOpenCL: "NVIDIA CUDA ICD -> GeForce RTX 5070",
            delayMs: 100,                   /* same modelled plant delay */
            statusReplyMs: 0,               /* no real GSP UART on host */
            statusPollMs: 0,
            uartTxMs: 0,
            loopJitterMs: 0,
            openClSmokeMs: 3.17,            /* measured bridge platform/device query */
            emulationOverheadMs: 3.17,      /* charged once in the host bound */
            estimated: {
                delayMs: true, loopJitterMs: true, statusReplyMs: true,
                statusPollMs: true, uartTxMs: true
            },
            fitted: {
                /* Host emulator: no GSP UART, so ALL timing fields below are
                   assumptions, never presented as measured platform values. */
                cpuScore:            { value: 1.0, measured: false, fitted: true, source: "host reference, no benchmark" },
                delayMs:             { value: 100, measured: false, fitted: true, source: "same fitted plant delay" },
                statusReplyMs:       { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                statusPollMs:        { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                uartTxMs:            { value: 0, measured: false, fitted: true, source: "no real GSP UART on host" },
                loopJitterMs:        { value: 0, measured: false, fitted: true, source: "no measured host-loop jitter" },
                openClSmokeMs:       { value: 3.17, measured: false, fitted: true, source: "SETUP/device-query smoke, not loop latency" },
                emulationOverheadMs: { value: 3.17, measured: false, fitted: true, source: "charged once in the host bound" }
            },
            notes: "3.17 ms is the OpenCL bridge SETUP/DEVICE-QUERY smoke " +
                   "(~60x faster than PoCL), NOT control-loop latency"
        }
    };

    var FRAME_W = 1920;
    var FRAME_H = 1080;
    var FOV_YAW = 58.1;   /* deg, TV horizontal field of view */
    var FOV_PITCH = 45.1; /* deg, TV vertical field of view   */

    function clamp(v, lo, hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    /* Strict numeric coercion: numeric strings accepted, "2,5"/NaN/Inf -> default. */
    function val(cfg, key, def) {
        var v = cfg[key];
        if (v === null || v === undefined) { return def; }
        if (typeof v === "string") {
            if (v.replace(/^\s+|\s+$/g, "") === "") { return def; }
            v = Number(v);
        }
        if (typeof v !== "number" || !isFinite(v)) { return def; }
        return v;
    }

    function boolVal(cfg, key, def) {
        var v = cfg[key];
        if (v === null || v === undefined) { return def; }
        return !!v;
    }

    /* Sanitized config: keeps the simulation deterministic and JSON-safe.
       stepDefault lets runAutotune() inherit all plant defaults while using
       its own step amplitude (5 deg). */
    function sanitize(cfg, stepDefault) {
        var x = cfg || {};
        var o = {};
        var stepDef = stepDefault === undefined ? DEFAULTS.stepDeg : stepDefault;
        o.dtMs = Math.max(1, val(x, "dtMs", DEFAULTS.dtMs));
        o.durationMs = Math.max(0, Math.round(val(x, "durationMs", DEFAULTS.durationMs)));
        o.stepDeg = val(x, "stepDeg", stepDef);
        o.kp = val(x, "kp", DEFAULTS.kp);
        o.kd = val(x, "kd", DEFAULTS.kd);
        o.ki = val(x, "ki", DEFAULTS.ki);
        o.slewDegS = Math.max(0, val(x, "slewDegS", DEFAULTS.slewDegS));
        o.delayMs = Math.max(0, val(x, "delayMs", DEFAULTS.delayMs));
        o.tauMs = Math.max(0, val(x, "tauMs", DEFAULTS.tauMs));
        o.resHz = Math.max(0, val(x, "resHz", DEFAULTS.resHz));
        o.zeta = Math.max(0, val(x, "zeta", DEFAULTS.zeta));
        o.biasYaw = val(x, "biasYaw", DEFAULTS.biasYaw);
        o.biasPitch = val(x, "biasPitch", DEFAULTS.biasPitch);
        o.quantDeg = Math.max(0, val(x, "quantDeg", DEFAULTS.quantDeg));
        o.accelDegS2 = Math.max(0, val(x, "accelDegS2", DEFAULTS.accelDegS2));
        o.vmaxDegS = Math.max(0, val(x, "vmaxDegS", DEFAULTS.vmaxDegS));
        o.useTrapezoid = boolVal(x, "useTrapezoid", DEFAULTS.useTrapezoid);
        o.useFeedForward = boolVal(x, "useFeedForward", DEFAULTS.useFeedForward);
        o.kffV = val(x, "kffV", DEFAULTS.kffV);
        o.kffA = val(x, "kffA", DEFAULTS.kffA);
        /* R25 option. Only the four documented controlLaw values are honoured;
           anything else falls back to the legacy "ff" so no caller can silently
           switch the law. leadMs is clamped to >= 0. With the default "ff" the
           sanitized object gains two inert fields but every numeric result in
           run()/compare()/boundCheck()/acceptanceSuite()/runAutotune*() stays
           byte-identical (verified against the pre-edit baseline). */
        var cl = x.controlLaw;
        o.controlLaw = (cl === "pid" || cl === "ff" ||
                        cl === "ff_lead" || cl === "ff_lead_pred")
                       ? cl : DEFAULTS.controlLaw;
        o.leadMs = Math.max(0, val(x, "leadMs", DEFAULTS.leadMs));
        o.diagonal = boolVal(x, "diagonal", DEFAULTS.diagonal);
        o.compensateDrift = boolVal(x, "compensateDrift", DEFAULTS.compensateDrift);
        o.action = typeof x.action === "string" ? x.action : DEFAULTS.action;
        return o;
    }

    /* Autotune config = sanitized plant config + production tuner fields.
       `bothChannels` is a display hint only: channel is always "TV" in the
       samples; the physical scenario is driven by `diagonal`. */
    function sanitizeAutotune(cfg) {
        var x = cfg || {};
        var a = AUTOTUNE_DEFAULTS;
        var c = sanitize(x, a.stepDeg);

        c.maxApproachMs = Math.max(0, Math.round(val(x, "maxApproachMs", a.maxApproachMs)));
        c.holdMs = Math.max(0, Math.round(val(x, "holdMs", a.holdMs)));
        c.bandDeg = Math.max(0, val(x, "bandDeg", a.bandDeg));
        c.settleDwellMs = Math.max(0, Math.round(val(x, "settleDwellMs", a.settleDwellMs)));
        c.angleTolDeg = Math.max(0, val(x, "angleTolDeg", a.angleTolDeg));
        c.initialKpYaw = val(x, "initialKpYaw", a.initialKpYaw);
        c.initialKdYaw = val(x, "initialKdYaw", a.initialKdYaw);
        c.initialKpPitch = val(x, "initialKpPitch", a.initialKpPitch);
        c.initialKdPitch = val(x, "initialKdPitch", a.initialKdPitch);
        c.baseKpYaw = val(x, "baseKpYaw", a.baseKpYaw);
        c.baseKdYaw = val(x, "baseKdYaw", a.baseKdYaw);
        c.baseKpPitch = val(x, "baseKpPitch", a.baseKpPitch);
        c.baseKdPitch = val(x, "baseKdPitch", a.baseKdPitch);
        c.initialKpYaw = val(x, "initialKpYaw", a.initialKpYaw);
        c.initialKdYaw = val(x, "initialKdYaw", a.initialKdYaw);
        c.initialKpPitch = val(x, "initialKpPitch", a.initialKpPitch);
        c.initialKdPitch = val(x, "initialKdPitch", a.initialKdPitch);
        c.kdMax = Math.max(0, val(x, "kdMax", a.kdMax));
        c.chatter = boolVal(x, "chatter", a.chatter);
        c.rejectUnstableCandidates = boolVal(x, "rejectUnstableCandidates", a.rejectUnstableCandidates);
        c.rejectOverDeg = Math.max(0, val(x, "rejectOverDeg", a.rejectOverDeg));
        /* Kept only for old configs; production has no settle-time rejection. */
        c.rejectSettleMs = Math.max(0, val(x, "rejectSettleMs", a.rejectSettleMs));
        c.diagonal = boolVal(x, "diagonal", a.diagonal);
        c.bothChannels = boolVal(x, "bothChannels", a.bothChannels);
        /* 30 / max(0.1, stepDeg) — hardware rate limit, as in auto_tuner.cpp. */
        c.kpCap = 30 / Math.max(0.1, c.stepDeg);

        /* Both tables are constexpr in auto_tuner.cpp (kGridKpMul/kGridKdMul)
           — NOT configurable. Stale GUI fields candMuls/kpCap are ignored;
           Kp·stepDeg is limited only by kpCap = 30/stepDeg. */
        c.gridKpMuls = [a.gridKpMuls[0], a.gridKpMuls[1], a.gridKpMuls[2], a.gridKpMuls[3]];
        c.gridKdMuls = [a.gridKdMuls[0], a.gridKdMuls[1], a.gridKdMuls[2]];
        c.legacyKpMuls = [a.legacyKpMuls[0], a.legacyKpMuls[1], a.legacyKpMuls[2]];
        c.legacyKdMuls = [a.legacyKdMuls[0], a.legacyKdMuls[1], a.legacyKdMuls[2]];
        return c;
    }

    /* ------------------------------------------------------------------
     * Reference profile: rest-to-rest, zero overshoot.
     * D = |stepDeg|, Dcrit = vmax^2 / accel.
     *   D > Dcrit -> trapezoid: ta = vmax/accel, tc = (D-Dcrit)/vmax,
     *                           T = 2*ta + tc
     *   otherwise -> triangle:  tpk = sqrt(D/accel), T = 2*tpk
     * With useTrapezoid=false the reference is an immediate step at t=0.
     * ------------------------------------------------------------------ */
    function makeProfile(stepDeg, useTrapezoid, accel, vmax) {
        var D = Math.abs(stepDeg);
        var p = {
            sign: stepDeg < 0 ? -1 : 1,
            d: D,
            a: accel,
            vmax: vmax,
            mode: "zero",
            ta: 0, tc: 0, tp: 0, T: 0
        };
        if (!useTrapezoid || D <= 0) {
            /* Immediate step (or a zero command). */
            p.mode = useTrapezoid && D <= 0 ? "zero" : "step";
            return p;
        }
        if (accel <= 0 || vmax <= 0) {
            /* Degenerate profile -> treated as an immediate step. */
            p.mode = "step";
            return p;
        }
        var Dcrit = (vmax * vmax) / accel;
        if (D > Dcrit) {
            p.mode = "trap";
            p.ta = vmax / accel;
            p.tc = (D - Dcrit) / vmax;
            p.T = 2 * p.ta + p.tc;
        } else {
            p.mode = "tri";
            p.tp = Math.sqrt(D / accel);
            p.T = 2 * p.tp;
        }
        return p;
    }

    /* Signed profile position at time t (seconds). */
    function profilePos(p, t) {
        if (p.mode === "step") { return p.sign * p.d; }
        if (p.mode === "zero" || t <= 0) { return 0; }
        if (t >= p.T) { return p.sign * p.d; }

        var mag;
        if (p.mode === "trap") {
            var ta = p.ta, tc = p.tc, a = p.a, vm = p.vmax;
            if (t < ta) {
                mag = 0.5 * a * t * t;
            } else if (t < ta + tc) {
                mag = 0.5 * a * ta * ta + vm * (t - ta);
            } else {
                var rt = p.T - t;
                mag = p.d - 0.5 * a * rt * rt;
            }
        } else {
            /* triangle */
            if (t < p.tp) {
                mag = 0.5 * p.a * t * t;
            } else {
                var rtp = p.T - t;
                mag = p.d - 0.5 * p.a * rtp * rtp;
            }
        }
        return p.sign * mag;
    }

    /* Signed profile velocity (deg/s) — part of the profile definition. */
    function profileVel(p, t) {
        if (p.mode === "step" || p.mode === "zero" || t < 0) { return 0; }
        if (t >= p.T) { return 0; }
        var v;
        if (p.mode === "trap") {
            if (t < p.ta) { v = p.a * t; }
            else if (t < p.ta + p.tc) { v = p.vmax; }
            else { v = p.a * (p.T - t); }
        } else {
            v = t < p.tp ? p.a * t : p.a * (p.T - t);
        }
        return p.sign * v;
    }

    /* Signed profile acceleration (deg/s^2) — part of the profile definition. */
    function profileAcc(p, t) {
        if (p.mode === "step" || p.mode === "zero" || t < 0 || t >= p.T) { return 0; }
        if (p.mode === "trap") {
            if (t < p.ta) { return p.sign * p.a; }
            if (t < p.ta + p.tc) { return 0; }
            return -p.sign * p.a;
        }
        return t < p.tp ? p.sign * p.a : -p.sign * p.a;
    }

    function quantize(v, q) {
        if (!(q > 0)) { return v; }
        var r = Math.round(v / q) * q;
        return r + 0; /* normalize -0 */
    }

    /* ------------------------------------------------------------------
     * Shared PID + calibrated GSP plant, advanced one tick at a time.
     * run() and runAutotune() use this very same function, so their dynamics
     * (FIFO delay, lag, resonance, bias, slew, quantization) are identical.
     * enY/enP enable each axis; autotune drives YAW, PITCH or both.
     * ------------------------------------------------------------------ */
    /* Production smoothstep gate: FF is full only while the error is large
       (yaw 0.5..3 deg, pitch 1..4 deg) and fades to zero at the target, so
       reference FF cannot create overshoot near the landing. */
    function ffWeight(err, soft, full) {
        var q = clamp((Math.abs(err) - soft) / Math.max(0.01, full - soft), 0, 1);
        return q * q * (3 - 2 * q);
    }

    function createPlant(c) {
        var dtS = c.dtMs / 1000;

        /* Explicit physical drift of the GSP (deg/s), opposite to the bias
           added on the wire command. Production sends cmd = applied + bias
           precisely to cancel this drift; without it Ki=0 must hold a false
           steady error of -bias/kp. compensateDrift=false keeps the OLD
           (buggy) behaviour as a documented regression case. */
        var driftYawDegS = c.compensateDrift ? -c.biasYaw : 0;
        var driftPitchDegS = c.compensateDrift ? -c.biasPitch : 0;

        /* Command FIFO (delay in ticks). */
        var delayTicks = Math.round(c.delayMs / c.dtMs);
        if (delayTicks < 0) { delayTicks = 0; }
        var fifoY = [], fifoP = [], i;
        for (i = 0; i < delayTicks; i++) { fifoY.push(0); fifoP.push(0); }
        var fifoIdx = 0;

        /* First-order rate lag: backward Euler, alpha = dt / (tau + dt). */
        var lagAlpha = c.tauMs > 0 ? dtS / (c.tauMs / 1000 + dtS) : 1;

        /* 2nd-order resonance: x'' + 2*zeta*wn*x' + wn^2*x = wn^2*u.
           Semi-implicit Euler with substeps keeps it stable at any resHz. */
        var wn = 2 * Math.PI * c.resHz;
        var zeta = c.zeta;
        var sub = wn > 0 ? Math.max(1, Math.ceil(wn * dtS / 0.4)) : 1;
        var sdt = dtS / sub;

        /* Plant + controller states. */
        var yaw = 0, pitch = 0;
        var lagY = 0, lagP = 0;
        var resY = 0, resVy = 0, resP = 0, resVp = 0;
        var appliedY = 0, appliedP = 0; /* post-slew rate, before bias */
        var intY = 0, intP = 0;
        var errPrevY = 0, errPrevP = 0;
        var u, d;

        function clearYaw() {
            appliedY = 0; intY = 0; errPrevY = 0;
            lagY = 0; resY = 0; resVy = 0; yaw = 0;
        }
        function clearPitch() {
            appliedP = 0; intP = 0; errPrevP = 0;
            lagP = 0; resP = 0; resVp = 0; pitch = 0;
        }

        /* Returns measured/pre-integration and real/post-integration angles
           plus the wire commands (after slew + bias). */
        function step(refY, refP, kp, kd, enY, enP, ffY, ffP, predLagY, predLagP) {
            /* Optional reference feedforward (deg/s), added to the PID rate
               command BEFORE the unchanged clamp/slew/delay/lag/resonance.
               Autotune step references have zero velocity, so it is 0 there. */
            ffY = ffY || 0; ffP = ffP || 0;
            /* R25 Smith predictor: predLag (>= 0 deg) is the dead-time lag the
               controller already anticipates (refY(t) - refY(t - leadMs)). It
               is subtracted ONLY from the error used by the P/I/D terms, so
               the PID acts on the residual after the predicted lag; the FF
               smoothstep gate keeps using the RAW error (refY - measY). With
               predLag = 0 (default "ff", and every autotune/acceptance replay
               that calls step() with 8 args) pidErr === err, i.e. the legacy
               branch is numerically identical. */
            predLagY = predLagY || 0; predLagP = predLagP || 0;
            /* Measured angle = quantized plant angle (what PID actually sees). */
            var measY = enY ? quantize(yaw, c.quantDeg) : 0;
            var measP = enP ? quantize(pitch, c.quantDeg) : 0;

            /* --- PID (legacy discrete form) + slew limiter: yaw --- */
            var cmdY = 0, cmdP = 0;
            if (enY) {
                var errY = refY - measY;
                var pidErrY = predLagY ? (errY - predLagY) : errY;
                intY += pidErrY * dtS;
                u = kp * pidErrY + kd * (pidErrY - errPrevY) + c.ki * intY +
                    ffY * ffWeight(errY, 0.5, 3.0);
                u = clamp(u, -c.vmaxDegS, c.vmaxDegS);
                d = clamp(u - appliedY, -c.slewDegS * dtS, c.slewDegS * dtS);
                appliedY += d;
                errPrevY = pidErrY;
                /* Wire command AFTER slew + bias (yaw: +, pitch: -). */
                cmdY = appliedY + c.biasYaw;
            } else {
                clearYaw();
            }

            if (enP) {
                var errP = refP - measP;
                var pidErrP = predLagP ? (errP - predLagP) : errP;
                intP += pidErrP * dtS;
                u = kp * pidErrP + kd * (pidErrP - errPrevP) + c.ki * intP +
                    ffP * ffWeight(errP, 1.0, 4.0);
                u = clamp(u, -c.vmaxDegS, c.vmaxDegS);
                d = clamp(u - appliedP, -c.slewDegS * dtS, c.slewDegS * dtS);
                appliedP += d;
                errPrevP = pidErrP;
                /* biasPitch is already negative by default -> pitch bias is '-'. */
                cmdP = appliedP + c.biasPitch;
            } else {
                clearPitch();
            }

            /* --- Delayed command FIFO --- */
            var dlyY, dlyP;
            if (delayTicks > 0) {
                dlyY = fifoY[fifoIdx];
                dlyP = fifoP[fifoIdx];
                fifoY[fifoIdx] = cmdY;
                fifoP[fifoIdx] = cmdP;
                fifoIdx = (fifoIdx + 1) % delayTicks;
            } else {
                dlyY = cmdY;
                dlyP = cmdP;
            }

            /* --- First-order rate lag --- */
            lagY += (dlyY - lagY) * lagAlpha;
            lagP += (dlyP - lagP) * lagAlpha;

            /* --- 2nd-order lightly damped resonance --- */
            if (wn > 0) {
                for (var s = 0; s < sub; s++) {
                    var ay = wn * wn * (lagY - resY) - 2 * zeta * wn * resVy;
                    resVy += ay * sdt;
                    resY += resVy * sdt;
                    if (enP) {
                        var ap = wn * wn * (lagP - resP) - 2 * zeta * wn * resVp;
                        resVp += ap * sdt;
                        resP += resVp * sdt;
                    } else {
                        resP = 0; resVp = 0;
                    }
                }
            } else {
                resY = lagY; resVy = 0;
                resP = enP ? lagP : 0; resVp = 0;
            }

            /* --- Integrate angle += (applied rate + physical drift) * dt --- */
            yaw += (resY + driftYawDegS) * dtS;
            pitch = enP ? (pitch + (resP + driftPitchDegS) * dtS) : 0;

            /* Disabled axes stay exactly at zero (no cross-axis contamination
               when the autotuner switches between YAW and PITCH steps). */
            if (!enY) { yaw = 0; resY = 0; resVy = 0; lagY = 0; }
            if (!enP) { pitch = 0; resP = 0; resVp = 0; lagP = 0; }

            /* Real / visual overlay = quantized measured angle. */
            var realY = quantize(yaw, c.quantDeg);
            var realP = enP ? quantize(pitch, c.quantDeg) : 0;

            return {
                measY: measY, measP: measP,
                realY: realY, realP: realP,
                cmdY: cmdY, cmdP: cmdP
            };
        }

        return { step: step };
    }

    /* Sample in the exact visualizer field order (shared by both APIs). */
    function makeSample(t, refY, refP, out) {
        return {
            t: t,
            expected_yaw: refY,
            expected_pitch: refP,
            real_yaw: out.realY,
            real_pitch: out.realP,
            visual_yaw: out.realY,
            visual_pitch: out.realP,
            locked: 1,
            cmd_yaw: out.cmdY,
            cmd_pitch: out.cmdP,
            frame_w: FRAME_W,
            frame_h: FRAME_H,
            target_cx: FRAME_W / 2 + refY / FOV_YAW * FRAME_W,
            target_cy: FRAME_H / 2 + refP / FOV_PITCH * FRAME_H,
            target_w: 96,
            target_h: 72,
            channel: "TV"
        };
    }

    /* One simulation run: returns the samples array. */
    function simulate(c) {
        var steps = Math.max(0, Math.floor(c.durationMs / c.dtMs + 1e-9));
        /* The reference profile (position used by PID; velocity/acceleration
           are computed as well and kept available for future feed-forward). */
        var prof = makeProfile(c.stepDeg, c.useTrapezoid, c.accelDegS2, c.vmaxDegS);
        var plant = createPlant(c);
        var samples = [];

        /* R25 control-law selection. "ff" (DEFAULT) reproduces the legacy
           branch exactly: ffOn collapses to `useTrapezoid && useFeedForward`,
           leadTicks = 0 and predLag = 0, so every sample is byte-identical. */
        var law = c.controlLaw;
        var isLead = (law === "ff_lead" || law === "ff_lead_pred");
        var leadTicks = isLead ? Math.round(c.leadMs / c.dtMs) : 0;
        var ffOn = (law !== "pid") && c.useTrapezoid && c.useFeedForward;

        /* Reference velocity/acceleration come from theoreticalMin().trajectory
           (aEff/dead time), NOT from the measured error. scaleV=1 because v_ref
           and the PID rate command are both deg/s; scaleA=dtMs/1000 converts
           deg/s^2 to the velocity-command units. This build is UNCHANGED for
           the default law. */
        var refV = null, refA = null, ti, idx;
        if (ffOn) {
            var traj = theoreticalMin(c).trajectory;
            refV = []; refA = [];
            for (ti = 0; ti < traj.length; ti++) {
                idx = Math.round(traj[ti].t / c.dtMs);
                if (idx >= 0) {
                    refV[idx] = traj[ti].vel;
                    refA[idx] = traj[ti].acc;
                }
            }
        }
        var dtSec = c.dtMs / 1000;

        for (var k = 0; k <= steps; k++) {
            var t = k * c.dtMs;
            var tSec = t / 1000;
            var refY = profilePos(prof, tSec);
            profileVel(prof, tSec);
            profileAcc(prof, tSec);
            var refP = c.diagonal ? refY : 0;
            var ffY = 0, ffP = 0;
            if (refV) {
                /* Lead laws feed v_ref(t + leadMs) instead of v_ref(t): the
                   theoreticalMin trajectory is ALREADY delayed by deadTimeMs,
                   so looking ahead by ~dead time cancels the double-count of
                   the plant delay. For the default law fi === k (no change). */
                var fi = isLead ? (k + leadTicks) : k;
                ffY = c.kffV * (refV[fi] || 0) * 1 +
                      c.kffA * (refA[fi] || 0) * dtSec;
                ffP = c.diagonal ? ffY : 0;
            }
            /* Smith-predictor residual (only "ff_lead_pred"): the predicted
               dead-time lag refY(t) - refY(t - leadMs) is subtracted from the
               PID error inside plant.step, so the PID corrects only the part
               of the error NOT already explained by the lag. expected_yaw in
               makeSample stays the TRUE reference — the result is never masked. */
            var predLagY = 0, predLagP = 0;
            if (law === "ff_lead_pred" && leadTicks > 0) {
                predLagY = refY - profilePos(prof, tSec - c.leadMs / 1000);
                predLagP = c.diagonal ? predLagY : 0;
            }
            var out = plant.step(refY, refP, c.kp, c.kd, true, c.diagonal,
                                 ffY, ffP, predLagY, predLagP);
            samples.push(makeSample(t, refY, refP, out));
        }
        return samples;
    }

    /* ------------------------------------------------------------------
     * Public run(): full JSON-compatible dataset in the visualizer format.
     * ------------------------------------------------------------------ */
    function run(cfg) {
        var c = sanitize(cfg);
        return {
            test: "SIM-01",
            name: "PID + трапеция + модель ГСП (калиброванная)",
            duration_ms: c.durationMs,
            frame_w: FRAME_W,
            frame_h: FRAME_H,
            samples: simulate(c)
        };
    }

    /* ------------------------------------------------------------------
     * Metrics for the A/B comparison GUI (trapezoid on vs off).
     * ------------------------------------------------------------------ */
    function signDead(v, dead) {
        return v > dead ? 1 : (v < -dead ? -1 : 0);
    }

    function round6(v) {
        return Math.round(v * 1000000) / 1000000;
    }

    function metrics(res, c) {
        var ss = res.samples;
        var band = 0.4;      /* deg */
        var dwellMs = 200;   /* ms  */
        var dead = 0.5;      /* deg/s command deadband */
        var sgn = c.stepDeg < 0 ? -1 : 1;

        var settleMs = -1;   /* -1 = never settled */
        var inBandSince = -1;
        var overshoot = 0;
        var tv = 0;
        var flips = 0;
        var prevY = null, prevP = null;
        var lastSignY = 0, lastSignP = 0;
        var finalErr = 0;

        for (var i = 0; i < ss.length; i++) {
            var s = ss[i];

            /* Settling: stay inside the 0.4 deg band for at least 200 ms. */
            var err = Math.abs(s.expected_yaw - s.real_yaw);
            if (c.diagonal) {
                err = Math.max(err, Math.abs(s.expected_pitch - s.real_pitch));
            }
            if (err <= band) {
                if (inBandSince < 0) { inBandSince = s.t; }
                if (settleMs < 0 && s.t - inBandSince >= dwellMs - 1e-6) {
                    settleMs = s.t;
                }
            } else {
                inBandSince = -1;
            }

            /* Overshoot beyond the target in the direction of the step. */
            var ov = sgn * (s.real_yaw - s.expected_yaw);
            if (c.diagonal) {
                ov = Math.max(ov, sgn * (s.real_pitch - s.expected_pitch));
            }
            if (ov > overshoot) { overshoot = ov; }

            /* Command total variation. */
            if (prevY !== null) {
                tv += Math.abs(s.cmd_yaw - prevY);
                if (c.diagonal) { tv += Math.abs(s.cmd_pitch - prevP); }
            }
            prevY = s.cmd_yaw;
            prevP = s.cmd_pitch;

            /* Command sign flips with a 0.5 deg/s deadband (hysteresis). */
            var sy = signDead(s.cmd_yaw, dead);
            if (sy !== 0) {
                if (lastSignY !== 0 && sy !== lastSignY) { flips++; }
                lastSignY = sy;
            }
            if (c.diagonal) {
                var sp = signDead(s.cmd_pitch, dead);
                if (sp !== 0) {
                    if (lastSignP !== 0 && sp !== lastSignP) { flips++; }
                    lastSignP = sp;
                }
            }

            finalErr = err;
        }

        return {
            mode: c.useTrapezoid ? "trapezoid" : "step",
            label: c.useTrapezoid ? "Трапеция" : "Ступенька",
            feedForward: c.useFeedForward ? "on" : "off",
            settle_ms: settleMs,
            overshoot_deg: round6(overshoot),
            cmd_tv: round6(tv),
            cmd_flips: flips,
            final_error_deg: round6(finalErr)
        };
    }

    /* ------------------------------------------------------------------
     * Theoretical minimum travel time — PURE MATH, no simulation.
     *
     *   D = |stepDeg|; resHz/zeta/tauMs/biasYaw/biasPitch/quantDeg/delayMs
     *   all come from cfg, with their provenance in MODEL_PROVENANCE.
     *
     *   k            = zeta  (canonical k(zeta) = zeta, shared with the C++
     *                  acceptance bound; no 0.5 factor, no floor)
     *   a_resonance  = 2*pi*resHz * vmax * zeta
     *   a_eff        = min(cfg.accelDegS2, a_resonance)
     *
     * OPEN CONFLICT — accelDegS2=200 is NOT a board measurement.
     *   The drive in createPlant() is slew-limited at slewDegS=30 deg/s, i.e.
     *   its ramp command is about 30 deg/s^2. A_REAL_ANALYSIS.md could not
     *   certify a_real (estimates 50..90 deg/s^2, IQR/median > 0.9 depend on
     *   the smoothing window). We therefore KEEP 200 as an ASSUMPTION and do
     *   NOT substitute 30 / 50 / 90 to make any verdict pass. The returned
     *   `a_assumption` field states that T_phys is conditional on an
     *   unmeasured input and quantifies the alternative at the slew ramp.
     *   At defaults resHz=4, vmax=30, zeta=0.30 the resonance ceiling is
     *   ~226.19 deg/s^2 > 200, so min() selects the assumed 200 — no
     *   fictitious derating is claimed either way.
     *
     * Bias is a steady wire-command offset, not a speed loss: reported as
     * biasDegS, never subtracted from vmax.
     *
     * First-order lag: charge tau ONCE as dead time (not ta += tauMs),
     * together with the MEASURED 16 ms STATUS reply, the fitted delay and the
     * fitted loop jitter. statusPollMs=16 is the request interval ALREADY
     * included in that measured reply latency — it is NOT added again.
     * Measured p95/max (60/22/49 ms) are reported as diagnostics and as an
     * informational worst-case dead time, never substituted into nominal T_min.
     *
     *   Dcrit = vmax^2 / a_eff
     * Trapezoid (D > Dcrit):
     *   ta = vmax/a_eff, tc = (D-Dcrit)/vmax, Tmove = 2*ta+tc, vpk = vmax
     * Triangle (D <= Dcrit):
     *   tpk = sqrt(D/a_eff), ta = tpk, tc = 0,
     *   vpk = a_eff*tpk = sqrt(D*a_eff), Tmove = 2*tpk
     *   deadTimeMs = platform.delayMs (fitted) + tauMs (fitted)
     *              + platform.statusReplyMs (MEASURED 16 ms)
     *              + platform.loopJitterMs (fitted)
     *              + platform.emulationOverheadMs (host only)
     *   T_min = deadTimeMs + 1000*Tmove       (all returned times in ms)
     *
     * `trajectory` is sampled every dtMs from t=0; tau=(t-tStartMs)/1000:
     *   0 <= tau < ta        : a=+a_eff, v=a_eff*tau,         x=a_eff*tau^2/2
     *   ta <= tau < ta+tc    : a=0,      v=vpk,                x=a_eff*ta^2/2 + vpk*(tau-ta)
     *   ta+tc <= tau < Tmove : a=-a_eff, v=a_eff*(Tmove-tau), x=D - a_eff*(Tmove-tau)^2/2
     *   tau >= Tmove         : a=0, v=0, x=D
     * The final point is an exact landing (pos=D, vel=0, acc=0) at t=T_min.
     * ------------------------------------------------------------------ */
    function theoreticalMin(cfg) {
        var c = sanitize(cfg);
        var x = cfg || {};
        var platformName = (typeof x.platform === "string" && PLATFORMS[x.platform])
            ? x.platform : "rk3588_mali";
        var prof = PLATFORMS[platformName];
        /* R27 OPTION. `fitted` (default) keeps EVERY value and EVERY returned
           field exactly as in the pre-R27 baseline. `in_service` substitutes
           only the MEASURED fixture fields into the theoretical bound; an
           explicitly supplied field always wins (used for honest mixed
           configurations such as the older n=1 tau claim). tauMs is never
           certified here: without an explicit override the fitted 60 ms
           fallback is used and the result carries tauProvisional:true. */
        var inService = x.modelSource === "in_service";
        var isTarget = platformName === "rk3588_mali";
        var tauExplicit = hasOwn(x, "tauMs");
        var tauMs = inService && !tauExplicit
            ? IN_SERVICE_MODEL.tauFallbackMs : c.tauMs;
        var resHz = inService && !hasOwn(x, "resHz")
            ? IN_SERVICE_MODEL.measured.resHz : c.resHz;
        var zeta = inService && !hasOwn(x, "zeta")
            ? IN_SERVICE_MODEL.measured.zeta : c.zeta;
        var quantDeg = inService && !hasOwn(x, "quantDeg")
            ? IN_SERVICE_MODEL.measured.quantDeg : c.quantDeg;
        var D = Math.abs(c.stepDeg);
        var vm = c.vmaxDegS;
        var aConfig = c.accelDegS2;
        var biasDegS = Math.max(Math.abs(c.biasYaw),
                                c.diagonal ? Math.abs(c.biasPitch) : 0);
        var k = zeta; /* canonical k(zeta) = zeta, shared with the C++ bound */
        var aResonance = 2 * Math.PI * resHz * vm * k;
        var aEff = Math.min(aConfig, aResonance);
        if (!(aEff > 0)) { aEff = 0; }

        var regime = "triangle";
        var Dcrit = 0, taS = 0, tcS = 0, vpk = 0, TmvS = 0;
        if (aEff > 0 && vm > 0) {
            Dcrit = (vm * vm) / aEff;
            if (D > Dcrit) {
                regime = "trapezoid";
                taS = vm / aEff;
                tcS = (D - Dcrit) / vm;
                TmvS = 2 * taS + tcS;
                vpk = vm;
            } else if (D > 0) {
                taS = Math.sqrt(D / aEff);
                tcS = 0;
                TmvS = 2 * taS;
                vpk = aEff * taS;
            }
        }

        /* Platform dead time = calibrated command delay + first-order lag +
           STATUS reply (57 B on air) + loop jitter + host emulation tax.
           The host tax is a SETUP/DEVICE-QUERY cost, reported separately so
           it is never silently mixed into the physical target criterion. */
        var delayMs = hasOwn(x, "delayMs") ? c.delayMs
            : (inService ? IN_SERVICE_MODEL.measured.delayMs : prof.delayMs);
        var emulationOverheadMs = prof.emulationOverheadMs;
        /* MEASURED STATUS values (rk3588_mali only); host profiles have no
           GSP UART, so fall back to their own zero/nominal reply value.
           R26 stays authoritative for BOTH fields: the in-service 24/24 pair
           measures statusGapInternalMs / statusReplyProxyMs (marker gaps and
           reply+mechanical-lag proxy), i.e. DIFFERENT quantities, so it is
           disclosed but NEVER substituted into the bound. Poll is already
           included in the reply latency and is never added twice. */
        var statusReplyMs = hasOwn(x, "statusReplyMs")
            ? Math.max(0, val(x, "statusReplyMs", prof.statusReplyMs))
            : prof.statusReplyMs;
        var statusPollMs = (typeof prof.statusPollMs === "number")
            ? prof.statusPollMs : 0;
        var statusReplyP95Ms = (typeof prof.statusReplyP95Ms === "number")
            ? prof.statusReplyP95Ms : prof.statusReplyMs;
        var statusGapP95Ms = (typeof prof.statusGapP95Ms === "number")
            ? prof.statusGapP95Ms : 0;
        var statusGapMaxMs = (typeof prof.statusGapMaxMs === "number")
            ? prof.statusGapMaxMs : 0;
        var deadTimeMs = delayMs + tauMs + statusReplyMs +
                         prof.loopJitterMs + emulationOverheadMs;
        /* Per-component provenance for the dead time: in the fitted default
           only statusReplyMs is a board measurement. The measured poll
           interval is already part of that reply latency and is NOT added
           twice. in_service adds honest per-field flags; the fitted array is
           left byte-identical. */
        var deadTimeParts = [
            { name: "delayMs",             valueMs: delayMs,            measured: false, fitted: true,  source: "delayTicks valid=false, n=0" },
            { name: "tauMs",               valueMs: tauMs,              measured: false, fitted: true,  source: "rateTauS valid=false, n=0" },
            { name: "statusReplyMs",       valueMs: statusReplyMs,      measured: isTarget, fitted: !isTarget, source: "identify.py statusReplyMs, n=626, valid=true (target only)" },
            { name: "loopJitterMs",        valueMs: prof.loopJitterMs,  measured: false, fitted: true,  source: "not independently measured" },
            { name: "emulationOverheadMs", valueMs: emulationOverheadMs, measured: false, fitted: true, source: "host SETUP/device-query smoke only" }
        ];
        if (inService) {
            deadTimeParts = [
                { name: "delayMs", valueMs: delayMs, measured: true, fitted: false,
                  n: 21, provisional: false,
                  source: "platform_model_v2.json delayTicks valid=true, n=21" },
                { name: "tauMs", valueMs: tauMs, measured: false, fitted: true,
                  provisional: true, explicitOverride: tauExplicit,
                  provisionalValueMs: IN_SERVICE_MODEL.tauProvisional.valueMs,
                  n: IN_SERVICE_MODEL.tauProvisional.n,
                  source: "PROVISIONAL rateTauS 0.103405 ms n=3 NOT certified; " +
                          (tauExplicit ? "caller-supplied value used" :
                           "fitted 60 ms fallback used") },
                { name: "statusReplyMs", valueMs: statusReplyMs,
                  measured: isTarget, fitted: !isTarget, n: isTarget ? 626 : 0,
                  provisional: false,
                  source: isTarget
                      ? "R26 statusReplyMs valid=true, n=626 (authority); in-service statusReplyProxyMs=24 n=140 is reply+lag, NOT substituted"
                      : "host emulator: no GSP UART" },
                { name: "loopJitterMs", valueMs: prof.loopJitterMs,
                  measured: false, fitted: true, provisional: false,
                  source: "not independently measured (fixture has no jitter field)" },
                { name: "emulationOverheadMs", valueMs: emulationOverheadMs,
                  measured: false, fitted: true, provisional: false,
                  source: "host SETUP/device-query smoke only" }
            ];
        }
        /* Informational worst case: measured reply p95 instead of the median.
           NOT part of the nominal bound and NOT a threshold change. */
        var deadTimeWorstCaseMs = delayMs + tauMs + statusReplyP95Ms +
                                  prof.loopJitterMs + emulationOverheadMs;
        var tStartMs = deadTimeMs;
        var TmoveMs = TmvS * 1000;
        var Tmin = deadTimeMs + TmoveMs;
        /* Informational: T_min IF the (unmeasured) ramp were the modelled
           slewDegS=30 deg/s^2 rather than the assumed 200. Never used as
           T_min and never substituted into any verdict. */
        var aSlew = Math.min(c.slewDegS, aResonance);
        var altTmoveMs = 0;
        if (aSlew > 0 && vm > 0 && D > 0) {
            var slewDcrit = (vm * vm) / aSlew;
            altTmoveMs = D > slewDcrit
                ? 1000 * (2 * vm / aSlew + (D - slewDcrit) / vm)
                : 1000 * 2 * Math.sqrt(D / aSlew);
        }
        var peakVel = regime === "trapezoid" ? vm : vpk;
        var dt = c.dtMs;
        var trajectory = [];

        function sample(t) {
            var tau = (t - tStartMs) / 1000;
            if (tau <= 0) { return { t: t, pos: 0, vel: 0, acc: 0 }; }
            if (tau >= TmvS) { return { t: t, pos: D, vel: 0, acc: 0 }; }
            if (tau < taS) {
                return { t: t, pos: 0.5 * aEff * tau * tau, vel: aEff * tau, acc: aEff };
            }
            if (tau < taS + tcS) {
                return {
                    t: t,
                    pos: 0.5 * aEff * taS * taS + peakVel * (tau - taS),
                    vel: peakVel,
                    acc: 0
                };
            }
            var r = TmvS - tau;
            return { t: t, pos: D - 0.5 * aEff * r * r, vel: aEff * r, acc: -aEff };
        }

        var n = Math.floor(Tmin / dt + 1e-9);
        for (var k = 0; k <= n; k++) { trajectory.push(sample(k * dt)); }
        if (trajectory.length && Math.abs(trajectory[trajectory.length - 1].t - Tmin) <= 1e-9) {
            trajectory[trajectory.length - 1] = { t: Tmin, pos: D, vel: 0, acc: 0 };
        } else {
            trajectory.push({ t: Tmin, pos: D, vel: 0, acc: 0 });
        }

        var result = {
            D: D,
            Dcrit: Dcrit,
            regime: regime,
            vpk: vpk,
            ta: taS * 1000,
            tc: tcS * 1000,
            T_move: TmoveMs,
            delayMs: delayMs,
            tauMs: tauMs,
            platform: platformName,
            emulated: platformName !== "rk3588_mali",
            emulationOverheadMs: emulationOverheadMs,
            /* MEASURED STATUS timing diagnostics (model_round2.json, valid=true).
               All are informational: they do NOT replace the nominal median. */
            statusPollMs: statusPollMs,
            statusReplyMs: statusReplyMs,
            statusReplyP95Ms: statusReplyP95Ms,
            statusGapP95Ms: statusGapP95Ms,
            statusGapMaxMs: statusGapMaxMs,
            loopJitterMs: prof.loopJitterMs,
            deadTimeMs: deadTimeMs,
            deadTimeParts: deadTimeParts,
            deadTimeWorstCaseMs: deadTimeWorstCaseMs,
            deadTimeNote: "statusPollMs (MEASURED 16 ms) is the request interval " +
                          "already included in the MEASURED 16 ms reply latency; " +
                          "it is not added again. p95/max are diagnostics only.",
            a_config: aConfig,
            a_eff: aEff,
            /* Honesty marker: T_min below is CONDITIONAL on an UNMEASURED
               accelDegS2=200. No 30/50/90 substitute is applied. */
            a_measured: false,
            a_source: "unmeasured formula assumption (DEFAULTS.accelDegS2)",
            a_assumption: {
                measured: false,
                fitted: true,
                valueDegS2: aConfig,
                conflict: "accelDegS2=200 (formula, NOT measured) vs slewDegS=" +
                          c.slewDegS + " (~" + c.slewDegS + " deg/s^2 modelled drive ramp)",
                conflictFields: { formula: "accelDegS2", plant: "slewDegS",
                                  formulaValueDegS2: aConfig,
                                  plantRampDegS2: c.slewDegS },
                aRealEstimateDegS2: "50..90 (estimate only, NOT measured; not applied)",
                affects: "Dcrit, ta, T_move and therefore T_min / T_phys",
                tMoveAtSlewRampMs: altTmoveMs,
                tMinAtSlewRampMs: deadTimeMs + altTmoveMs,
                note: "T_min is a bound under the accepted, UNMEASURED " +
                      "accelDegS2 assumption; a display of T_phys must show this."
            },
            resHz: resHz,
            zeta: zeta,
            biasDegS: biasDegS,
            quantDeg: quantDeg,
            T_min: Tmin,
            trajectory: trajectory
        };

        /* R27: no extra field is added on the fitted default, so the default
           JSON remains byte-identical to the pre-R27 baseline. The in_service
           flags are explicit and travel with the bound (also via boundCheck). */
        if (inService) {
            result.modelSource = "in_service";
            result.inServiceFixture = IN_SERVICE_MODEL.fixture;
            result.inServiceGeneratedUtc = IN_SERVICE_MODEL.generatedUtc;
            result.tauProvisional = true;
            result.tauProvisionalMs = IN_SERVICE_MODEL.tauProvisional.valueMs;
            result.tauProvisionalN = IN_SERVICE_MODEL.tauProvisional.n;
            result.tauFallbackUsed = !tauExplicit;
            result.aRealCertified = false;
            result.aReal = null;
            result.vmaxLowerBound = {
                value: IN_SERVICE_MODEL.uncertified.vmaxLowerBound.value,
                valid: false, n: IN_SERVICE_MODEL.uncertified.vmaxLowerBound.n,
                note: IN_SERVICE_MODEL.uncertified.vmaxLowerBound.note
            };
            result.fittedKept = IN_SERVICE_MODEL.fittedKept.slice();
            /* Disclosed, NOT used as statusPollMs/statusReplyMs: different
               quantities from the R26-authoritative TX interval / reply. */
            result.statusGapInternalMs = IN_SERVICE_MODEL.measured.statusGapInternalMs;
            result.statusReplyProxyMs = IN_SERVICE_MODEL.measured.statusReplyProxyMs;
            result.statusTimingSemantics = IN_SERVICE_MODEL.statusTimingSemantics;
            result.deadTimeNote = "R26 statusPollMs=16 / statusReplyMs=16 stay " +
                                  "authoritative; in-service statusGapInternalMs=24 " +
                                  "(n=255) and statusReplyProxyMs=24 (n=140) are " +
                                  "DIFFERENT quantities and are NOT substituted. " +
                                  "tauMs is PROVISIONAL.";
            result.a_assumption = {
                measured: false,
                fitted: true,
                valueDegS2: aConfig,
                conflict: "accelDegS2=" + aConfig + " (formula, NOT measured) vs " +
                          "slewDegS=" + c.slewDegS + " (~" + c.slewDegS +
                          " deg/s^2 modelled drive ramp)",
                conflictFields: { formula: "accelDegS2", plant: "slewDegS",
                                  formulaValueDegS2: aConfig,
                                  plantRampDegS2: c.slewDegS },
                aRealEstimateDegS2: "50..90 (estimate only, NOT measured; not applied)",
                aRealCertified: false,
                affects: "Dcrit, ta, T_move and therefore T_min / T_phys",
                tMoveAtSlewRampMs: altTmoveMs,
                tMinAtSlewRampMs: deadTimeMs + altTmoveMs,
                note: "R27: T_min uses the MEASURED delay/resHz/zeta and the " +
                      "R26-authoritative STATUS reply; in-service marker proxies " +
                      "are disclosed but NOT substituted. aReal=null (uncertified) " +
                      "and ramp/accel stay FITTED. Slew-ramp value is informational ONLY."
            };
        }
        return result;
    }

    /* ------------------------------------------------------------------
     * boundCheck(cfg): compare the real controller against the PHYSICAL
     * target bound (RK3588 + Mali), never against a host-emulator number.
     * Measured settle uses the visualizer rule: stay inside the 0.4 deg band
     * for 200 ms (settleMs = first entry into the band, -1 if never settled).
     *
     *   T_phys_target   = theoreticalMin(targetCfg).T_min   (RK3588+Mali)
     *   T_measured_host = measured settle from run(cfg)      (x86 simulation)
     *   T_bound_host    = theoreticalMin(hostCfg).T_min      (host profile)
     *   emulationOffsetMs = T_bound_host - T_phys_target
     *
     * PASS requires |final error| <= finalTolDeg (default 2 deg) and
     * overheadPct = 100*(settleMs - T_phys_target)/T_phys_target
     *               <= maxOverheadPct (default 50 %, cfg-configurable).
     * Board measurement is still required to validate every PLATFORMS field
     * marked fitted:true / estimated:true (e.g. the fitted 100 ms delay). The
     * measured STATUS timings are already applied; T_phys itself remains
     * CONDITIONAL on the UNMEASURED accelDegS2=200 assumption — see the
     * `a_assumption` field returned both here and by theoreticalMin().
     *
     * R27: cfg.modelSource="in_service" replaces the DENOMINATOR with the
     * measured fixture model; the settle measurement still comes from the
     * unchanged fitted host plant, so a host "PASS" is never a board PASS.
     * ------------------------------------------------------------------ */
    function boundCheck(cfg) {
        var theory = theoreticalMin(cfg);
        var x = cfg || {};
        var maxPct = Math.max(0, val(x, "maxOverheadPct", 50));
        var finalTol = Math.max(0, val(x, "finalTolDeg", 2));
        var targetCfg = {}, hostCfg = {}, key;
        for (key in x) {
            if (Object.prototype.hasOwnProperty.call(x, key)) {
                targetCfg[key] = x[key];
                hostCfg[key] = x[key];
            }
        }
        targetCfg.platform = "rk3588_mali";
        hostCfg.platform = (typeof x.platform === "string" && PLATFORMS[x.platform] &&
                            x.platform !== "rk3588_mali") ? x.platform : "x86_pocl";
        var Tphys = theoreticalMin(targetCfg).T_min;
        var ThostBound = theoreticalMin(hostCfg).T_min;
        var c = sanitize(cfg);
        var ss = run(cfg).samples;
        var sgn = c.stepDeg < 0 ? -1 : 1;
        var settleMs = -1, inSince = -1, overshoot = 0, finalErr = 0;

        for (var i = 0; i < ss.length; i++) {
            var s = ss[i];
            var e = Math.abs(s.expected_yaw - s.real_yaw);
            if (c.diagonal) {
                e = Math.max(e, Math.abs(s.expected_pitch - s.real_pitch));
            }
            if (e <= 0.4) {
                if (inSince < 0) { inSince = s.t; }
                if (settleMs < 0 && s.t - inSince >= 200 - 1e-6) { settleMs = s.t; }
            } else {
                inSince = -1;
            }
            var ov = sgn * (s.real_yaw - s.expected_yaw);
            if (c.diagonal) { ov = Math.max(ov, sgn * (s.real_pitch - s.expected_pitch)); }
            if (ov > overshoot) { overshoot = ov; }
            finalErr = e;
        }

        var overheadMs = settleMs < 0 ? -1 : Math.round((settleMs - Tphys) * 1000) / 1000;
        var overheadPct = (settleMs < 0 || Tphys <= 0)
            ? -1 : Math.round(overheadMs / Tphys * 10000) / 100;
        var ratio = (settleMs < 0 || Tphys <= 0)
            ? -1 : Math.round(settleMs / Tphys * 100000) / 100000;
        var verdict = (settleMs >= 0 && finalErr <= finalTol && overheadPct <= maxPct)
            ? "PASS" : "FAIL";

        var result = {
            theory: theory,
            platform: theory.platform,
            /* Same honesty marker at top level: T_phys_target is conditional
               on the UNMEASURED accelDegS2 assumption. */
            a_assumption: theory.a_assumption,
            measured: {
                settleMs: settleMs,
                finalErrorDeg: round6(finalErr),
                overshootDeg: round6(overshoot)
            },
            T_phys_target: Tphys,
            T_measured_host: settleMs,
            T_bound_host: ThostBound,
            emulationOffsetMs: Math.round((ThostBound - Tphys) * 1000) / 1000,
            overheadMs: overheadMs,
            overheadPct: overheadPct,
            ratio: ratio,
            verdict: verdict
        };
        /* R27: a larger (measured) denominator can flip the HOST-SIMULATION
           verdict even though the plant was not re-run with measured values.
           That is NOT a board PASS and MUST NOT close R22. No field appears
           on the fitted default, threshold stays 50 %. */
        if (x.modelSource === "in_service") {
            result.modelSource = "in_service";
            result.tauProvisional = true;
            result.aRealCertified = false;
            result.inServiceFixture = IN_SERVICE_MODEL.fixture;
            result.simulatedOnly = true;
            result.boardR22Closed = false;
            result.note = "Only the T_phys denominator uses the measured model; " +
                          "settleMs still comes from the unchanged fitted host " +
                          "plant. A host verdict PASS here does NOT close R22: " +
                          "board settle 2720..3140 ms exceeds even 1.5xT_phys.";
        }
        return result;
    }

    /* compare(cfg): run the same scenario twice (trapezoid ON, then OFF).
       Each mode additionally exposes the physical theoretical bound. */
    function compare(cfg) {
        var base = sanitize(cfg);
        var x = cfg || {};
        var on = {}, off = {}, onNoFF = {}, offNoFF = {}, key;
        for (key in base) {
            if (Object.prototype.hasOwnProperty.call(base, key)) {
                on[key] = base[key]; off[key] = base[key];
                onNoFF[key] = base[key]; offNoFF[key] = base[key];
            }
        }
        /* Carry raw fields (notably `platform`) so ON/OFF theory uses the
           identical calibrated physics, not a default-only call. */
        for (key in x) {
            if (Object.prototype.hasOwnProperty.call(x, key)) {
                on[key] = x[key]; off[key] = x[key];
                onNoFF[key] = x[key]; offNoFF[key] = x[key];
            }
        }
        /* First two rows keep the legacy trapezoid ON/OFF comparison (with
           the configured FF); the extra two rows are the FF A/B regression. */
        on.useTrapezoid = true;
        off.useTrapezoid = false;
        onNoFF.useTrapezoid = true; onNoFF.useFeedForward = false;
        offNoFF.useTrapezoid = false; offNoFF.useFeedForward = false;
        var withTrap = metrics(run(on), on);
        var noTrap = metrics(run(off), off);
        var withTrapNoFF = metrics(run(onNoFF), onNoFF);
        var noTrapNoFF = metrics(run(offNoFF), offNoFF);
        withTrap.theory = theoreticalMin(on);
        noTrap.theory = theoreticalMin(off);
        withTrapNoFF.theory = theoreticalMin(onNoFF);
        noTrapNoFF.theory = theoreticalMin(offNoFF);
        return [withTrap, noTrap, withTrapNoFF, noTrapNoFF];
    }

    /* ------------------------------------------------------------------
     * Autotuner state machine — mirrors FINAL production auto_tuner.cpp.
     * With the quality hook: Probe = one step for each of 4x3 Kp/Kd pairs
     * (alternating +5/-5), then Final = the full +5/0/-5/0 pattern on the
     * discovered pair. 12+4 steps per axis (32 total / 16 diagonal).
     * Without the hook: legacy 3 candidates x 4 steps (24 / 12).
     * ------------------------------------------------------------------ */
    var AT_PATTERN = [1, 0, -1, 0];
    var AT_CAND_N = 3;
    var AT_STEPS_PER_AXIS = 4;
    var AT_GRID_KP_N = 4;
    var AT_GRID_KD_N = 3;
    var AT_GRID_N = AT_GRID_KP_N * AT_GRID_KD_N; /* 12 probes per axis */
    var AT_STAGE_PROBE = 0;
    var AT_STAGE_FINAL = 1;

    /* auto_tuner.cpp command-quality constants (NOT configurable thresholds). */
    var AT_CMD_FLIP_LIMIT = 2;
    var AT_CMD_TV_LIMIT = 80;
    var AT_CMD_DEADBAND = 0.5;
    var AT_CMD_PENALTY_MS = 600;      /* 1 flip = 600 ms */
    var AT_CMD_TV_FLIP_DEG_S = 40;    /* 40 deg/s TV = 1 flip-equivalent */
    var AT_CMD_DISQUALIFY_MS = 1e7;
    /* Deterministic chatter surrogate (unit/test_auto_tuner.cpp):
       modeAmp = max(0, 4*Kp - 0.3*Kd - 6), active only near a settled
       target (|raw cmd| <= 0.5), alternating every 3 ticks. */
    var AT_CHATTER_MODE_KP = 4;
    var AT_CHATTER_MODE_KD = 0.3;
    var AT_CHATTER_MODE_OFF = 6;
    var AT_CHATTER_MIN_AMP = 0.5;
    var AT_CHATTER_PERIOD_TICKS = 3;

    /* beginCandidate(): fresh local best for this candidate index. */
    function atBeginCandidate(at) {
        at.candData[0][at.cand] = atNewCandEntry();
        at.candData[1][at.cand] = atNewCandEntry();
    }

    /* applyGainsForStep(): legacy table without the hook, grid pair during
       Probe, discovered pair during Final (auto_tuner.cpp:136). */
    function atApplyGainsForStep(at, c) {
        var yaw = at.isDiag || at.axis === 0;
        var baseKp = yaw ? c.baseKpYaw : c.baseKpPitch;
        var baseKd = yaw ? c.baseKdYaw : c.baseKdPitch;
        if (!at.cmdObserved) {
            at.kp = clamp(baseKp * c.legacyKpMuls[at.cand], 0.5, c.kpCap);
            at.kd = clamp(baseKd * c.legacyKdMuls[at.cand], 0, c.kdMax);
        } else if (at.stage === AT_STAGE_PROBE) {
            var kpIdx = Math.floor(at.gridIdx / AT_GRID_KD_N);
            var kdIdx = at.gridIdx % AT_GRID_KD_N;
            at.kp = clamp(baseKp * c.gridKpMuls[kpIdx], 0.5, c.kpCap);
            at.kd = clamp(baseKd * c.gridKdMuls[kdIdx], 0, c.kdMax);
        } else {
            var a = at.isDiag ? 0 : at.axis;
            at.kp = at.selKp[a];
            at.kd = at.selKd[a];
        }
    }

    /* selectFromGrid(): compliant pairs first; if all probes failed, fall
       back to the cheapest (possibly disqualified) one and report honestly. */
    function atSelectFromGrid(at, axis) {
        var best = -1, bestCost = 1e30, pass, i;
        for (pass = 0; pass < 2 && best < 0; pass++) {
            for (i = 0; i < AT_GRID_N; i++) {
                if (pass === 0 && !at.probeValid[i]) { continue; }
                if (at.probeCost[i] < bestCost) {
                    bestCost = at.probeCost[i];
                    best = i;
                }
            }
        }
        if (best < 0) { best = 0; }
        at.probeBest = best;
        at.selKp[axis] = at.probeKp[best];
        at.selKd[axis] = at.probeKd[best];
        if (at.isDiag) {
            at.selKp[1] = at.probeKp[best];
            at.selKd[1] = at.probeKd[best];
        }
    }

    function atResetProbes(at) {
        for (var i = 0; i < AT_GRID_N; i++) {
            at.probeCost[i] = 1e30;
            at.probeValid[i] = false;
            at.probeKp[i] = 0;
            at.probeKd[i] = 0;
        }
    }

    function atBeginStep(at, c) {
        /* Legacy path: fresh candidate on every new 4-step pattern. Grid
           probes and the Final pattern reset their candidate explicitly. */
        if (at.localStep === 0 && !at.cmdObserved) { atBeginCandidate(at); }
        atApplyGainsForStep(at, c);

        /* Probe targets alternate +5/-5 so every grid pair is measured from
           a different angle (otherwise settle would be fictitiously zero). */
        var patIdx = (at.cmdObserved && at.stage === AT_STAGE_PROBE)
            ? ((at.gridIdx & 1) ? 2 : 0) : at.localStep;
        var off = c.stepDeg * AT_PATTERN[patIdx];
        at.target = off;
        at.targetYaw = off;
        at.targetPitch = off;

        at.newStep = true;
        at.phase = 0; /* 0 = Drive, 1 = Hold */
        at.t0 = 0; at.bandSince = -1; at.holdStart = 0;
        at.startAngle = 0; at.peakOver = 0;
        at.holdMin = 0; at.holdMax = 0; at.lastActual = 0;
        at.flips = 0; at.lastSign = 0;

        at.startYaw = 0; at.startPitch = 0;
        at.peakOverYaw = 0; at.peakOverPitch = 0;
        at.holdMinYaw = 0; at.holdMaxYaw = 0;
        at.holdMinPitch = 0; at.holdMaxPitch = 0;
        at.lastYaw = 0; at.lastPitch = 0;
        at.flipsYaw = 0; at.flipsPitch = 0;
        at.signYaw = 0; at.signPitch = 0;

        /* resetCommandMetrics(): command quality is measured per step. */
        at.cmdFlipYaw = 0; at.cmdFlipPitch = 0;
        at.cmdTVYaw = 0; at.cmdTVPitch = 0;
        at.cmdSignYaw = 0; at.cmdSignPitch = 0;
        at.cmdPrevYaw = 0; at.cmdPrevPitch = 0;
        at.cmdHaveYaw = false; at.cmdHavePitch = false;
    }

    function atNewCandEntry() {
        return {
            cost: 1e30, kp: 0, kd: 0, settle: 0, over: 0,
            flips: 0, cmdFlip: 0, cmdTV: 0,
            passed: 0, steps: 0, rejected: false
        };
    }

    function atInit(c) {
        var at = {
            axis: 0, cand: 0, localStep: 0, totalStep: 0, done: false,
            isDiag: !!c.diagonal,
            rejectEnabled: !!c.rejectUnstableCandidates,
            kp: 0, kd: 0, target: 0, targetYaw: 0, targetPitch: 0,
            /* Two-stage grid (only with the quality hook). */
            stage: AT_STAGE_PROBE, gridIdx: 0, probeBest: -1,
            probeCost: [], probeKp: [], probeKd: [], probeValid: [],
            selKp: [0, 0], selKd: [0, 0],
            /* Per-axis/per-candidate history: a candidate that is rejected
               later can never win the final selection. */
            candData: [
                [atNewCandEntry(), atNewCandEntry(), atNewCandEntry()],
                [atNewCandEntry(), atNewCandEntry(), atNewCandEntry()]
            ],
            bestCost: [1e30, 1e30],
            bestKp: [0, 0], bestKd: [0, 0],
            bestSettle: [0, 0], bestOver: [0, 0], bestFlips: [0, 0],
            bestCmdFlip: [0, 0], bestCmdTV: [0, 0],
            /* Command-quality hook state (first call enables qualification). */
            cmdFlipYaw: 0, cmdFlipPitch: 0,
            cmdTVYaw: 0, cmdTVPitch: 0,
            cmdSignYaw: 0, cmdSignPitch: 0,
            cmdPrevYaw: 0, cmdPrevPitch: 0,
            cmdHaveYaw: false, cmdHavePitch: false,
            cmdObserved: false,
            chatter: !!c.chatter, chatterTick: 0,
            result: {
                // Что было ДО автозапуска — единичные коэффициенты.
                initial: {
                    kpYaw: c.initialKpYaw, kdYaw: c.initialKdYaw,
                    kpPitch: c.initialKpPitch, kdPitch: c.initialKdPitch
                },
                kpYaw: 0, kdYaw: 0, kpPitch: 0, kdPitch: 0,
                settleYawMs: 0, settlePitchMs: 0,
                overYaw: 0, overPitch: 0,
                flipsYaw: 0, flipsPitch: 0,
                cmdFlipYaw: 0, cmdFlipPitch: 0,
                cmdTVYaw: 0, cmdTVPitch: 0,
                scenariosDone: 0, probesDone: 0, passed: 0, arrived: 0,
                rejectedSteps: 0, rejectedCandidates: 0,
                valid: false
            }
        };
        atResetProbes(at);
        atBeginCandidate(at);
        atBeginStep(at, c);
        return at;
    }

    /* commitCandidate(): a rejected candidate can never win; the FINAL path
       commits yaw before beginCandidate() resets it for the pitch grid. */
    function atCommitCandidate(at, axis, cand) {
        var e = at.candData[axis][cand];
        if (e.rejected || e.cost >= at.bestCost[axis]) { return; }
        at.bestCost[axis] = e.cost;
        at.bestKp[axis] = e.kp;
        at.bestKd[axis] = e.kd;
        at.bestSettle[axis] = e.settle;
        at.bestOver[axis] = e.over;
        at.bestFlips[axis] = e.flips;
        at.bestCmdFlip[axis] = e.cmdFlip;
        at.bestCmdTV[axis] = e.cmdTV;
    }

    function atFinalize(at) {
        var axis, cand;
        /* Legacy path commits here; Final path already committed each axis. */
        for (axis = 0; axis < 2; axis++) {
            for (cand = 0; cand < AT_CAND_N; cand++) {
                atCommitCandidate(at, axis, cand);
            }
        }
        /* at.result.passed is accumulated per real PASS step in atFinish*();
           skipped (rejected) steps are never counted, as in production. */
        at.result.kpYaw = at.bestKp[0];
        at.result.kdYaw = at.bestKd[0];
        at.result.kpPitch = at.bestKp[1];
        at.result.kdPitch = at.bestKd[1];
        at.result.settleYawMs = at.bestSettle[0];
        at.result.settlePitchMs = at.bestSettle[1];
        at.result.overYaw = at.bestOver[0];
        at.result.overPitch = at.bestOver[1];
        at.result.flipsYaw = at.bestFlips[0];
        at.result.flipsPitch = at.bestFlips[1];
        at.result.cmdFlipYaw = at.bestCmdFlip[0];
        at.result.cmdFlipPitch = at.bestCmdFlip[1];
        at.result.cmdTVYaw = at.bestCmdTV[0];
        at.result.cmdTVPitch = at.bestCmdTV[1];
        at.result.valid = (at.result.passed > 0);
        at.done = true;
    }

    /* commandQuality() from auto_tuner.cpp: graded penalty plus a hard
       disqualification when cmdFlip>2 or TV>80 deg/s. */
    function atCommandQuality(flip, tv) {
        var compliant = (flip <= AT_CMD_FLIP_LIMIT && tv <= AT_CMD_TV_LIMIT);
        return {
            compliant: compliant,
            penalty: (flip + tv / AT_CMD_TV_FLIP_DEG_S) * AT_CMD_PENALTY_MS +
                     (compliant ? 0 : AT_CMD_DISQUALIFY_MS)
        };
    }

    /* accumulateCommand() from auto_tuner.cpp: TV = sum|delta cmd| (first
       sample has no base) and sign changes only outside the +/-0.5 deadband. */
    function atAccumulateCommand(at, cmd, isYaw) {
        if (isYaw) {
            if (at.cmdHaveYaw) { at.cmdTVYaw += Math.abs(cmd - at.cmdPrevYaw); }
            else { at.cmdHaveYaw = true; }
            at.cmdPrevYaw = cmd;
            var sy = cmd > AT_CMD_DEADBAND ? 1 : (cmd < -AT_CMD_DEADBAND ? -1 : 0);
            if (sy !== 0) {
                if (at.cmdSignYaw !== 0 && sy !== at.cmdSignYaw) { at.cmdFlipYaw++; }
                at.cmdSignYaw = sy;
            }
        } else {
            if (at.cmdHavePitch) { at.cmdTVPitch += Math.abs(cmd - at.cmdPrevPitch); }
            else { at.cmdHavePitch = true; }
            at.cmdPrevPitch = cmd;
            var sp = cmd > AT_CMD_DEADBAND ? 1 : (cmd < -AT_CMD_DEADBAND ? -1 : 0);
            if (sp !== 0) {
                if (at.cmdSignPitch !== 0 && sp !== at.cmdSignPitch) { at.cmdFlipPitch++; }
                at.cmdSignPitch = sp;
            }
        }
    }

    /* feedCommandMetrics() hook. cfg.chatter mirrors the FINAL host surrogate:
       a mode whose amplitude shrinks with Kd appears only once the raw
       command is inside the +/-0.5 deadband (i.e. the drive is settled).
       It is added to the hook command only; the plant keeps the clean one. */
    function atFeedCommandMetrics(at, cmdYaw, cmdPitch, kp, kd, enYaw, enPitch) {
        at.cmdObserved = true;
        var modeAmp = Math.max(0, AT_CHATTER_MODE_KP * kp -
                                  AT_CHATTER_MODE_KD * kd - AT_CHATTER_MODE_OFF);
        var nearTarget = (!enYaw || Math.abs(cmdYaw) <= AT_CMD_DEADBAND) &&
                         (!enPitch || Math.abs(cmdPitch) <= AT_CMD_DEADBAND);
        if (at.chatter && modeAmp > AT_CHATTER_MIN_AMP && nearTarget) {
            var mode = ((at.chatterTick / AT_CHATTER_PERIOD_TICKS) & 1)
                ? -modeAmp : modeAmp;
            if (enYaw) { cmdYaw = clamp(cmdYaw + mode, -30, 30); }
            if (enPitch) { cmdPitch = clamp(cmdPitch + mode, -30, 30); }
        }
        at.chatterTick++;
        atAccumulateCommand(at, cmdYaw, true);
        atAccumulateCommand(at, cmdPitch, false);
    }

    /* Single-axis feed: Drive (dwell-in-band or timeout) -> Hold. Returns true
       when the step finished. Mirrors Autotuner::feed() exactly. */
    function atFeedSingle(at, c, actual, nowMs, steps) {
        if (at.newStep) {
            at.newStep = false;
            at.startAngle = actual;
            at.t0 = nowMs;
            at.bandSince = -1;
            at.lastActual = actual;
        }
        var err = at.target - actual;
        var absErr = Math.abs(err);

        if (at.phase === 0) {
            at.peakOver = Math.max(at.peakOver,
                at.target >= at.startAngle ? (actual - at.target) : (at.target - actual));
            if (absErr <= c.bandDeg) {
                if (at.bandSince < 0) { at.bandSince = nowMs; }
            } else {
                at.bandSince = -1;
            }
            if ((at.bandSince >= 0 && nowMs - at.bandSince >= c.settleDwellMs) ||
                nowMs - at.t0 >= c.maxApproachMs) {
                at.phase = 1;
                at.holdStart = nowMs;
                at.holdMin = actual; at.holdMax = actual;
                at.lastSign = 0;
            }
        } else {
            at.holdMin = Math.min(at.holdMin, actual);
            at.holdMax = Math.max(at.holdMax, actual);
            var s = err > c.bandDeg ? 1 : (err < -c.bandDeg ? -1 : 0);
            if (s !== 0) {
                if (at.lastSign === 0) { at.lastSign = s; }
                else if (s !== at.lastSign) { at.flips++; at.lastSign = s; }
            }
            /* Production calls finishStep() before m_lastActual is updated,
               so `actual` in the step record is the previous tick's sample. */
            if (nowMs - at.holdStart >= c.holdMs) {
                atFinishSingle(at, c, steps);
                return true;
            }
        }
        at.lastActual = actual;
        return false;
    }

    function atFinishSingle(at, c, steps) {
        var settleMs = at.bandSince >= 0 ? at.bandSince - at.t0 : c.maxApproachMs;
        var over = Math.max(0, at.peakOver);
        var holdDev = at.holdMax - at.holdMin;
        var arrived = Math.abs(at.lastActual - at.target) <= c.angleTolDeg;

        /* finishStep(): active-axis command quality enters the cost; a
           non-compliant step is disqualified with +1e7 ms. */
        var cmdFlip = at.axis === 0 ? at.cmdFlipYaw : at.cmdFlipPitch;
        var cmdTv = at.axis === 0 ? at.cmdTVYaw : at.cmdTVPitch;
        var cq = atCommandQuality(cmdFlip, cmdTv);
        var cost = arrived
            ? settleMs + over * 900 + at.flips * 600 + holdDev * 400 + cq.penalty
            : 1e7;

        var rejected = false, reason = "";
        if (at.rejectEnabled && at.cmdObserved) {
            if (!cq.compliant) { rejected = true; reason = "CMD"; }
            else if (over > c.rejectOverDeg) { rejected = true; reason = "OVER"; }
        }
        var axisName = at.axis === 0 ? "YAW" : "PITCH";
        var rec = {
            axis: axisName, cand: at.cand, kp: at.kp, kd: at.kd,
            target: at.target, actual: at.lastActual,
            settleMs: settleMs, over: over, flips: at.flips,
            holdDev: holdDev, cmdFlip: cmdFlip, cmdTV: round6(cmdTv),
            arrived: arrived, passed: arrived && !rejected, simulated: true,
            stage: at.stage, pair: at.stage === AT_STAGE_PROBE ? at.gridIdx : -1
        };
        if (rejected) { rec.rejected = true; rec.reason = reason; }
        steps.push(rec);
        at.result.scenariosDone++;
        at.totalStep++;
        if (arrived) { at.result.arrived++; }
        if (!rejected && arrived) { at.result.passed++; }

        /* ── PROBE: one measured step per 4x3 grid pair, no skipped rows. */
        if (at.cmdObserved && at.stage === AT_STAGE_PROBE) {
            at.result.probesDone++;
            at.probeCost[at.gridIdx] = cost;
            at.probeKp[at.gridIdx] = at.kp;
            at.probeKd[at.gridIdx] = at.kd;
            at.probeValid[at.gridIdx] = arrived && cq.compliant && !rejected;
            if (rejected) { at.result.rejectedCandidates++; }
            at.gridIdx++;
            if (at.gridIdx >= AT_GRID_N) {
                atSelectFromGrid(at, at.axis);
                at.gridIdx = 0;
                atResetProbes(at);
                at.stage = AT_STAGE_FINAL;   /* full pattern on the found pair */
                at.localStep = 0;
                at.cand = 0;
                atBeginCandidate(at);
                atBeginStep(at, c);
                return;
            }
            at.localStep = 0;
            atBeginStep(at, c);
            return;
        }

        /* ── FINAL (hook) / LEGACY (no hook): full pattern on one pair. */
        var entry = at.candData[at.axis][at.cand];
        entry.steps++;
        if (rejected) {
            entry.rejected = true;
        } else if (cost < entry.cost) {
            entry.cost = cost;
            entry.kp = at.kp;
            entry.kd = at.kd;
            entry.settle = settleMs;
            entry.over = over;
            entry.flips = at.flips;
            entry.cmdFlip = cmdFlip;
            entry.cmdTV = cmdTv;
        }

        at.localStep++;
        if (rejected) {
            var skipped = 0;
            for (var rs = at.localStep; rs < AT_STEPS_PER_AXIS; rs++) {
                steps.push({
                    axis: axisName, cand: at.cand, kp: at.kp, kd: at.kd,
                    target: c.stepDeg * AT_PATTERN[rs], actual: at.lastActual,
                    settleMs: 0, over: 0, flips: 0, holdDev: 0,
                    cmdFlip: 0, cmdTV: 0,
                    arrived: false, passed: false, rejected: true,
                    reason: reason, simulated: false,
                    stage: at.stage, pair: -1
                });
                at.result.scenariosDone++;
                at.totalStep++;
                skipped++;
            }
            at.result.rejectedSteps += skipped;
            at.result.rejectedCandidates++;
            at.localStep = AT_STEPS_PER_AXIS; /* remaining steps are not driven */
        }
        if (at.localStep >= AT_STEPS_PER_AXIS) {
            at.localStep = 0;
            atCommitCandidate(at, at.axis, at.cand);
            if (at.cmdObserved) {
                if (at.axis === 0) {   /* yaw final done -> grid-probe pitch */
                    at.axis = 1;
                    at.stage = AT_STAGE_PROBE;
                    at.gridIdx = 0;
                    atResetProbes(at);
                    at.cand = 0;
                    atBeginCandidate(at);
                    atBeginStep(at, c);
                    return;
                }
                atFinalize(at);
                return;
            }
            at.cand++;
        }
        if (!at.cmdObserved && at.cand >= AT_CAND_N) { at.cand = 0; at.axis++; }
        if (at.axis >= 2) { atFinalize(at); return; }
        atBeginStep(at, c);
    }

    /* Diagonal feed: both errors are tracked per tick; Drive exits only when
       BOTH axes are in band; flips/overshoot/holdDev are scored per axis. */
    function atFeedDiagonal(at, c, yaw, pitch, nowMs, steps) {
        if (at.newStep) {
            at.newStep = false;
            at.startYaw = yaw;
            at.startPitch = pitch;
            at.t0 = nowMs;
            at.bandSince = -1;
            at.lastYaw = yaw;
            at.lastPitch = pitch;
        }
        var ey = at.targetYaw - yaw;
        var ep = at.targetPitch - pitch;
        var ay = Math.abs(ey), ap = Math.abs(ep);

        if (at.phase === 0) {
            at.peakOverYaw = Math.max(at.peakOverYaw,
                at.targetYaw >= at.startYaw ? (yaw - at.targetYaw) : (at.targetYaw - yaw));
            at.peakOverPitch = Math.max(at.peakOverPitch,
                at.targetPitch >= at.startPitch ? (pitch - at.targetPitch) : (at.targetPitch - pitch));
            if (ay <= c.bandDeg && ap <= c.bandDeg) {
                if (at.bandSince < 0) { at.bandSince = nowMs; }
            } else {
                at.bandSince = -1;
            }
            if ((at.bandSince >= 0 && nowMs - at.bandSince >= c.settleDwellMs) ||
                nowMs - at.t0 >= c.maxApproachMs) {
                at.phase = 1;
                at.holdStart = nowMs;
                at.holdMinYaw = at.holdMaxYaw = yaw;
                at.holdMinPitch = at.holdMaxPitch = pitch;
                at.signYaw = 0; at.signPitch = 0;
            }
        } else {
            at.holdMinYaw = Math.min(at.holdMinYaw, yaw);
            at.holdMaxYaw = Math.max(at.holdMaxYaw, yaw);
            at.holdMinPitch = Math.min(at.holdMinPitch, pitch);
            at.holdMaxPitch = Math.max(at.holdMaxPitch, pitch);
            var sy = ey > c.bandDeg ? 1 : (ey < -c.bandDeg ? -1 : 0);
            if (sy !== 0) {
                if (at.signYaw === 0) { at.signYaw = sy; }
                else if (sy !== at.signYaw) { at.flipsYaw++; at.signYaw = sy; }
            }
            var sp = ep > c.bandDeg ? 1 : (ep < -c.bandDeg ? -1 : 0);
            if (sp !== 0) {
                if (at.signPitch === 0) { at.signPitch = sp; }
                else if (sp !== at.signPitch) { at.flipsPitch++; at.signPitch = sp; }
            }
            if (nowMs - at.holdStart >= c.holdMs) {
                atFinishDiagonal(at, c, steps);
                return true;
            }
        }
        at.lastYaw = yaw;
        at.lastPitch = pitch;
        return false;
    }

    function atFinishDiagonal(at, c, steps) {
        var settleMs = at.bandSince >= 0 ? at.bandSince - at.t0 : c.maxApproachMs;
        var holdDevYaw = at.holdMaxYaw - at.holdMinYaw;
        var holdDevPitch = at.holdMaxPitch - at.holdMinPitch;
        var overYaw = Math.max(0, at.peakOverYaw);
        var overPitch = Math.max(0, at.peakOverPitch);
        var arrivedYaw = Math.abs(at.lastYaw - at.targetYaw) <= c.angleTolDeg;
        var arrivedPitch = Math.abs(at.lastPitch - at.targetPitch) <= c.angleTolDeg;
        var arrived = arrivedYaw && arrivedPitch;

        /* finishDiagonalStep(): each axis carries its own command penalty;
           either axis out of limits disqualifies the whole step (+1e7). */
        var cqYaw = atCommandQuality(at.cmdFlipYaw, at.cmdTVYaw);
        var cqPitch = atCommandQuality(at.cmdFlipPitch, at.cmdTVPitch);
        var costYaw = settleMs + overYaw * 900 + at.flipsYaw * 600 +
                     holdDevYaw * 400 + cqYaw.penalty;
        var costPitch = settleMs + overPitch * 900 + at.flipsPitch * 600 +
                       holdDevPitch * 400 + cqPitch.penalty;
        var cost = arrived ? costYaw + costPitch : 1e7;

        var overMax = Math.max(overYaw, overPitch);
        var rejected = false, reason = "";
        if (at.rejectEnabled && at.cmdObserved) {
            if (!cqYaw.compliant || !cqPitch.compliant) { rejected = true; reason = "CMD"; }
            else if (overMax > c.rejectOverDeg) { rejected = true; reason = "OVER"; }
        }
        var rec = {
            axis: "DIAG", cand: at.cand, kp: at.kp, kd: at.kd,
            target: at.targetYaw, actual: at.lastYaw,
            settleMs: settleMs, over: overMax,
            flips: at.flipsYaw + at.flipsPitch,
            holdDev: Math.max(holdDevYaw, holdDevPitch),
            cmdFlip: Math.max(at.cmdFlipYaw, at.cmdFlipPitch),
            cmdTV: round6(Math.max(at.cmdTVYaw, at.cmdTVPitch)),
            arrived: arrived, passed: arrived && !rejected, simulated: true,
            stage: at.stage, pair: at.stage === AT_STAGE_PROBE ? at.gridIdx : -1
        };
        if (rejected) { rec.rejected = true; rec.reason = reason; }
        steps.push(rec);
        at.result.scenariosDone++;
        at.totalStep++;
        if (arrived) { at.result.arrived++; }
        if (!rejected && arrived) { at.result.passed++; }

        /* ── PROBE: one measured diagonal step per grid pair. */
        if (at.cmdObserved && at.stage === AT_STAGE_PROBE) {
            at.result.probesDone++;
            at.probeCost[at.gridIdx] = cost;
            at.probeKp[at.gridIdx] = at.kp;
            at.probeKd[at.gridIdx] = at.kd;
            at.probeValid[at.gridIdx] = arrived && cqYaw.compliant &&
                                        cqPitch.compliant && !rejected;
            if (rejected) { at.result.rejectedCandidates++; }
            at.gridIdx++;
            if (at.gridIdx >= AT_GRID_N) {
                atSelectFromGrid(at, 0);
                at.gridIdx = 0;
                atResetProbes(at);
                at.stage = AT_STAGE_FINAL;
                at.localStep = 0;
                at.cand = 0;
                atBeginCandidate(at);
                atBeginStep(at, c);
                return;
            }
            at.localStep = 0;
            atBeginStep(at, c);
            return;
        }

        /* ── FINAL (hook) / LEGACY (no hook). */
        var eYaw = at.candData[0][at.cand];
        var ePitch = at.candData[1][at.cand];
        eYaw.steps++;
        ePitch.steps++;
        if (rejected) {
            eYaw.rejected = true;
            ePitch.rejected = true;
        } else if (cost < eYaw.cost) {
            eYaw.cost = ePitch.cost = cost;
            eYaw.kp = ePitch.kp = at.kp;
            eYaw.kd = ePitch.kd = at.kd;
            eYaw.settle = ePitch.settle = settleMs;
            eYaw.over = overYaw; ePitch.over = overPitch;
            eYaw.flips = at.flipsYaw; ePitch.flips = at.flipsPitch;
            eYaw.cmdFlip = at.cmdFlipYaw; ePitch.cmdFlip = at.cmdFlipPitch;
            eYaw.cmdTV = at.cmdTVYaw; ePitch.cmdTV = at.cmdTVPitch;
        }

        at.localStep++;
        if (rejected) {
            var skipped = 0;
            for (var rs = at.localStep; rs < AT_STEPS_PER_AXIS; rs++) {
                steps.push({
                    axis: "DIAG", cand: at.cand, kp: at.kp, kd: at.kd,
                    target: c.stepDeg * AT_PATTERN[rs], actual: at.lastYaw,
                    settleMs: 0, over: 0, flips: 0, holdDev: 0,
                    cmdFlip: 0, cmdTV: 0,
                    arrived: false, passed: false, rejected: true,
                    reason: reason, simulated: false,
                    stage: at.stage, pair: -1
                });
                at.result.scenariosDone++;
                at.totalStep++;
                skipped++;
            }
            at.result.rejectedSteps += skipped;
            at.result.rejectedCandidates++;
            at.localStep = AT_STEPS_PER_AXIS; /* remaining steps are not driven */
        }
        if (at.localStep >= AT_STEPS_PER_AXIS) {
            at.localStep = 0;
            atCommitCandidate(at, 0, at.cand);
            atCommitCandidate(at, 1, at.cand);
            if (at.cmdObserved) { atFinalize(at); return; }
            at.cand++;
        }
        if (!at.cmdObserved && at.cand >= AT_CAND_N) { atFinalize(at); return; }
        atBeginStep(at, c);
    }

    /* ------------------------------------------------------------------
     * Public runAutotune(): full autotune dataset + per-step scores.
     *
     * Notes for the GUI:
     *  - expected_* is the current AUTOTUNE TARGET (not a trapezoid profile):
     *    the production tuner steps the target instantly at step boundaries.
     *  - A candidate's new Kp/Kd is used from the first tick of its step;
     *    unlike the C++ adapter, JS keeps slew/integral/plant state across the
     *    boundary (no reset), which is the physically continuous behaviour.
     *  - duration_ms is the final simulated tick, not cfg.durationMs.
     *  - bothChannels is a display hint only; channel is always "TV".
     * ------------------------------------------------------------------ */
    function runAutotune(cfg) {
        var c = sanitizeAutotune(cfg);
        var plant = createPlant(c);
        var at = atInit(c);
        var steps = [];
        var samples = [];
        /* Grid path: 12 probes + 4 final steps per axis (16 diag / 32).
           Legacy (no-hook) path stays at 12 / 24. */
        var totalSteps = c.diagonal ? 16 : 32;
        var perStepTicks = Math.ceil(c.maxApproachMs / c.dtMs) +
                           Math.ceil(c.holdMs / c.dtMs) + 4;
        var maxTicks = totalSteps * perStepTicks + 20;

        for (var k = 0; k <= maxTicks && !at.done; k++) {
            var t = k * c.dtMs;
            var refY, refP, enY, enP;
            if (c.diagonal) {
                refY = at.targetYaw; refP = at.targetPitch;
                enY = true; enP = true;
            } else if (at.axis === 0) {
                refY = at.target; refP = 0;
                enY = true; enP = false;
            } else {
                refY = 0; refP = at.target;
                enY = false; enP = true;
            }

            /* Same kffV/useFeedForward config as SIM-01; autotune targets
               are instantaneous steps, so their reference velocity is 0. */
            var out = plant.step(refY, refP, at.kp, at.kd, enY, enP, 0, 0);
            samples.push(makeSample(t, refY, refP, out));

            /* Production calls feedCommandMetrics() once per tick with the
               RAW adapter command (before the drift-bias compensation), not
               the wire command; the first call enables qualification. */
            var rawY = enY ? out.cmdY - c.biasYaw : 0;
            var rawP = enP ? out.cmdP - c.biasPitch : 0;
            atFeedCommandMetrics(at, rawY, rawP, at.kp, at.kd, enY, enP);
            if (c.diagonal) {
                atFeedDiagonal(at, c, out.measY, out.measP, t, steps);
            } else {
                atFeedSingle(at, c, at.axis === 0 ? out.measY : out.measP, t, steps);
            }
        }

        return {
            test: "SIM-02",
            name: "Автотюнер: шаги +5/0/−5/0 с моделью ГСП",
            duration_ms: samples.length ? Math.round(samples[samples.length - 1].t) : 0,
            frame_w: FRAME_W,
            frame_h: FRAME_H,
            samples: samples,
            autotune: { steps: steps, result: at.result }
        };
    }

    /* ------------------------------------------------------------------
     * SIM-05: before/after verdict for the autotuner.
     *
     * The SAME 24-step (or 12-step diagonal) target scenario is replayed
     * twice through the identical PID+GSP plant with FIXED gains:
     *   BEFORE = unity Kp=1 / Kd=0
     *   AFTER  = the gains selected by runAutotune()
     * A step passes only if BOTH
     *   - the visualizer metric holds on the settled window: max|expected-real| <= 2 deg
     *   - the production arrival criterion holds: |actual - target| <= angleTolDeg
     * The check never hard-codes verdict strings: they follow from the numbers.
     *
     * runAutotune() DISCOVERS the gains with the production 4x3 grid probe;
     * with the calibrated host surrogate that pair is Kp=2/Kd=6. BEFORE uses
     * the explicit `initial*` unity gains from the config (1/0 by default),
     * not a made-up weaker controller. The fixed replays below deliberately
     * have no quality hook, so they keep the legacy 24/12 pattern. Callers may
     * override kdMax, base gains or the initial gains; verdicts always come
     * from the measured numbers.
     *
     * Unity gains genuinely FAIL here (yaw settles ~0.627 deg off target,
     * above the 0.6 deg arrival tolerance), so no artificial/harder scenario
     * was substituted.
     * ------------------------------------------------------------------ */
    function runFixedSteps(c, gains) {
        var plant = createPlant(c);
        var at = atInit(c);
        /* Fixed-gain replays (SIM-05 before/after) have no candidate to
           reject; every logical step is really simulated. */
        at.rejectEnabled = false;
        var steps = [], samples = [], holdBuf = [];
        var totalSteps = c.diagonal ? 12 : 24;
        var perStepTicks = Math.ceil(c.maxApproachMs / c.dtMs) +
                           Math.ceil(c.holdMs / c.dtMs) + 4;
        var maxTicks = totalSteps * perStepTicks + 20;
        var i, k;

        for (k = 0; k <= maxTicks && !at.done; k++) {
            var t = k * c.dtMs;
            var refY, refP, enY, enP;
            if (c.diagonal) {
                at.kp = gains.kpYaw; at.kd = gains.kdYaw;
                refY = at.targetYaw; refP = at.targetPitch;
                enY = true; enP = true;
            } else if (at.axis === 0) {
                at.kp = gains.kpYaw; at.kd = gains.kdYaw;
                refY = at.target; refP = 0;
                enY = true; enP = false;
            } else {
                at.kp = gains.kpPitch; at.kd = gains.kdPitch;
                refY = 0; refP = at.target;
                enY = false; enP = true;
            }

            /* BEFORE and AFTER use the identical FF config; both replay
               step targets, hence zero reference velocity/FF here. */
            var out = plant.step(refY, refP, at.kp, at.kd, enY, enP, 0, 0);
            var sample = makeSample(t, refY, refP, out);
            samples.push(sample);

            var inHold = (at.phase === 1);
            var finished;
            if (c.diagonal) {
                finished = atFeedDiagonal(at, c, out.measY, out.measP, t, steps);
            } else {
                finished = atFeedSingle(at, c, at.axis === 0 ? out.measY : out.measP, t, steps);
            }
            if (inHold || at.phase === 1) { holdBuf.push(sample); }

            if (finished) {
                var rec = steps[steps.length - 1];
                var maxErr = 0;
                for (i = 0; i < holdBuf.length; i++) {
                    var e = Math.abs(holdBuf[i].expected_yaw - holdBuf[i].real_yaw);
                    if (c.diagonal) {
                        e = Math.max(e, Math.abs(holdBuf[i].expected_pitch - holdBuf[i].real_pitch));
                    }
                    if (e > maxErr) { maxErr = e; }
                }
                rec.maxErrDeg = maxErr;
                rec.visualPass = (maxErr <= 2);
                /* rec.passed is the production arrival flag from atFinish*(). */
                rec.passed = rec.passed && rec.visualPass;
                holdBuf = [];
            }
        }

        var passed = 0, arrived = 0, simulated = 0;
        var maxErrAll = 0, settleMs = 0, overshoot = 0, holdFlips = 0;
        for (i = 0; i < steps.length; i++) {
            if (steps[i].passed) { passed++; }
            /* Accounting: rejected/skipped rows are logical placeholders —
               they are neither arrivals nor failures of the real controller. */
            if (steps[i].simulated !== false) {
                simulated++;
                if (steps[i].arrived === true) { arrived++; }
            }
            if (steps[i].maxErrDeg > maxErrAll) { maxErrAll = steps[i].maxErrDeg; }
            if (steps[i].settleMs > settleMs) { settleMs = steps[i].settleMs; }
            if (steps[i].over > overshoot) { overshoot = steps[i].over; }
            holdFlips += steps[i].flips;
        }
        var flips = 0, tv = 0, prevY = null, prevP = null;
        /* Total variation of the wire command. */
        for (i = 0; i < samples.length; i++) {
            var s = samples[i];
            if (prevY !== null) {
                tv += Math.abs(s.cmd_yaw - prevY);
                if (c.diagonal) { tv += Math.abs(s.cmd_pitch - prevP); }
            }
            prevY = s.cmd_yaw;
            prevP = s.cmd_pitch;
        }
        /* Command sign flips with the same 0.5 deg/s deadband as compare(). */
        var lastSign = 0;
        for (i = 0; i < samples.length; i++) {
            var sg = signDead(samples[i].cmd_yaw, 0.5);
            if (sg !== 0) {
                if (lastSign !== 0 && sg !== lastSign) { flips++; }
                lastSign = sg;
            }
            if (c.diagonal) {
                var sp = signDead(samples[i].cmd_pitch, 0.5);
                if (sp !== 0) {
                    if (lastSign !== 0 && sp !== lastSign) { flips++; }
                    lastSign = sp;
                }
            }
        }

        return {
            metrics: {
                passed: passed,
                arrived: arrived,
                total: steps.length,
                simulated: simulated,
                skipped: steps.length - simulated,
                maxErrDeg: round6(maxErrAll),
                settleMs: settleMs,
                overshootDeg: round6(overshoot),
                cmdFlip: flips,
                holdFlips: holdFlips,
                tv: round6(tv)
            },
            samples: samples,
            steps: steps
        };
    }

    /* ------------------------------------------------------------------
     * Time-based SIM-05 verdict (replaces the arrival-only verdict).
     * Aggregate = MAX settle over all steps (worst step, documented choice).
     * Bound     = cfg-level theoreticalMin(cfg).T_min — the same calibrated
     *             physical criterion as boundCheck(), using the SAME
     *             maxOverheadPct (default 50 %, cfg-configurable). Per-step
     *             bounds for the 5 deg pattern are reported too, but the
     *             criterion is the cfg-level SIM-01 step bound the GUI
     *             compares against. Thresholds are NOT loosened: the clean
     *             Kp=2/Kd=6 pair honestly FAILs this bound (99.01 % > 50 %).
     * cmdFlip/TV gates are applied only if the caller supplies maxCmdFlip /
     * maxCmdTV; otherwise their measured values are reported, not invented.
     * ------------------------------------------------------------------ */
    function autotuneTimeVerdict(m, theory, c, x) {
        var pct = Math.max(0, val(x, "maxOverheadPct", 50));
        var limit = theory.T_min * (1 + pct / 100);
        var reasons = [];
        /* Only SIMULATED steps can arrive. Rows skipped after CAND REJECT are
           accounted in `total`/`scenariosDone` but are not controller failures. */
        var arrivedN = typeof m.arrived === "number" ? m.arrived : m.passed;
        var simulatedN = typeof m.simulated === "number" ? m.simulated : m.total;
        if (arrivedN !== simulatedN) {
            reasons.push("ARRIVE " + arrivedN + "/" + simulatedN);
        }
        if (m.settleMs > limit) {
            reasons.push("SETTLE " + m.settleMs + "ms > T_phys " +
                Math.round(theory.T_min * 1000) / 1000 + "ms x" +
                (Math.round((1 + pct / 100) * 100) / 100).toFixed(2));
        }
        if (m.overshootDeg > c.rejectOverDeg) {
            reasons.push("OVER " + m.overshootDeg + "deg");
        }
        var flipGuard = val(x, "maxCmdFlip", -1);
        if (flipGuard >= 0 && m.cmdFlip > flipGuard) {
            reasons.push("FLIPS " + m.cmdFlip);
        }
        var tvGuard = val(x, "maxCmdTV", -1);
        if (tvGuard >= 0 && m.tv > tvGuard) {
            reasons.push("TV " + m.tv);
        }
        return {
            pass: reasons.length === 0,
            reason: reasons.length ? reasons.join("; ") : "",
            limitMs: limit,
            pct: pct
        };
    }

    function runAutotuneCheck(cfg) {
        /* Exactly the caller's config: no gain/timing overrides. */
        var tuned = runAutotune(cfg);
        var c = sanitizeAutotune(cfg);
        var r = tuned.autotune.result;

        var before = runFixedSteps(c, {
            kpYaw: c.initialKpYaw, kdYaw: c.initialKdYaw,
            kpPitch: c.initialKpPitch, kdPitch: c.initialKdPitch
        });
        var after = runFixedSteps(c, {
            kpYaw: r.kpYaw, kdYaw: r.kdYaw,
            kpPitch: r.kpPitch, kdPitch: r.kdPitch
        });

        /* Theoretical bound per step: distance travelled from the previous
           target to this one (+5,0,-5,0 -> 5 deg each). The measured settleMs
           stays exactly as produced by the production state machine. */
        var atSteps = [], prevTarget = 0, i, key, k2;
        /* Same calibrated cfg as runAutotune()/run(); only the distance changes
           per step — no default-only or hand-picked physics subset. */
        function stepCfg(dist) {
            var q = {};
            for (k2 in (cfg || {})) {
                if (Object.prototype.hasOwnProperty.call(cfg, k2)) { q[k2] = cfg[k2]; }
            }
            q.stepDeg = dist;
            return q;
        }
        for (i = 0; i < tuned.autotune.steps.length; i++) {
            var src = tuned.autotune.steps[i];
            var st = {};
            for (key in src) {
                if (Object.prototype.hasOwnProperty.call(src, key)) { st[key] = src[key]; }
            }
            var dist = Math.abs(st.target - prevTarget);
            var tmin = theoreticalMin(stepCfg(dist));
            st.tMinMs = tmin.T_min;
            st.settleOverheadMs = Math.round((st.settleMs - tmin.T_min) * 1000) / 1000;
            atSteps.push(st);
            prevTarget = st.target;
        }
        var stepTheory = theoreticalMin(stepCfg(c.stepDeg));
        var verdictTheory = theoreticalMin(cfg);
        var vBefore = autotuneTimeVerdict(before.metrics, verdictTheory, c, cfg || {});
        var vAfter = autotuneTimeVerdict(after.metrics, verdictTheory, c, cfg || {});

        function perStepBounds(res) {
            var arr = [], prev = 0, j;
            for (j = 0; j < res.steps.length; j++) {
                var dist = Math.abs(res.steps[j].target - prev);
                arr.push(theoreticalMin(stepCfg(dist)).T_min);
                prev = res.steps[j].target;
            }
            return arr;
        }
        var runs = [before, after];
        for (var ri = 0; ri < runs.length; ri++) {
            var m = runs[ri].metrics, sum = 0;
            m.tPhysMs = verdictTheory.T_min;
            m.settleLimitMs = vBefore.limitMs;
            m.overheadMs = Math.round((m.settleMs - m.tPhysMs) * 1000) / 1000;
            m.overheadPct = m.tPhysMs > 0
                ? Math.round(m.overheadMs / m.tPhysMs * 10000) / 100 : -1;
            m.tPhysPerStepMs = perStepBounds(runs[ri]);
            for (var sj = 0; sj < runs[ri].steps.length; sj++) {
                sum += runs[ri].steps[sj].settleMs;
            }
            m.meanSettleMs = runs[ri].steps.length
                ? Math.round(sum / runs[ri].steps.length * 1000) / 1000 : 0;
        }

        return {
            test: "SIM-05",
            name: "Автотюнер: до и после (unity → подобранные Kp/Kd)",
            duration_ms: after.samples.length
                ? Math.round(after.samples[after.samples.length - 1].t) : 0,
            frame_w: FRAME_W,
            frame_h: FRAME_H,
            theory: stepTheory,
            before: before.metrics,
            after: after.metrics,
            autotune: {
                steps: atSteps,
                result: tuned.autotune.result
            },
            verdict: {
                before: vBefore.pass ? "PASS" : "FAIL",
                after: vAfter.pass ? "PASS" : "FAIL",
                reasons: { before: vBefore.reason, after: vAfter.reason }
            },
            samples: after.samples
        };
    }

    /* ------------------------------------------------------------------
     * Acceptance suite: five FIXED cases replayed twice on the SAME
     * calibrated plant from identical initial conditions:
     *   BEFORE = unity gains Kp=1 / Kd=0 (both axes), never configurable
     *   AFTER  = gains DISCOVERED by runAutotune(cfg)'s 4x3 grid
     *
     * Criteria are constants of this file. They are never derived from the
     * measurements and are not relaxed for either side:
     *   A1/A2/A3 (step, per axis on A3): |final error| <= 0.6 deg,
     *           overshoot <= 1 deg, cmdFlip <= 2, TV <= 80 deg/s
     *   A4 (2 s hold after a step): hold deviation <= 0.6 deg,
     *           drift <= 0.1 deg/s
     *   A5 (+5 -> 0 -> -5 -> 0): |final error| <= 0.6 deg and
     *           ZERO command sign flips in the final 1 s
     * Command quality is measured on the RAW rate command (before the
     * drift-bias added on the wire), exactly as auto_tuner.cpp's quality
     * hook does; the 0.5 deg/s hysteresis deadband is the same constant.
     *
     * Measured settle vs theoreticalMin().T_min is reported in a SEPARATE
     * informational column and NEVER enters a verdict: the time overrun is
     * a distinct open defect (R22), not one of the five criteria.
     * ------------------------------------------------------------------ */
    var ACC_ERR_DEG = 0.6;
    var ACC_OVER_DEG = 1.0;
    var ACC_FLIP_LIMIT = AT_CMD_FLIP_LIMIT;      /* 2  (auto_tuner.h) */
    var ACC_TV_LIMIT = AT_CMD_TV_LIMIT;          /* 80 deg/s (auto_tuner.h) */
    var ACC_HOLD_DEV_DEG = 0.6;
    var ACC_DRIFT_LIMIT = 0.1;                   /* deg/s */
    var ACC_DEADBAND = AT_CMD_DEADBAND;           /* 0.5 deg/s */
    var ACC_HOLD_MS = 2000;                       /* A4: hold for 2 s */
    var ACC_LAST_MS = 1000;                       /* A5: last 1 s */
    var ACC_BAND_DEG = 0.4;                       /* informational settle band */
    var ACC_DWELL_MS = 200;
    var ACC_UNITY = { kpYaw: 1, kdYaw: 0, kpPitch: 1, kdPitch: 0 };

    function accSign(v) {
        return v > ACC_DEADBAND ? 1 : (v < -ACC_DEADBAND ? -1 : 0);
    }

    function accFlipCount(cmd, from) {
        var last = 0, n = 0, s, i;
        for (i = from; i < cmd.length; i++) {
            s = accSign(cmd[i]);
            if (s !== 0) {
                if (last !== 0 && s !== last) { n++; }
                last = s;
            }
        }
        return n;
    }

    function accTV(cmd) {
        var tv = 0, i;
        for (i = 1; i < cmd.length; i++) { tv += Math.abs(cmd[i] - cmd[i - 1]); }
        return round6(tv);
    }

    /* Least-squares slope over the hold window: x in ms -> result in deg/s. */
    function accSlope(xs, ys) {
        var n = xs.length, sx = 0, sy = 0, sxx = 0, sxy = 0, i;
        if (n < 2) { return 0; }
        for (i = 0; i < n; i++) {
            sx += xs[i]; sy += ys[i]; sxx += xs[i] * xs[i]; sxy += xs[i] * ys[i];
        }
        var den = n * sxx - sx * sx;
        if (!(Math.abs(den) > 1e-9)) { return 0; }
        return (n * sxy - sx * sy) / den * 1000;
    }

    /* Informational settling time: visualizer rule (0.4 deg for 200 ms). */
    function accSettle(samples, enY, enP, fromMs) {
        var since = -1, settle = -1, e, i;
        for (i = 0; i < samples.length; i++) {
            if (fromMs !== undefined && samples[i].t < fromMs) { continue; }
            e = Math.abs(samples[i].expected_yaw - samples[i].real_yaw);
            if (enP) {
                e = Math.max(e, Math.abs(samples[i].expected_pitch - samples[i].real_pitch));
            }
            if (e <= ACC_BAND_DEG) {
                if (since < 0) { since = samples[i].t; }
                if (settle < 0 && samples[i].t - since >= ACC_DWELL_MS - 1e-6) {
                    settle = samples[i].t;
                }
            } else {
                since = -1;
            }
        }
        return settle;
    }

    /* One acceptance replay: instantaneous waypoint targets, no reference
       feed-forward (exactly like the production tuner's step targets). */
    function accRun(c, gains, spec, tPhysMs) {
        var plant = createPlant(c);
        var samples = [];
        var ticks = Math.floor(spec.durationMs / c.dtMs + 1e-9);
        var wps = spec.waypoints;
        var wi = 0, tY = 0, tP = 0, dirY = 0, dirP = 0;
        var dirSeriesY = [], dirSeriesP = [];
        var usePitch = (!spec.enY && spec.enP);
        var kp = usePitch ? gains.kpPitch : gains.kpYaw;
        var kd = usePitch ? gains.kdPitch : gains.kdYaw;
        var k, t, w, ny, np, out, sample;

        for (k = 0; k <= ticks; k++) {
            t = k * c.dtMs;
            while (wi < wps.length && wps[wi].t <= t + 1e-9) {
                w = wps[wi];
                ny = w.y === undefined ? tY : w.y;
                np = w.p === undefined ? tP : w.p;
                if (ny > tY) { dirY = 1; } else if (ny < tY) { dirY = -1; }
                if (np > tP) { dirP = 1; } else if (np < tP) { dirP = -1; }
                tY = ny; tP = np;
                wi++;
            }
            /* Overshoot is measured against the CURRENT step direction, not
               the final one (A5 changes direction three times). */
            dirSeriesY.push(dirY); dirSeriesP.push(dirP);
            out = plant.step(spec.enY ? tY : 0, spec.enP ? tP : 0,
                             kp, kd, spec.enY, spec.enP, 0, 0);
            sample = makeSample(t, spec.enY ? tY : 0, spec.enP ? tP : 0, out);
            /* Production quality hook sees the raw command, not wire+bias. */
            sample.raw_cmd_yaw = out.cmdY - c.biasYaw;
            sample.raw_cmd_pitch = out.cmdP - c.biasPitch;
            samples.push(sample);
        }

        var axes = [];
        if (spec.enY) { axes.push({ name: "YAW", key: "yaw" }); }
        if (spec.enP) { axes.push({ name: "PITCH", key: "pitch" }); }
        var detail = {}, agg = {
            errorDeg: 0, overDeg: 0, flips: 0, tv: 0,
            holdDevDeg: 0, driftDegS: 0, lastFlips: 0
        };
        var ai, i, s, expKey, realKey, cmdKey, dirSeries, e, ov, cmd;
        var finalErr, over, holdDev, ht, hy, lastFrom;

        for (ai = 0; ai < axes.length; ai++) {
            expKey = "expected_" + axes[ai].key;
            realKey = "real_" + axes[ai].key;
            cmdKey = "raw_cmd_" + axes[ai].key;
            dirSeries = axes[ai].key === "yaw" ? dirSeriesY : dirSeriesP;
            cmd = [];
            ht = []; hy = [];
            finalErr = 0; over = 0; holdDev = 0; lastFrom = samples.length;
            for (i = 0; i < samples.length; i++) {
                s = samples[i];
                e = Math.abs(s[expKey] - s[realKey]);
                if (i === samples.length - 1) { finalErr = e; }
                if (dirSeries[i] !== 0) {
                    ov = dirSeries[i] * (s[realKey] - s[expKey]);
                    if (ov > over) { over = ov; }
                }
                cmd.push(s[cmdKey]);
                if (spec.holdStartMs >= 0 && s.t >= spec.holdStartMs &&
                    s.t <= spec.holdEndMs) {
                    if (e > holdDev) { holdDev = e; }
                    ht.push(s.t); hy.push(s[realKey]);
                }
                if (spec.lastWindowMs && lastFrom === samples.length &&
                    s.t >= spec.durationMs - spec.lastWindowMs) {
                    lastFrom = i;
                }
            }
            var m = {
                errorDeg: round6(finalErr),
                overDeg: round6(Math.max(0, over)),
                flips: accFlipCount(cmd, 0),
                tv: accTV(cmd),
                holdDevDeg: round6(holdDev),
                driftDegS: round6(accSlope(ht, hy)),
                lastFlips: spec.lastWindowMs ? accFlipCount(cmd, lastFrom) : accFlipCount(cmd, 0)
            };
            detail[axes[ai].name] = m;
            agg.errorDeg = Math.max(agg.errorDeg, m.errorDeg);
            agg.overDeg = Math.max(agg.overDeg, m.overDeg);
            agg.flips = Math.max(agg.flips, m.flips);
            agg.tv = Math.max(agg.tv, m.tv);
            agg.holdDevDeg = Math.max(agg.holdDevDeg, m.holdDevDeg);
            agg.driftDegS = Math.max(agg.driftDegS, Math.abs(m.driftDegS));
            agg.lastFlips = Math.max(agg.lastFlips, m.lastFlips);
        }

        var settleMs = accSettle(samples, spec.enY, spec.enP, spec.settleFromMs);
        agg.settleMs = settleMs;
        agg.tPhysMs = tPhysMs;
        agg.overheadPct = (settleMs < 0 || tPhysMs <= 0)
            ? -1 : Math.round((settleMs - tPhysMs) / tPhysMs * 10000) / 100;
        agg.timeNote = "INFORMATIONAL ONLY (R22) — not an acceptance criterion";

        var reasons = [];
        if (spec.kind === "step") {
            if (!(agg.errorDeg <= ACC_ERR_DEG)) {
                reasons.push("ERR " + agg.errorDeg + " > " + ACC_ERR_DEG + "deg");
            }
            if (!(agg.overDeg <= ACC_OVER_DEG)) {
                reasons.push("OVER " + agg.overDeg + " > " + ACC_OVER_DEG + "deg");
            }
            if (!(agg.flips <= ACC_FLIP_LIMIT)) {
                reasons.push("FLIPS " + agg.flips + " > " + ACC_FLIP_LIMIT);
            }
            if (!(agg.tv <= ACC_TV_LIMIT)) {
                reasons.push("TV " + agg.tv + " > " + ACC_TV_LIMIT);
            }
        } else if (spec.kind === "hold") {
            if (!(agg.holdDevDeg <= ACC_HOLD_DEV_DEG)) {
                reasons.push("HOLD " + agg.holdDevDeg + " > " + ACC_HOLD_DEV_DEG + "deg");
            }
            if (!(agg.driftDegS <= ACC_DRIFT_LIMIT)) {
                reasons.push("DRIFT " + agg.driftDegS + " > " + ACC_DRIFT_LIMIT + "deg/s");
            }
        } else if (spec.kind === "return") {
            if (!(agg.errorDeg <= ACC_ERR_DEG)) {
                reasons.push("ERR " + agg.errorDeg + " > " + ACC_ERR_DEG + "deg");
            }
            if (agg.lastFlips !== 0) {
                reasons.push("LAST-1s FLIPS " + agg.lastFlips + " > 0");
            }
        }
        agg.verdict = reasons.length ? "FAIL" : "PASS";
        agg.reasons = reasons;
        agg.axes = detail;
        return agg;
    }

    function acceptanceSuite(cfg) {
        var c = sanitizeAutotune(cfg);
        var tuned = runAutotune(cfg);
        var r = tuned.autotune.result;
        var afterGains = {
            kpYaw: r.kpYaw, kdYaw: r.kdYaw,
            kpPitch: r.kpPitch, kdPitch: r.kdPitch
        };
        var specs = [
            { id: "A1", name: "+10° ступень (одна ось)", kind: "step",
              enY: true, enP: false, waypoints: [{ t: 0, y: 10 }],
              durationMs: 4000, holdStartMs: -1, holdEndMs: -1,
              lastWindowMs: 0, infoStepDeg: 10 },
            { id: "A2", name: "−10° ступень (одна ось)", kind: "step",
              enY: true, enP: false, waypoints: [{ t: 0, y: -10 }],
              durationMs: 4000, holdStartMs: -1, holdEndMs: -1,
              lastWindowMs: 0, infoStepDeg: 10 },
            { id: "A3", name: "+10/+10 диагональ (по каждой оси)", kind: "step",
              enY: true, enP: true, waypoints: [{ t: 0, y: 10, p: 10 }],
              durationMs: 4000, holdStartMs: -1, holdEndMs: -1,
              lastWindowMs: 0, infoStepDeg: 10 },
            { id: "A4", name: "удержание 2 с после ступени +10°", kind: "hold",
              enY: true, enP: false, waypoints: [{ t: 0, y: 10 }],
              durationMs: 4500, holdStartMs: 2000,
              holdEndMs: 2000 + ACC_HOLD_MS,
              lastWindowMs: 0, infoStepDeg: 10 },
            { id: "A5", name: "возврат в центр +5→0→−5→0", kind: "return",
              enY: true, enP: false,
              waypoints: [{ t: 0, y: 5 }, { t: 2500, y: 0 },
                          { t: 5000, y: -5 }, { t: 7500, y: 0 }],
              durationMs: 10000, holdStartMs: -1, holdEndMs: -1,
              lastWindowMs: ACC_LAST_MS, settleFromMs: 7500, infoStepDeg: 5 }
        ];

        var rows = [], beforePass = 0, afterPass = 0, i, b, a, theory;
        for (i = 0; i < specs.length; i++) {
            theory = accTheory(cfg, specs[i].infoStepDeg).T_min;
            b = accRun(c, ACC_UNITY, specs[i], theory);
            a = accRun(c, afterGains, specs[i], theory);
            if (b.verdict === "PASS") { beforePass++; }
            if (a.verdict === "PASS") { afterPass++; }
            rows.push({
                id: specs[i].id,
                name: specs[i].name,
                kind: specs[i].kind,
                criteria: specs[i].kind === "step"
                    ? "err<=0.6deg, over<=1deg, flips<=2, TV<=80"
                    : (specs[i].kind === "hold"
                        ? "hold<=0.6deg, drift<=0.1deg/s over 2s"
                        : "err<=0.6deg, 0 cmd flips in last 1s"),
                before: b,
                after: a
            });
        }
        return {
            test: "ACCEPTANCE",
            name: "Приёмочные тесты ДО / ПОСЛЕ автотюна",
            criteria: {
                finalErrorDeg: ACC_ERR_DEG,
                overshootDeg: ACC_OVER_DEG,
                cmdFlip: ACC_FLIP_LIMIT,
                tvDegS: ACC_TV_LIMIT,
                holdDeviationDeg: ACC_HOLD_DEV_DEG,
                holdDriftDegS: ACC_DRIFT_LIMIT,
                holdWindowMs: ACC_HOLD_MS,
                returnLastWindowMs: ACC_LAST_MS,
                timeIsInformational: true
            },
            gains: { before: ACC_UNITY, after: afterGains },
            cases: rows,
            summary: {
                before: beforePass,
                after: afterPass,
                total: rows.length,
                line: "ДО " + beforePass + "/" + rows.length +
                      " PASS → ПОСЛЕ " + afterPass + "/" + rows.length + " PASS"
            }
        };
    }

    function accTheory(cfg, dist) {
        var q = {}, key;
        for (key in (cfg || {})) {
            if (Object.prototype.hasOwnProperty.call(cfg, key)) { q[key] = cfg[key]; }
        }
        q.stepDeg = dist;
        return theoreticalMin(q);
    }

    return {
        run: run,
        compare: compare,
        theoreticalMin: theoreticalMin,
        boundCheck: boundCheck,
        runAutotune: runAutotune,
        runAutotuneCheck: runAutotuneCheck,
        acceptanceSuite: acceptanceSuite,
        defaults: DEFAULTS,
        platforms: PLATFORMS,
        modelProvenance: MODEL_PROVENANCE,
        inServiceModel: IN_SERVICE_MODEL,
        selftest: "JSON.stringify({run:GoenSim.run({}).samples.length," +
                  "compare:GoenSim.compare({}).length," +
                  "autotune:GoenSim.runAutotune({}).autotune.steps.length," +
                  "check:GoenSim.runAutotuneCheck({}).verdict," +
                  "acceptance:GoenSim.acceptanceSuite({}).summary.line," +
                  "bound:GoenSim.boundCheck({}).verdict})"
    };
})();
