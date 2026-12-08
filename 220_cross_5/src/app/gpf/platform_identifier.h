#ifndef PLATFORM_IDENTIFIER_H
#define PLATFORM_IDENTIFIER_H

// ═══════════════════════════════════════════════════════════════════════════
//  In-service platform identification (P0..P3).
//
//  This is a REAL service module, not a one-off log parser.  It excites the
//  platform through the already existing TrackerAdapter::stepWithError() /
//  ITrackerSpeedSink path (never direct UART), observes the wire commands and
//  motor angles, and writes platform_model.json + PlatformModel.* config keys.
//
//  HARD RULE: no excitation before SET_LIMITS.  Limits are installed from a
//  verified baseline, and restored on every exit path (RAII LimitGuard).
//  Hardware-limit episodes (angle_frozen_under_command / command_reset_to_zero)
//  are NOT speed saturation and never certify vmax.
//
//  Qt-free on purpose: host unit tests drive the real class with a stub sink.
// ═══════════════════════════════════════════════════════════════════════════

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Native STATUS motion estimate produced by the daemon's PlatformIdSink
// (agent B). Forward-declared ONLY: this header stays Qt-free and the concrete
// type belongs to GyroPlatformHandler.h. platform_identifier.cpp includes that
// header to consume the real estimator, not a re-implementation of it.
struct PlatformMotionEstimate;

// One config field with honest provenance (read API for tests / autotune).
struct ModelFieldCfg
{
    double      value = 0.0;
    bool        valid = false;
    bool        measured = false;
    bool        fitted = true;
    int         n = 0;
    std::string reason, source;
};

// Config mirror (PlatformModel.* keys in config.ini).  Kept Qt-free so both
// SettingsManager and host tests use exactly the same POD.
struct PlatformModelCfg
{
    bool   valid = false;          // PlatformModel.Valid — auto-cycle gate
    double dtMs = 20.0, quantDeg = 0.00067;
    double delayMs = 100.0, tauMs = 60.0, resHz = 4.0, zeta = 0.3;
    double biasYaw = 0.627131, biasPitch = -0.307684;
    double crossCoupling = 0.0, dir = 1.0, vmaxDegS = 30.0;
    double statusPollMs = 16.0, statusReplyMs = 16.0;
    double accelDegS2 = 200.0, slewDegS = 30.0;
    // Per-field provenance (measured=false ⇒ fitted default, not a board value).
    bool   dtMeasured = false, quantMeasured = false, delayMeasured = false;
    bool   tauMeasured = false, resMeasured = false, zetaMeasured = false;
    bool   biasYawMeasured = false, biasPitchMeasured = false;
    bool   crossMeasured = false, dirMeasured = false, vmaxMeasured = false;
    int    delayN = 0, tauN = 0, resN = 0, biasN = 0, dirN = 0, vmaxN = 0;
    std::string reason, source, generatedUtc;

    // Per-field provenance, used by readPlatformModel()/loadPlatformModel().
    ModelFieldCfg dt, quant, delay, tau, res, zetaF;
    ModelFieldCfg biasYawF, biasPitchF, cross, dirF, vmax, accel, slew;
};

class PlatformIdentifier
{
public:
    // ── One measured/fitted field, provenance compatible with MODEL_PROVENANCE
    //    from sim_core.js and with model_round2.json from identify.py. ──────
    struct Field
    {
        double      value = 0.0;
        bool        hasValue = false;   // false ⇒ JSON value=null
        bool        valid = false;
        bool        measured = false;
        bool        fitted = true;
        int         n = 0;
        std::string unit;
        std::string field;              // identify.py field name (may be empty)
        std::string reason;
        std::string source;
        // Honest reporting: every estimator publishes HOW it was obtained and
        // how repeatable it was.  These do NOT influence validity thresholds.
        std::string method;
        double      spread = 0.0;       // half-IQR of the independent estimates
        double      confidence = 0.0;   // 0..1, estimator-specific
        int         repeatCount = 0;    // independent estimates (may differ from n)

        // JSON disclaimer for the THIRD honest state "observed but NOT
        // certified": a REAL observation (measured=true, fitted=false) that is
        // nevertheless not certified as a model constant (valid=false) — e.g.
        // vmaxLowerBound, an attained speed with no plateau. `certified=false`
        // makes json() emit "certified":false so a consumer can tell this state
        // apart from a broken valid/measured/fitted triple. The two ordinary
        // states (certified measurement / fitted default) keep the default true
        // and carry no extra key: their honesty is already encoded by the flag
        // triple. No flag is ever silently rewritten to satisfy a consumer.
        bool        certified = true;

        void set(double v, bool ok, int count, const std::string &why,
                 const std::string &src = "in-service platform identification")
        {
            value = v; hasValue = true; valid = ok; measured = ok;
            fitted = !ok; n = count; reason = why; source = src;
        }
        void fit(double v, const std::string &why, const std::string &src =
                 "fitted default (not a board measurement)")
        {
            value = v; hasValue = true; valid = false; measured = false;
            fitted = true; n = 0; reason = why; source = src;
        }
    };

    struct Result
    {
        // Primary keys = MODEL_PROVENANCE names.
        Field dtMs, quantDeg, delayMs, tauMs, resHz, zeta;
        Field biasYaw, biasPitch, crossCoupling, dir, vmaxDegS;
        /* These two C++ member names are legacy API aliases kept so existing
           consumers still compile. Their PUBLISHED v3 JSON field names are
           statusGapInternalMs / statusReplyProxyMs: the in-service ring measures
           internal marker gaps and "first angle change after STATUS" (reply +
           mechanical lag), NOT the R26-authoritative UART TX interval / reply.
           They must never be compared with (or substituted for) R26
           statusPollMs / statusReplyMs. */
        Field statusPollMs, statusReplyMs, accelDegS2, slewDegS;
        // Additional honest estimators (do NOT replace the older fields):
        // quantDegAlt   — SECOND estimator of the same in-service observable:
        //                 median of the small-nonzero |delta angle| cluster on
        //                 the float32 STATUS ring during P0-P3 excitation. It is
        //                 a STATUS-frame angle increment, NOT an encoder quantum
        //                 and NOT a second measurement of R26 angleQuantDeg.
        // driftYaw/Pitch— robust (median increment + Theil-Sen) slope over the
        //                 zero-command P0 window; bias* = -drift* is the wire
        //                 command that actually compensates the measured drift.
        // vmaxLowerBound— attained speed when no clean plateau was reached.
        Field quantDegAlt, driftYawDegS, driftPitchDegS, vmaxLowerBound;
        // accelDegS2 / slewDegS / aReal are measured by the native STATUS ring
        // estimator (PlatformIdSink::motionEstimate, agent B), NOT fitted here.
        Field aReal;
        // Vertical (pitch / TPV) mechanical stops. These are ADDITIONAL honest
        // observations: only a REAL angle plateau under a still-held safe pitch
        // command near the configured ±90° envelope sets measured=true. The
        // ±90° configuration is a near-limit gate, NEVER a published value.
        // They are deliberately NOT part of the mandatory `certifiable` set:
        // an unmeasured stop must not certify the model, and a measured stop
        // alone must not certify it either.
        Field pitchStopPosDeg, pitchStopNegDeg;
        bool  valid = false;         // all certifiable fields valid
        // Legacy mirror of aReal.valid. It is no longer hard-coded false: the
        // low-frequency STATUS estimate needs no 100 Hz RX gate.
        bool  aRealCertified = false;
        bool  historical = false;
        std::string reason;
        std::string source;
        std::string generatedUtc;
    };

    // Limits observed before the first movement and restored in finally.
    struct LimitSnapshot
    {
        float outLimYaw = 20.0f, outLimPitch = 20.0f;
        float iLimYaw = 1.0f, iLimPitch = 1.0f;
        float slewLimit = 10.0f;
        float maxSpeed = 20.0f, maxAccel = 200.0f, maxJerk = 2000.0f;
        int   stepMs = 20;
        bool  useDtPid = false, useVelocityFF = false;
        // vmax already measured by the parallel limits agent (config-only).
        // When valid, P3 does NOT re-excite saturation.
        double externalVmaxDegS = 0.0;
        bool  externalVmaxValid = false;
        bool  valid = false;         // false ⇒ cannot identify
    };

    // Everything the service must do for the module; the host test supplies
    // a deterministic sink (no UART, no board, no Qt event loop).
    struct Sink
    {
        // Internal STATUS marker timings from the daemon's own signals
        // (NO UART trace, NO qInfo). The identifier only reads the summary.
        // Member names are legacy: pollMs is published as statusGapInternalMs
        // (gap between internal RX markers, NOT a UART TX interval) and replyMs
        // as statusReplyProxyMs (first angle change after STATUS = reply +
        // mechanical lag, NOT a clean reply latency).
        struct StatusTiming
        {
            double      pollMs = 0.0, replyMs = 0.0;
            double      pollSpreadMs = 0.0, replySpreadMs = 0.0;
            int         pollN = 0, replyN = 0;
            std::string method;
        };

        virtual ~Sink() = default;
        virtual bool canExcite() const = 0;   // STAB on, no AUTOTUNE/TRACK/SETPOS
        virtual std::int64_t nowMs() const = 0;
        virtual bool rxTelemetry100Hz() const = 0; // a_real certification gate
        virtual void limits(LimitSnapshot &out) const = 0;
        virtual void applyLimits(const LimitSnapshot &safe) = 0;
        virtual void restoreLimits(const LimitSnapshot &baseline) = 0;
        // resetControl=true ⇒ adapter->resetControlState() before the step,
        // giving a crisp command edge through stepWithError() FF input.
        virtual void issueSpeed(float yawDegS, float pitchDegS, bool resetControl) = 0;
        virtual void zeroSpeed() = 0;
        virtual void log(const char *severity, const std::string &message) = 0;

        // ── Real platform readiness (STATUS frames, NOT the local STAB flag) ─
        // Raw STATUS/MODE code with its host timestamp. Code 126 (0x7E) means
        // the platform is still leaving transition: BUSY, never "ready".
        virtual bool gspStatusMode(std::uint8_t &mode, std::int64_t &tMs) const
        { (void)mode; (void)tMs; return false; }
        // True only after >=3 consecutive STATUS frames report Stabilization (0xC1).
        virtual bool gspStabilizationConfirmed() const { return false; }
        // Fresh [GSP] angle raw: rawZ -> yaw, rawX -> internal pitch (-rawX).
        virtual bool telemetryAngle(float &yawDeg, float &pitchDeg,
                                    std::int64_t &tMs) const
        { (void)yawDeg; (void)pitchDeg; (void)tMs; return false; }
        // Default: daemon has no internal STATUS timing markers → the fields
        // stay fitted.  No marker ring parsing, no revived GOEN_TRACE_PATH.
        virtual bool statusTiming(StatusTiming &out) const
        { (void)out; return false; }
        // Native STATUS motion estimate (62 Hz angle ring + real command marks)
        // from agent B's PlatformIdSink. Default: unavailable, so accel/slew/
        // aReal stay fitted — never substituted with a plausible-looking value.
        // Defined in platform_identifier.cpp (the DTO is complete there).
        virtual PlatformMotionEstimate motionEstimate(int axis) const;
        // Absolute motor zero (0,0) prerequisite: every profile measurement
        // starts from the same physical point. Default unavailable ⇒ the
        // identifier aborts with "motor_zero_unavailable" instead of
        // measuring from an arbitrary angle.
        // Default = already at (0,0): host-free/stub sinks and legacy tests
        // that have no motor-position concept pass the repeated HOME_ZERO
        // barrier and resume the pending measurement phase immediately.
        // The production PlatformIdSink overrides both and requires a real
        // STATUS-confirmed hold at absolute zero before every measurement
        // phase (BUSY→P0→P1→P2→P3).
        virtual bool goToMotorZero() { return true; }
        virtual bool motorZeroReached() { return true; }
        virtual std::string motorZeroFailureReason() const { return {}; }
        // True while the sink is ACTIVELY driving a compensated SETPOS to
        // (0,0), not merely waiting for STATUS frames. Default false keeps
        // host-test stubs and legacy sinks unchanged. The identifier never
        // aborts early because of this: the 15 s HOME_ZERO timeout is the
        // only failure boundary.
        virtual bool motorZeroDriveActive() const { return false; }
        // Host-test cadence knob only: 0 ⇒ the service default (kStepTicks).
        // Production sinks never override it; a short 0.5 s step is valid as
        // soon as the angle stream is native (62 Hz), not log-throttled.
        virtual int excitationStepTicks() const { return 0; }
    };

    enum class Phase {
        Idle, BUSY, HOME_ZERO, SETTLE, SET_LIMITS, P0_IDLE, P1_STEPS, P2_SINGLE_AXIS,
        P3_VMAX, RESTORE_LIMITS, SAVE, DONE, ABORTED
    };

    struct Excitation
    {
        Phase phase = Phase::Idle;
        bool  issue = false;
        bool  resetControl = false;
        float yawDegS = 0.0f, pitchDegS = 0.0f;
    };

    struct Event
    {
        std::int64_t tMs = 0;
        int   tick = 0;
        int   samples = 0;
        char  reason[48] = {};
        double cmdDegS = 0.0;
        double angleDeg = 0.0;        // alias of angleFromSink (legacy field)
        double angleFromSink = 0.0;   // cached STATUS angle passed to observe()
        double angleFromTelemetry = 0.0; // fresh [GSP] angle raw (Z->yaw)
        bool   telemetryValid = false;
    };

    PlatformIdentifier(Sink *sink, std::string workDir);
    ~PlatformIdentifier();

    // Pure, deterministic tau fit for ONE step-response window.  Exposed for
    // the host stand so a synthetic step with a known tau can be replayed
    // without a board, a UART, or the full excitation cycle.
    // speed[i] is deg/s; [first, first+count) is the post-delay window.
    // The x axis of the log-slope regression is SECONDS (identify.py), so the
    // returned tau is converted to MILLISECONDS: tauMs = -1000.0 / slope.
    // Gates kept identical to identify.py::estimate_tau: >=8 points,
    // |v_inf - v0| >= 2 deg/s, R^2 >= 0.60, negative log-slope.
    struct TauWindowFit
    {
        double tauMs = 0.0;      // milliseconds, never seconds
        double vInfDegS = 0.0;   // fitted plateau (not the window's last samples)
        double v0DegS = 0.0;
        double r2 = 0.0;
        bool   ok = false;
    };
    static TauWindowFit fitTauWindow(const std::vector<double> &speed,
                                     int first, int count, double dtMs, double sign);

    // Robust slow-trend estimator for the zero-command P0 window.  A plain LS
    // angle regression is NOT usable in service: a handful of stale STATUS
    // frames / quantization steps destroy R^2 while the physical drift stays
    // perfectly measurable.  The estimator therefore uses INDEPENDENT windows
    // of >=1 s: a median of >=1 s angle increments plus a Theil-Sen median of
    // pairwise slopes, with a separate MAD noise estimate.  Certification
    // needs >=10 windows and a half-IQR spread below 50 % of the median slope.
    // No threshold is relaxed; this is a different, outlier-resistant
    // estimator of the same observable.
    struct TrendEstimate
    {
        double slopePerS = 0.0;         // median window slope, deg/s
        double incrementPerS = 0.0;     // median >=1 s increment, deg/s
        double noisePerS = 0.0;         // MAD of tick increments, deg/s
        double spread = 0.0;            // half-IQR across independent windows
        int    windows = 0;
        bool   ok = false;
        std::string detail;
    };
    // Defaults mirror kDriftWindowStepMs / kDriftIncrementMs /
    // kDriftMinWindows / kDriftMaxSpreadFraction (ten 1 s windows in 10 s).
    static TrendEstimate estimateRobustTrend(
        const std::vector<std::pair<std::int64_t, double>> &samples,
        double windowMs = 1000.0, double incrementMs = 1000.0,
        int minWindows = 10, double maxSpreadFraction = 0.5);
    // Direction of the next excitation front, chosen from the CURRENT angle
    // so that >=kCorridorDeg of free room remains on both axes.  axis: 0=yaw,
    // 1=internal pitch.  sign is the preferred (nominal) direction.
    struct StepDirection
    {
        double sign = 1.0;
        bool   skip = false;         // no safe direction ⇒ never issue a command
        double remainingDeg = 0.0;   // room in the chosen direction
    };
    static StepDirection chooseStepDirection(double yawDeg, double pitchDeg,
                                             int axis, double preferredSign);
    // True ⇒ the measurement must be rejected, not published.
    static bool tauBelowPhysicalFloor(double tauMs, double dtMs, double delayMs);
    // Applies the rejection to a Field: valid=false, measured=false, honest
    // reason, warning in the sink.  Returns true when rejected.
    static bool applyPhysicalFloorGuard(Field &field, Sink *sink,
                                        double tauMs, double dtMs, double delayMs);

    // Public API requested by the architecture contract.
    bool start(const LimitSnapshot &baseline, double yawAngle, double pitchAngle);
    void stop(const std::string &reason);
    bool isRunning() const { return m_running; }
    int  progress() const;              // 0..100, deterministic by tick count
    const Result &result() const { return m_result; }
    Phase phase() const { return m_phase; }
    bool exciteArmed() const { return m_armed; } // true only after SET_LIMITS
    const Event *events(int &count) const { count = m_eventCount; return m_events; }
    // Diagnostic counters for the issued-front authority (host tests / journal).
    int  issuedFrontCount() const { return m_frontCount; }
    int  skippedStepCount() const { return m_skippedSteps; }
    double medianTelemetryIntervalMs() const { return m_telMedianMs; }

    // Called once per control tick BEFORE issuing the command.
    bool tick(Excitation &out);
    // Called once per control tick AFTER the command reached the sink, with
    // the REAL wire command (m_lastCmd*) and REAL motor angles.
    void observe(std::int64_t tMs, float cmdYaw, float cmdPitch,
                 float yawAngle, float pitchAngle);
    // Native marker collection ([PATH]/[PLANT]/[METRIC]/[ID]) in a ring buffer.
    void noteMarker(const char *text);

    std::string json() const;
    bool writeJson(const std::string &path) const;  // platform_model.json

    // Thresholds — copied from identify.py, NEVER softened to obtain PASS.
    static constexpr double kDtMinMs      = 1.0;
    static constexpr double kDtMaxMs      = 100.0;
    static constexpr double kEdgeDcmdMin  = 5.0;    // |Δcmd| > 5 °/s
    static constexpr double kEdgeCmdMin   = 8.0;    // |cmd| >= 8 °/s
    // An issued front is isolated when this many consecutive CONTROL ticks on
    // that axis carried a zero setpoint BEFORE it. This is recorded from the
    // command we really issued, not reconstructed from a possibly stale wire
    // copy in observe(); it replaces the fragile wire-Δcmd test only when the
    // front itself is confirmed on the wire with the matching sign.
    static constexpr int    kEdgeQuietTicks = 3;
    static constexpr int    kDelayMinEdges= 6;
    static constexpr double kTauMinR2     = 0.60;
    static constexpr int    kTauMinPoints = 8;
    static constexpr int    kResMinCrossings = 3;
    static constexpr int    kResMinPeaks  = 2;
    static constexpr double kBiasRateMax  = 0.01;   // °/s
    static constexpr double kBiasCmdMax   = 3.0;
    static constexpr int    kBiasMinSamples = 10;
    static constexpr int    kBiasMinGroups = 3;
    static constexpr int    kDirMinEdges  = 6;
    static constexpr int    kQuantMinHits = 3;
    static constexpr double kQuantMinFrac = 0.80;
    static constexpr double kQuantBinUdeg = 10.0;
    static constexpr double kPrintResUdeg = 100.0;
    // New estimators.  These are ADDITIONAL gates; none of the thresholds
    // above is relaxed to make a field pass.
    static constexpr int    kTauMinIndependent = 3;   // distinct fronts
    // Physical plausibility: a platform that needed >=50 ms just to START
    // moving cannot settle with a time constant below two control samples.
    // This is a REJECTION gate, never a substitution of a "nice" value.
    static constexpr double kTauFloorDtFactor = 2.0;
    static constexpr double kTauFloorDelayMinMs = 50.0;
    static constexpr double kTauGridMaxMs = 1000.0;   // plateau-fit search bound
    static constexpr double kTauGridRatio = 1.02;     // geometric search step
    static constexpr int    kCrossMinIndependent = 3; // distinct P2 steps
    static constexpr double kQuantRatioWarn = 2.0;   // warn on method mismatch
    static constexpr double kQuantNoiseFloorDeg = 1e-5; // float32 print noise
    static constexpr int    kStatusMinPolls = 10;     // same as identify.py replies
    static constexpr int    kStatusMinReplies = 10;
    static constexpr double kStatusMaxGapMs = 2000.0;
    // Robust drift: the 10.4 s zero-command P0 window (kP0Ticks=520 @20 ms)
    // is split into NON-OVERLAPPING 1 s windows (>=1 s median increments
    // inside each). The SAMPLE FILTER is bounded by the 10 s drift budget;
    // the extra 400 ms of P0 puts the filter's lower edge safely INSIDE P0,
    // so the oldest kept frame still starts a full ten-window chain. Ten such
    // windows are still required; a spread >=50 % of the median means "not
    // repeatable" and stays uncertified. These are ADDITIONAL gates, never a
    // relaxation of the kBiasRateMax=0.01 deg/s Hold-window threshold.
    static constexpr int    kDriftWindowMs = 10000;   // filter span: <=10 s by contract
    static constexpr int    kDriftWindowStepMs = 1000;
    static constexpr int    kDriftIncrementMs = 1000;
    static constexpr int    kDriftMinWindows = 10;
    static constexpr double kDriftMaxSpreadFraction = 0.50;
    static constexpr int    kDriftMinWindowSamples = 20; // >=1 s @20 ms
    // Legacy LS constants kept for consumers; the LS estimator is NOT used to
    // certify drift any more (R^2=0.039 on the board run was a valid rejection,
    // not a reason to substitute a fitted value).
    static constexpr int    kDriftMinSamples = 750;
    static constexpr double kDriftMinR2 = 0.50;

    // Safe excitation envelope and hardware-limit detectors.
    static constexpr double kSafeOutLim    = 15.0;  // °/s, ≤ adapter outLim
    static constexpr double kSafeSlew      = 20.0;  // °/s
    static constexpr double kSafeVmax      = 16.0;  // °/s (no hardware saturation)
    static constexpr double kSafeAccel     = 100.0; // °/s²
    static constexpr double kSafeJerk      = 1000.0;// °/s³
    static constexpr double kCorridorDeg   = 40.0;
    static constexpr double kCorridorMargin = 0.80; // abort at 80% of corridor
    static constexpr double kFreezeDeg     = 0.01;  // 0.00067° quantum + margin
    static constexpr int    kFreezeTicks   = 5;
    // Adaptive freeze window: STATUS/[GSP] angle frames can arrive only once
    // per second.  A streak of unchanged VALUES is not evidence of a frozen
    // plant unless it spans >=2 observed frame intervals (capped at 3 s).
    static constexpr int    kFreezeMinFrames = 3;
    static constexpr int    kTelIntervalRing = 16;
    static constexpr double kFreezeMinWindowMs = 100.0;
    static constexpr double kFreezeMaxWindowMs = 3000.0;
    // Freeze requires BOTH angle sources; a lone cached angle is insufficient.
    static constexpr double kAngleSourceMismatchDeg = 1.0;
    static constexpr int    kTelemetryMaxAgeMs = 200;
    // Direction choice may use the last [GSP] frame up to 2x the observed
    // availability (median frame interval), but NEVER older than 2 s.
    static constexpr int    kStepTicks = 48;      // 0.96 s at 20 ms (production cadence)
    static constexpr int    kTelemetryMaxFreshMs = 2000;
    // An issued front is matched to the wire command within this window.
    static constexpr int    kFrontWireMatchMs = 100;
    // Lead-in gate: STATUS IRQ delay ~100 мс + τ ~60 мс + 2 такта запаса.
    // До t_front+200 мс угол физически не обязан измениться — замирание
    // НЕ считается. Это тайминг детектора, НЕ измеренное поле модели.
    static constexpr int    kResponseGraceMs = 200;
    // BUSY gate: raw STATUS/MODE 126 = platform still in transition.
    static constexpr std::uint8_t kGspBusyMode = 126;
    static constexpr std::uint8_t kGspStabilizationMode = 0xC1;
    static constexpr int    kBusyLogEveryMs = 500;
    static constexpr int    kBusyTimeoutMs  = 20000;
    // После READY держим уставку 5 с: ГСП ещё «проклевывает» режим, любая
    // команда/сброс в этот момент рождает нераспознанные кадры.
    static constexpr int    kPostStabilizationSettleMs = 5000;
    // Absolute motor-zero prerequisite: SETPOS(0,0) + STATUS-confirmed hold.
    // Возврат с 160°+57° в (0,0) при vmax=20 °/с и jerkScale=0.3 занимает
    // ~12–14 с, плюс 1 с выдержки ≥10 кадров. 15 с истекало ЗА 2 с до
    // подтверждения (бортовой лог 17:56:31 abort → 17:56:36 CONFIRMED).
    // Увеличиваем ТОЛЬКО время; пороги |yaw|≤0.5, |pitch|≤0.5, ≥10 кадров,
    // ≥1000 мс и все критерии модели не меняются.
    static constexpr int    kHomeZeroTimeoutMs = 30000;
    static constexpr double kResetCmdHigh  = 5.0;
    static constexpr double kResetCmdLow   = 0.05;
    static constexpr double kYawMin = -180.0, kYawMax = 180.0;
    // AxisTransform pitch (TPV) envelope from config. These are GATES for the
    // stop scan, never a value published as "measured".
    static constexpr double kPitchMin = -90.0, kPitchMax = 90.0;
    // Pitch-stop scan: a bounded, safe-speed (kP1Speed ≤ kSafeOutLim) sweep
    // inside P2, after the kP2Steps model steps. A stop counts as MEASURED only
    // when the angle stops growing while the command is still held and the
    // angle is within kPitchStopNearBandDeg of the configured limit. All
    // detector gates below are EXISTING freeze/timing gates, not softened and
    // not the 50 % repeatability rule.
    static constexpr double kPitchStopNearBandDeg = 10.0;
    static constexpr int    kPitchStopProbeTicks = 2000;  // 40 s @20 ms, bounded
    static constexpr int    kPitchStopMaxSamples = 16;    // plateau frames/direction
    // SAFE EXCITATION AMPLITUDE (not a measurement, not a model constant):
    // no pitch front — P1/P2, the stop sweep, or P3_VMAX — may drive more than
    // ±60° from the centre established at SET_LIMITS. A board parked at the
    // ±90° mechanical stop cannot be returned to zero by SETPOS; that was the
    // 30 s HOME_ZERO abort. Fresh STATUS is authoritative for this gate.
    static constexpr double kPitchSafeFromCenterDeg = 60.0;
    // Within this many degrees of the configured ±90° stop = hard stop.
    static constexpr double kPitchHardStopBandDeg = 2.0;

private:
    struct Record
    {
        std::int64_t tMs = 0;
        float cmdYaw = 0, cmdPitch = 0;
        float yaw = 0, pitch = 0;
        // Independent [GSP] angle source for the response-sign (dir) estimator.
        float telYaw = 0, telPitch = 0;
        bool  telValid = false;
        Phase phase = Phase::Idle;
        int   step = -1;    // P1/P2/P3 step index, independent of ring position
    };

    // One COMMAND STEP actually issued in P1/P2/P3.  Recorded at the issue
    // point in tick(), never reconstructed later from a possibly stale wire
    // copy.  The sign is the sign that really reached the sink after
    // chooseStepDirection() (it may be flipped versus the nominal pattern).
    struct IssuedFront
    {
        std::int64_t tMs = 0;
        int    tick = 0;
        int    step = -1;      // GLOBALLY unique step id (P1/P2/P3 offset)
        int    id = -1;        // globally unique issued-front id
        int    axis = 0;       // 0=yaw, 1=pitch
        float  cmdDegS = 0.0f;
        int    highTicks = 0;  // commanded high interval, for the tau window
        bool   quietBefore = false; // >=kEdgeQuietTicks issued zero setpoints
    };
    static constexpr int kIssuedFrontRing = 64;

    void finish(bool aborted, const std::string &reason);
    void addEvent(const char *reason, double cmd, double angle,
                  double angleTelemetry = 0.0, bool telemetryValid = false);
    void abort(const char *reason, double cmd, double angle,
               double angleTelemetry = 0.0, bool telemetryValid = false);
    void setPhase(Phase p);
    // Return to absolute motor (0,0) before the NEXT measurement phase.
    // No evaluation/observation is allowed while the barrier is active.
    void requestHomeZero(Phase next);
    // At least 16 high ticks (320 ms): the 12-sample tau window plus delay
    // must fit INSIDE one step, otherwise no exponential response is observed.
    // P3 is different: evaluatePlatformVmax() certifies a plateau only after a
    // >=1 s HELD setpoint, so P3 uses a longer cadence (set in setPhase) and a
    // 50-tick high interval at 20 ms. This is a timing change, never a
    // relaxation of the plateau/corridor gates.
    int  stepHighTicks() const {
        // The stop scan needs a CONTINUING command: hold almost the whole
        // step so an angle plateau is a mechanical stop, not a deliberate
        // zero gap. This is a timing change only; no detection gate relaxes.
        // 5 = 4 rise ticks (kRiseTick in the .cpp) + 1 fall tick.
        if (m_phase == Phase::P2_SINGLE_AXIS && pitchStopProbeTick(m_phaseTick))
            return std::max(1, m_stepTicks - 5);
        if (m_phase == Phase::P3_VMAX) return p3HighTicks();
        return std::min(16, std::max(12, m_stepTicks - 9));
    }
    // Phase-independent P3 window length: finalize() runs after RESTORE_LIMITS,
    // so the P3 hold used by the vmax estimator must not be read from m_phase.
    int  p3HighTicks() const { return std::max(50, m_stepTicks - 10); }
    Excitation excitationForTick();
    // Called at the exact issue point (e.issue=true), per actually issued step.
    void noteIssuedFront(const Excitation &e, int step, std::int64_t tMs);
    const IssuedFront *frontAt(int i) const;
    void finalize();
    void estimateAll();
    void markFitted();
    // Publish the two vertical-stop Fields from the frames actually collected
    // during the P2 stop scan. No plateau ⇒ fitted default with an honest
    // reason; the configured ±90° is never substituted as a measurement.
    void publishPitchStops();
    // True from the first P2 tick that belongs to the bounded stop sweep.
    bool pitchStopProbeTick(int phaseTick) const;
    // Early end of that sweep: both safe directions done, or the plateau
    // budget filled on BOTH sides. kPitchStopProbeTicks stays the hard cap;
    // no plateau/detection gate is relaxed.
    bool pitchStopSweepComplete() const;
    // Choose/turn the safe sweep direction at a step boundary. `pitchDeg` is
    // the FRESH [GSP] internal pitch, not the stale cached sink copy.
    void planPitchStopDirection(double pitchDeg);
    // One fresh telemetry frame of the stop scan: accumulate a plateau streak
    // (both angle sources must stand still while the command is still held).
    void observePitchStop(std::int64_t tMs, float cmdPitch, float pitchAngle,
                          float telPitch, std::int64_t telMs,
                          bool newTelFrame, std::int64_t frontMs);
    // True when FRESH STATUS keeps reporting the configured ±90° hard stop;
    // used during HOME_ZERO to report hardware_limit instead of a bogus 30 s
    // motor_zero_timeout. Never publishes a stop angle as a measurement.
    bool verticalStopDetected(std::int64_t nowMs, double &pitchDeg);
    // Intersection of "±60° from the SET_LIMITS centre" with the absolute
    // ±90° AxisTransform envelope (minus the hard-stop band). A centre near
    // a stop must never reopen room beyond the mechanical limit.
    void pitchSafeLimits(double &loDeg, double &hiDeg) const;
    // Fresh [GSP] angle only: rawZ→yaw, rawX→−pitch (already converted by the
    // Sink).  The cached sink angle can be many degrees stale and is NEVER
    // used to decide the angular corridor.  relaxed=true allows the last frame
    // up to 2x the observed availability (hard cap 2 s) for step direction and
    // response-sign observation; SET_LIMITS/BUSY always use the strict 200 ms.
    bool freshTelemetryAngle(double &yawDeg, double &pitchDeg,
                             bool relaxed = false,
                             std::int64_t *frameMs = nullptr) const;
    double telemetryFreshLimitMs() const;
    int  sampleCount() const { return m_sampleCount; }
    const Record *sampleAt(int i) const;   // oldest → newest

    Sink      *m_sink;
    std::string m_workDir;
    bool       m_running = false;
    bool       m_armed = false;
    bool       m_aborted = false;
    std::string m_abortReason;
    Phase      m_phase = Phase::Idle;
    LimitSnapshot m_baseline, m_safe;
    double     m_centerYaw = 0.0, m_centerPitch = 0.0;
    double     m_corridorYaw = 0.0, m_corridorPitch = 0.0;
    int        m_direction = 1;
    int        m_tick = 0, m_phaseTick = 0, m_p1Step = 0, m_p2Step = 0, m_p3Step = 0;
    int        m_stepTicks = kStepTicks;  // 48 by default; 25 ⇒ 0.5 s steps in tests
    int        m_lastStep = -1;   // step index of the currently issued command
    std::int64_t m_t0Ms = 0;
    Result     m_result;

    // The bounded pitch-stop sweep adds up to kPitchStopProbeTicks samples;
    // keep the whole cycle (including the 10.4 s P0 drift window) in the ring.
    Record     m_samples[8192];
    int        m_sampleCount = 0, m_sampleHead = 0, m_dropped = 0;
    // Issued-front ring (authority for tau/dir/delay edge detection).
    IssuedFront m_fronts[kIssuedFrontRing];
    int        m_frontCount = 0, m_frontHead = 0;
    int        m_frontId = 0;             // monotonic, never reused in a cycle
    int        m_prevFrontStep = -1;
    float      m_prevFrontCmd[2] = {0.0f, 0.0f};
    int        m_issuedQuietTicks[2] = {0, 0}; // issued zero-setpoint streak
    int        m_skippedSteps = 0;
    // Fixed marker ring: no allocation in the control loop.
    char       m_markers[64][160];
    int        m_markerCount = 0, m_markerHead = 0;
    Event      m_events[32];
    int        m_eventCount = 0;

    // BUSY/SETTLE gate state (no excitation until the board confirms and settles).
    std::int64_t m_busyStartMs = 0, m_busyLastLogMs = 0;
    std::int64_t m_settleStartMs = 0;
    std::int64_t m_homeZeroStartMs = 0;
    bool         m_homeZeroIssued = false;
    // Repeated barrier: round 0 is the pre-BUSY zero; later rounds return to
    // zero between measurement phases and resume at m_resumePhase.
    int          m_homeZeroRound = 0;
    Phase        m_resumePhase = Phase::Idle;

    // Hardware-limit detector state: both angle sources are counted separately.
    int        m_frozenYaw = 0, m_frozenPitch = 0;
    int        m_frozenTelYaw = 0, m_frozenTelPitch = 0;
    bool       m_mismatchYawReported = false, m_mismatchPitchReported = false;
    float      m_prevYaw = 0.0f, m_prevPitch = 0.0f;
    float      m_prevTelYaw = 0.0f, m_prevTelPitch = 0.0f;
    // Lead-in gate: фронт уставки → 200 мс тишины, только потом freeze-счётчик.
    float      m_prevExpectedYaw = 0.0f, m_prevExpectedPitch = 0.0f;
    std::int64_t m_frontYawMs = 0, m_frontPitchMs = 0;
    // Freeze needs DISTINCT telemetry frames, not repeated cached values.
    std::int64_t m_lastTelFrameMs = 0, m_noTelWarnMs = 0;
    std::int64_t m_freezeFirstTelMs[2] = {0, 0};
    double     m_telIntervals[kTelIntervalRing] = {};
    int        m_telIntervalCount = 0, m_telIntervalHead = 0;
    double     m_telMedianMs = 0.0;    // observed [GSP] availability (median)
    int        m_relaxedLoggedPhase = -1; // one explicit label per phase
    float      m_prevWireYaw = 0.0f, m_prevWirePitch = 0.0f;
    bool       m_prevWireValid = false;
    bool       m_hardwareLimit = false;
    bool       m_p1Historical = false;
    float      m_expectedYaw = 0.0f, m_expectedPitch = 0.0f;

    // Pitch-stop scan state (only inside P2, after the kP2Steps model steps).
    bool       m_pitchStopScanStarted = false;
    bool       m_pitchStopDirDone[2] = {false, false}; // index 0=+90, 1=-90
    int        m_pitchStopDir = 0;        // +1 / -1 commanded sweep direction
    int        m_pitchStopFrames = 0;     // consecutive unchanged plateau frames
    std::int64_t m_pitchStopFirstMs = 0;  // first frame of the current streak
    double     m_pitchStopSamples[2][kPitchStopMaxSamples] = {};
    int        m_pitchStopSampleCount[2] = {0, 0};
    bool       m_pitchStopProbeActive = false; // a sweep command is currently held
    std::int64_t m_verticalStopFirstMs = 0;    // first fresh frame at the hard stop

    // RAII guard: guarantees restoration of baseline limits and zero speed
    // on success, STOP, exception, or destruction while running.
    struct LimitGuard
    {
        Sink *sink = nullptr;
        LimitSnapshot baseline;
        bool active = false;
        ~LimitGuard()
        {
            if (active && sink) {
                try { sink->restoreLimits(baseline); sink->zeroSpeed(); }
                catch (...) { /* destructor must never throw */ }
            }
        }
    } m_guard;
};

#endif // PLATFORM_IDENTIFIER_H
