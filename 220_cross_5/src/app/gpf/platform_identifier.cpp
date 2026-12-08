#include "platform_identifier.h"

// Agent B's REAL estimators: the native 62 Hz STATUS motion estimate and the
// vmax-plateau decision. Included here (not re-implemented) so the identifier
// publishes exactly the numbers the daemon's PlatformIdSink measured. The
// Sink stays Qt-free; only this translation unit depends on the Qt handler.
#include "GyroPlatformHandler.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <ctime>
#include <sstream>
#include <utility>
#include <vector>

namespace {

double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return (n % 2) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

double quantile(std::vector<double> v, double q)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const double pos = std::max(0.0, std::min(1.0, q)) * (v.size() - 1);
    const size_t lo = static_cast<size_t>(std::floor(pos));
    const size_t hi = static_cast<size_t>(std::ceil(pos));
    return v[lo] + (v[hi] - v[lo]) * (pos - lo);
}

// Half-IQR: robust spread of INDEPENDENT estimates (not of raw samples).
double halfIqr(const std::vector<double> &v)
{
    if (v.size() < 2) return 0.0;
    return 0.5 * (quantile(v, 0.75) - quantile(v, 0.25));
}

struct LinReg { double slope = 0.0, r2 = 0.0, rms = 0.0; bool ok = false; };

LinReg linreg(const std::vector<std::pair<double,double>> &p)
{
    LinReg out;
    if (p.size() < 3) return out;
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (const auto &q : p) {
        sx += q.first; sy += q.second;
        sxx += q.first * q.first;
        sxy += q.first * q.second;
        syy += q.second * q.second;
    }
    const double n = static_cast<double>(p.size());
    const double den = n * sxx - sx * sx;
    if (!(std::fabs(den) > 1e-12)) return out;
    out.slope = (n * sxy - sx * sy) / den;
    const double intercept = (sy - out.slope * sx) / n;
    double ssRes = 0, ssTot = 0;
    const double meanY = sy / n;
    for (const auto &q : p) {
        const double fitted = intercept + out.slope * q.first;
        ssRes += (q.second - fitted) * (q.second - fitted);
        ssTot += (q.second - meanY) * (q.second - meanY);
    }
    out.r2 = ssTot > 1e-12 ? 1.0 - ssRes / ssTot : 0.0;
    out.rms = std::sqrt(ssRes / n);
    out.ok = true;
    return out;
}

std::vector<double> movingAverage(const std::vector<double> &v, int half)
{
    std::vector<double> out(v.size(), 0.0);
    for (size_t i = 0; i < v.size(); ++i) {
        const int a = static_cast<int>(i) - half;
        const int b = static_cast<int>(i) + half;
        double sum = 0; int n = 0;
        for (int k = a; k <= b; ++k) {
            if (k < 0 || k >= static_cast<int>(v.size())) continue;
            sum += v[k]; ++n;
        }
        out[i] = n ? sum / n : v[i];
    }
    return out;
}

std::string jsonString(const std::string &s)
{
    std::string out = "\"";
    for (char c : s) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"':  out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        default: out += c;
        }
    }
    return out + "\"";
}

std::string fieldJson(const PlatformIdentifier::Field &f)
{
    std::ostringstream os;
    os << "{\"value\":" << (f.hasValue && std::isfinite(f.value)
                              ? std::to_string(f.value) : std::string("null"))
       << ",\"unit\":" << jsonString(f.unit)
       << ",\"field\":" << jsonString(f.field)
       << ",\"valid\":" << (f.valid ? "true" : "false")
       << ",\"measured\":" << (f.measured ? "true" : "false")
       << ",\"fitted\":" << (f.fitted ? "true" : "false")
       << ",\"n\":" << f.n
       << ",\"reason\":" << jsonString(f.reason)
       << ",\"source\":" << jsonString(f.source)
       // Only the explicitly disclosed "observed but NOT certified" third
       // state (vmaxLowerBound) carries this key. Ordinary fields are fully
       // described by valid/measured/fitted; no flag is rewritten here.
       << (f.certified ? std::string() : std::string(",\"certified\":false"))
       << "}";
    return os.str();
}

std::string qualityJson(const PlatformIdentifier::Field &f)
{
    std::ostringstream os;
    os << "{\"repeatCount\":" << f.repeatCount
       << ",\"spread\":" << (std::isfinite(f.spread) ? std::to_string(f.spread)
                                                    : std::string("null"))
       << ",\"method\":" << jsonString(f.method)
       << ",\"confidence\":" << (std::isfinite(f.confidence)
                                 ? std::to_string(f.confidence) : std::string("null"))
       << "}";
    return os.str();
}

// Legacy quality-key alias for the two renamed STATUS metrics. It explicitly
// names the canonical field so no reader can mistake the old key for a R26
// statusPollMs/statusReplyMs measurement.
std::string qualityAliasJson(const PlatformIdentifier::Field &f, const char *canonical)
{
    std::string out = qualityJson(f);
    out.pop_back(); // drop '}'
    out += ",\"aliasOf\":" + jsonString(canonical) + "}";
    return out;
}

// 10.4 s @20 ms. The drift filter span is exactly 10 s; the extra 400 ms of
// P0 keeps the lower filter edge inside P0, so ten independent non-overlapping
// 1 s windows still fit. No drift/spread/R²/validity threshold is relaxed.
constexpr int kP0Ticks  = 520;
constexpr int kRiseTick = 4;
constexpr int kFallTick = 20;
// cadence ONLY: 10 P1 fronts and 6 single-axis P2 steps still give >=6
// isolated edges (delay/dir) and >=3 independent fronts/steps (tau/cross).
// No threshold, R^2 floor, repeatability rule or validity gate is softened.
constexpr int kP1Steps = 10;
constexpr int kP2Steps = 6;
// Девять уставок: плато 8 °/с даёт ПЯТЬ последовательных плоских окон
// (8..12 °/с) — ровно порог evaluatePlatformVmax() (minWindows=5).
constexpr int kP3Steps = 9;
constexpr double kP1Speed = 10.0;
// vmax-лестница НЕ выходит за безопасный потолок outLim=15 °/с:
// измеряем плато, а не упираемся в аппаратный/контурный лимит.
// Несколько уставок подряд дают несколько шансов поймать плато.
constexpr double kVmaxLadder[kP3Steps] =
    {4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0};
constexpr double kPi = 3.14159265358979323846;

// ── Honest naming of the IN-SERVICE observable ─────────────────────────────
// `quantDeg` / `quantDegAlt` measure the |delta angle| BETWEEN CONSECUTIVE
// 20 ms CONTROL TICKS on the float32 STATUS ring during the P0-P3 excitation
// sweep. They are availability-jitter limited and drift between runs
// (0.000732 -> 0.001404 -> 0.001373 deg; alt cluster up to 0.003418 deg).
// This is a DIFFERENT observable from R26 `angleQuantDeg=0.00067`, which is
// the quantum of the 6-significant-digit TEXTUAL angle representation in the
// raw journald [PATH] trace (stable 0.000671..0.000680). The in-service field
// is therefore published as `angleStatusIncrementDeg`, by the same precedent
// as statusGapInternalMs / statusReplyProxyMs: NEVER cross-compared with, and
// never substituted for, the R26 encoder quantum.
const char *const kStatusIncrementField = "angleStatusIncrementDeg";
const char *const kStatusIncrementMethod =
    "histogram80: smallest repeatable |delta angle| between consecutive 20 ms control ticks on float32 STATUS ring during P0-P3 excitation sweep; availability-jitter limited, NOT encoder quantum";
const char *const kStatusIncrementReason =
    "smallest repeatable |delta angle| between consecutive 20 ms control ticks on float32 STATUS ring during P0-P3 excitation sweep; availability-jitter limited, NOT encoder quantum";
const char *const kStatusIncrementAltMethod =
    "median small nonzero |delta angle| (5th-percentile anchor): STATUS-frame angle increment during P0-P3 excitation; NOT encoder quantum";

} // namespace

// ═══════════════════════════════════════════════════════════════════════════
PlatformIdentifier::PlatformIdentifier(Sink *sink, std::string workDir)
    : m_sink(sink), m_workDir(std::move(workDir))
{
    m_guard.sink = sink;
    markFitted();
}

PlatformIdentifier::~PlatformIdentifier()
{
    if (m_running) finish(true, "destructor while active");
}

void PlatformIdentifier::markFitted()
{
    // Every unmeasurable field is EXPLICITLY fitted, never silently substituted.
    m_result = Result{};
    m_result.source = "in-service platform identification";
    m_result.aRealCertified = m_result.aReal.valid;
    m_result.dtMs.unit = "ms"; m_result.dtMs.field = "dtS";
    m_result.dtMs.fit(20.0, "no regular control-sample cadence");
    m_result.quantDeg.unit = "deg"; m_result.quantDeg.field = kStatusIncrementField;
    m_result.quantDeg.fit(0.00067, "angle STATUS increment histogram unavailable");
    m_result.quantDeg.method = kStatusIncrementMethod;
    m_result.delayMs.unit = "ms"; m_result.delayMs.field = "delayTicks";
    m_result.delayMs.fit(100.0, "fewer than 6 isolated |cmd|>=8 edges");
    m_result.tauMs.unit = "ms"; m_result.tauMs.field = "rateTauS";
    m_result.tauMs.fit(60.0, "no speed-response fit with R^2>=0.60");
    m_result.tauMs.method = "median log-slope fits, multiple windows per front";
    m_result.resHz.unit = "Hz"; m_result.resHz.field = "resonanceWn";
    m_result.resHz.fit(4.0, "fewer than 3 zero crossings in a post-step window");
    m_result.zeta.unit = "-"; m_result.zeta.field = "resonanceZeta";
    m_result.zeta.fit(0.3, "no log-decrement fit from resonance peaks");
    m_result.biasYaw.unit = "deg/s"; m_result.biasYaw.field = "biasYawDegS";
    m_result.biasYaw.fit(0.627131, "no measured P0 drift to compensate"
        " (bias = -drift); Hold-window rate<0.01 deg/s threshold kept");
    m_result.biasPitch.unit = "deg/s"; m_result.biasPitch.field = "biasPitchDegS";
    m_result.biasPitch.fit(-0.307684, "no measured P0 drift to compensate"
        " (bias = -drift); Hold-window rate<0.01 deg/s threshold kept");
    m_result.crossCoupling.unit = "-"; m_result.crossCoupling.field = "crossCoupling";
    m_result.crossCoupling.fit(0.0, "no single-axis step experiment completed");
    m_result.crossCoupling.method = "P2 steps: median cross/driven speed ratio, 2 windows/step";
    m_result.dir.unit = "+1/-1"; m_result.dir.field = "dir";
    m_result.dir.fit(1.0, "fewer than 6 response-sign samples");
    m_result.vmaxDegS.unit = "deg/s"; m_result.vmaxDegS.field = "cmdLimitDegS";
    m_result.vmaxDegS.fit(30.0, "no safe speed plateau inside the angular corridor");
    m_result.statusPollMs.unit = "ms";
    m_result.statusPollMs.field = "statusGapInternalMs";  // NOT the R26 TX interval
    m_result.statusPollMs.fit(16.0, "no internal STATUS marker gaps; fitted fallback equals R26-authoritative statusPollMs=16 ms (TX interval), not an in-service measurement");
    m_result.statusReplyMs.unit = "ms";
    m_result.statusReplyMs.field = "statusReplyProxyMs";   // reply + mechanical lag
    m_result.statusReplyMs.fit(16.0, "no internal STATUS markers; fitted fallback equals R26-authoritative statusReplyMs=16 ms, not a proxy measurement");
    m_result.quantDegAlt.unit = "deg"; m_result.quantDegAlt.field = kStatusIncrementField;
    m_result.quantDegAlt.fit(0.00067, "no cluster of small nonzero STATUS angle differences");
    m_result.quantDegAlt.method = kStatusIncrementAltMethod;
    m_result.driftYawDegS.unit = "deg/s"; m_result.driftYawDegS.field = "driftYawDegS";
    m_result.driftYawDegS.fit(0.0, "no repeatable >=1 s increment/Theil-Sen windows"
        " in the 10 s zero-command P0 drift filter window");
    m_result.driftPitchDegS.unit = "deg/s"; m_result.driftPitchDegS.field = "driftPitchDegS";
    m_result.driftPitchDegS.fit(0.0, "no repeatable >=1 s increment/Theil-Sen windows"
        " in the 10 s zero-command P0 drift filter window");
    m_result.vmaxLowerBound.unit = "deg/s"; m_result.vmaxLowerBound.field = "vmaxLowerBound";
    m_result.vmaxLowerBound.hasValue = false;
    m_result.vmaxLowerBound.value = 0.0;
    m_result.vmaxLowerBound.valid = false;
    m_result.vmaxLowerBound.measured = false;
    m_result.vmaxLowerBound.fitted = true;
    m_result.vmaxLowerBound.certified = false; // observed-but-uncertified state
    m_result.vmaxLowerBound.n = 0;
    m_result.vmaxLowerBound.reason = "no attained speed inside the safe corridor";
    m_result.vmaxLowerBound.source = "fitted default (not a board measurement)";
    m_result.accelDegS2.unit = "deg/s^2"; m_result.accelDegS2.field = "";
    m_result.accelDegS2.fit(200.0, "theoretical limit; not measured on the board");
    m_result.slewDegS.unit = "deg/s"; m_result.slewDegS.field = "";
    m_result.slewDegS.fit(30.0, "host drive slew limit; no board field exists");
    m_result.aReal.unit = "deg/s^2"; m_result.aReal.field = "";
    // Fitted UNTIL the native STATUS estimator supplies a real value in
    // finalize(). There is deliberately no 100 Hz RX gate: a_real is the
    // low-frequency component recovered from the 62 Hz STATUS angle ring.
    m_result.aReal.hasValue = false; m_result.aReal.value = 0.0;
    m_result.aReal.valid = false; m_result.aReal.measured = false;
    m_result.aReal.fitted = true; m_result.aReal.n = 0;
    m_result.aReal.reason = "no native STATUS motion estimate from the sink";
    m_result.aReal.source = "fitted default (not a board measurement)";
    // Vertical stops: honest "not observed" state. The ±90° AxisTransform
    // configuration is a scan gate, NEVER a measured/fitted substitute value.
    m_result.pitchStopPosDeg.unit = "deg";
    m_result.pitchStopPosDeg.field = "pitchStopPosDeg";
    m_result.pitchStopPosDeg.hasValue = false;
    m_result.pitchStopPosDeg.value = 0.0;
    m_result.pitchStopPosDeg.valid = false;
    m_result.pitchStopPosDeg.measured = false;
    m_result.pitchStopPosDeg.fitted = true;
    m_result.pitchStopPosDeg.n = 0;
    m_result.pitchStopPosDeg.reason =
        "no angle plateau under a continuing safe pitch front near the +90 deg configured stop";
    m_result.pitchStopPosDeg.source = "fitted default (no measured pitch stop)";
    m_result.pitchStopPosDeg.method =
        "median of [GSP] pitch angles while a safe command was held at the stop";
    m_result.pitchStopNegDeg.unit = "deg";
    m_result.pitchStopNegDeg.field = "pitchStopNegDeg";
    m_result.pitchStopNegDeg.hasValue = false;
    m_result.pitchStopNegDeg.value = 0.0;
    m_result.pitchStopNegDeg.valid = false;
    m_result.pitchStopNegDeg.measured = false;
    m_result.pitchStopNegDeg.fitted = true;
    m_result.pitchStopNegDeg.n = 0;
    m_result.pitchStopNegDeg.reason =
        "no angle plateau under a continuing safe pitch front near the -90 deg configured stop";
    m_result.pitchStopNegDeg.source = "fitted default (no measured pitch stop)";
    m_result.pitchStopNegDeg.method =
        "median of [GSP] pitch angles while a safe command was held at the stop";
}

PlatformMotionEstimate PlatformIdentifier::Sink::motionEstimate(int axis) const
{
    (void)axis;
    PlatformMotionEstimate unavailable;
    unavailable.reason = "sink has no native STATUS motion estimator;"
                         " accel/slew/aReal stay fitted";
    return unavailable;
}

bool PlatformIdentifier::start(const LimitSnapshot &baseline,
                                double yawAngle, double pitchAngle)
{
    if (m_running) return false;  // idempotent: never run two cycles
    if (m_sink == nullptr || !m_sink->canExcite()) return false;
    if (!baseline.valid) {
        if (m_sink) m_sink->log("warning",
            "[PLATFORM_ID] START rejected: no verified limit baseline");
        return false;
    }
    m_running = true;
    m_aborted = false;
    m_abortReason.clear();
    m_armed = false;
    m_hardwareLimit = false;
    m_p1Historical = false;
    m_baseline = baseline;
    m_safe = baseline;
    m_centerYaw = yawAngle;
    m_centerPitch = pitchAngle;
    m_tick = 0; m_phaseTick = 0;
    m_stepTicks = kStepTicks;
    m_p1Step = m_p2Step = m_p3Step = 0;
    m_frontCount = 0; m_frontHead = 0; m_frontId = 0; m_prevFrontStep = -1;
    m_prevFrontCmd[0] = m_prevFrontCmd[1] = 0.0f;
    m_issuedQuietTicks[0] = m_issuedQuietTicks[1] = 0;
    m_skippedSteps = 0;
    m_sampleCount = 0; m_sampleHead = 0; m_dropped = 0;
    m_markerCount = 0; m_markerHead = 0;
    m_eventCount = 0;
    m_frozenYaw = m_frozenPitch = 0;
    m_frozenTelYaw = m_frozenTelPitch = 0;
    m_lastTelFrameMs = m_noTelWarnMs = 0;
    m_freezeFirstTelMs[0] = m_freezeFirstTelMs[1] = 0;
    for (double &v : m_telIntervals) v = 0.0;
    m_telIntervalCount = m_telIntervalHead = 0;
    m_telMedianMs = 0.0;
    m_relaxedLoggedPhase = -1;
    m_mismatchYawReported = m_mismatchPitchReported = false;
    m_prevExpectedYaw = m_prevExpectedPitch = 0.0f;
    m_frontYawMs = m_frontPitchMs = 0;
    m_prevWireValid = false;
    m_pitchStopScanStarted = false;
    m_pitchStopDirDone[0] = m_pitchStopDirDone[1] = false;
    m_pitchStopDir = 0;
    m_pitchStopFrames = 0;
    m_pitchStopFirstMs = 0;
    m_pitchStopSampleCount[0] = m_pitchStopSampleCount[1] = 0;
    for (auto &row : m_pitchStopSamples)
        for (double &v : row) v = 0.0;
    m_pitchStopProbeActive = false;
    m_verticalStopFirstMs = 0;
    m_guard.active = false;
    m_guard.baseline = baseline;
    markFitted();
    m_busyStartMs = m_sink ? m_sink->nowMs() : 0;
    m_busyLastLogMs = 0;
    // "Changed position" ⇒ go to absolute motor (0,0) FIRST. This is barrier
    // round 0; every later measurement phase is preceded by the same barrier.
    m_homeZeroStartMs = m_busyStartMs;
    m_homeZeroIssued = false;
    m_homeZeroRound = 0;
    m_resumePhase = Phase::Idle;
    {
        float ty = static_cast<float>(yawAngle), tp = static_cast<float>(pitchAngle);
        std::int64_t tMs = 0;
        if (m_sink && m_sink->telemetryAngle(ty, tp, tMs) && tMs > 0) {
            m_prevTelYaw = ty; m_prevTelPitch = tp;
        } else {
            m_prevTelYaw = static_cast<float>(yawAngle);
            m_prevTelPitch = static_cast<float>(pitchAngle);
        }
    }
    // HOME_ZERO first: SETPOS(0,0) is issued on the very next tick, before any
    // mode/stabilization gate and before any measurement.
    setPhase(Phase::HOME_ZERO);
    if (m_sink) {
        m_sink->log("info", "[PLATFORM_ID] HOME_ZERO: cycle start — returning"
                            " to motor (0,0) before BUSY");
    }
    return true;
}

void PlatformIdentifier::stop(const std::string &reason)
{
    if (!m_running) return;
    finish(true, reason);
}

void PlatformIdentifier::setPhase(Phase p)
{
    m_phase = p;
    m_phaseTick = 0;
    m_relaxedLoggedPhase = -1;
    if (p != Phase::P2_SINGLE_AXIS) m_pitchStopProbeActive = false;
    if (p == Phase::HOME_ZERO) m_verticalStopFirstMs = 0;
    if (m_sink) {
        const char *name = "IDLE";
        switch (p) {
        case Phase::BUSY:          name = "BUSY"; break;
        case Phase::HOME_ZERO:     name = "HOME_ZERO"; break;
        case Phase::SETTLE:        name = "SETTLE"; break;
        case Phase::SET_LIMITS:    name = "SET_LIMITS"; break;
        case Phase::P0_IDLE:       name = "P0_IDLE"; break;
        case Phase::P1_STEPS:      name = "P1_STEPS"; break;
        case Phase::P2_SINGLE_AXIS:name = "P2_SINGLE_AXIS"; break;
        case Phase::P3_VMAX:       name = "P3_VMAX"; break;
        case Phase::RESTORE_LIMITS:name = "RESTORE_LIMITS"; break;
        case Phase::SAVE:          name = "SAVE"; break;
        case Phase::DONE:          name = "DONE"; break;
        case Phase::ABORTED:       name = "ABORTED"; break;
        default: break;
        }
        if (p == Phase::P1_STEPS) {
            // No stretching for slow telemetry: the native angle stream is
            // ~62 Hz; 0.5 s steps are enough. Only a host test may shorten it.
            m_stepTicks = kStepTicks;
            if (m_sink) {
                const int hint = m_sink->excitationStepTicks();
                if (hint >= 16 && hint <= 200) m_stepTicks = hint;
            }
            if (m_sink) m_sink->log("info", std::string("[ID] excitation cadence:") +
                " stepTicks=" + std::to_string(m_stepTicks) +
                " highTicks=" + std::to_string(stepHighTicks()) +
                " (native [GSP] angle stream, not the 1 Hz debug log)");
        }
        if (p == Phase::P3_VMAX) {
            // vmax is certified only from a >=1 s HELD setpoint. A 0.96 s
            // production step (or a 0.5 s host step) cannot satisfy that
            // criterion, so P3 alone uses a >=1.12 s cadence. This changes
            // timing only: p3HighTicks() still returns the >=50-tick (1 s)
            // held setpoint and evaluatePlatformVmax() gates are untouched.
            m_stepTicks = std::max(m_stepTicks, 56);
            m_sink->log("info", std::string("[ID] P3 cadence for vmax plateau:") +
                " stepTicks=" + std::to_string(m_stepTicks) +
                " highTicks=" + std::to_string(stepHighTicks()) +
                " (>=1 s held setpoint, evaluatePlatformVmax gate unchanged)");
        }
        std::string marker = std::string("[ID] phase=") + name
                           + " tick=" + std::to_string(m_tick);
        noteMarker(marker.c_str());
        m_sink->log("info", marker);
    }
}

void PlatformIdentifier::requestHomeZero(Phase next)
{
    // Barrier before the next measurement phase: remember where to resume,
    // then issue SETPOS(0,0) once from the HOME_ZERO tick handler.
    m_resumePhase = next;
    m_homeZeroIssued = false;
    m_homeZeroStartMs = m_sink ? m_sink->nowMs() : 0;
    const char *name = "IDLE";
    switch (next) {
    case Phase::P0_IDLE:        name = "P0_IDLE"; break;
    case Phase::P1_STEPS:       name = "P1_STEPS"; break;
    case Phase::P2_SINGLE_AXIS: name = "P2_SINGLE_AXIS"; break;
    case Phase::P3_VMAX:        name = "P3_VMAX"; break;
    case Phase::RESTORE_LIMITS: name = "RESTORE_LIMITS"; break;
    default: break;
    }
    if (m_sink) {
        m_sink->log("info", std::string("[PLATFORM_ID] HOME_ZERO: return to"
                                       " motor (0,0) before ") + name);
    }
    setPhase(Phase::HOME_ZERO);
}

void PlatformIdentifier::addEvent(const char *reason, double cmd, double angle,
                                  double angleTelemetry, bool telemetryValid)
{
    if (m_eventCount >= static_cast<int>(sizeof(m_events) / sizeof(m_events[0]))) return;
    Event &e = m_events[m_eventCount++];
    e.tMs = m_sink ? m_sink->nowMs() : 0;
    e.tick = m_tick;
    e.samples = m_sampleCount;
    std::snprintf(e.reason, sizeof(e.reason), "%s", reason);
    e.cmdDegS = cmd;
    e.angleDeg = angle;
    e.angleFromSink = angle;
    e.angleFromTelemetry = telemetryValid ? angleTelemetry : 0.0;
    e.telemetryValid = telemetryValid;
    if (m_sink) {
        std::string msg = std::string("[ID] EVENT ") + reason
            + " t=" + std::to_string(e.tMs) + " tick=" + std::to_string(m_tick)
            + " cmd=" + std::to_string(cmd)
            + " angle_from_sink=" + std::to_string(angle)
            + " angle_from_telemetry=" + (telemetryValid
                ? std::to_string(angleTelemetry) : std::string("null"));
        m_sink->log("warning", msg);
        noteMarker(msg.c_str());
    }
}

void PlatformIdentifier::abort(const char *reason, double cmd, double angle,
                               double angleTelemetry, bool telemetryValid)
{
    if (m_aborted) return;
    m_aborted = true;
    m_hardwareLimit = true;
    m_abortReason = reason;
    addEvent(reason, cmd, angle, angleTelemetry, telemetryValid);
    if (m_sink) m_sink->log("warning",
        std::string("[PLATFORM_ID] ABORT: ") + reason);
}

bool PlatformIdentifier::pitchStopProbeTick(int phaseTick) const
{
    // The bounded sweep starts only after the P2 model steps; the ordinary
    // model estimators never see these extra steps (they loop over
    // kP2Steps only).
    return m_phase == Phase::P2_SINGLE_AXIS &&
           phaseTick >= kP2Steps * m_stepTicks;
}

bool PlatformIdentifier::pitchStopSweepComplete() const
{
    // Early exit of the bounded sweep; kPitchStopProbeTicks (2000 ticks =
    // 40 s) REMAINS the upper ceiling, never the target duration.
    if (!m_pitchStopScanStarted) return false;  // never cut before it starts
    const bool bothDone = m_pitchStopDirDone[0] && m_pitchStopDirDone[1];
    const int c0 = m_pitchStopSampleCount[0];
    const int c1 = m_pitchStopSampleCount[1];
    // A full 16-frame plateau on ONE side must never suppress the opposite
    // direction: the sample-budget exit needs BOTH sides to have contributed
    // at least kFreezeMinFrames real plateau frames first. All detector gates
    // (3 frames/100 ms, +-60 deg safe envelope, hardware_limit) are untouched.
    const bool budgetReached = (c0 + c1 >= kPitchStopMaxSamples) &&
                               c0 >= kFreezeMinFrames && c1 >= kFreezeMinFrames;
    return bothDone || budgetReached;
}

void PlatformIdentifier::planPitchStopDirection(double pitchDeg)
{
    // Turn/choose only at a step boundary so each sweep is one clean front.
    // A direction is "done" when a real plateau was collected there, or when
    // the commanded sweep reached the configured ±90° envelope with no plateau
    // (inconclusive — the configured value is NOT published as measured).
    if (m_pitchStopDir != 0) {
        const int cur = m_pitchStopDir > 0 ? 0 : 1;
        // Stop the sweep at the SAFE ±60° amplitude, never at the ±90° hard
        // stop: a platform parked on the mechanical stop cannot be returned
        // to motor zero by SETPOS (30 s HOME_ZERO abort on the board).
        double safeLo = 0.0, safeHi = 0.0;
        pitchSafeLimits(safeLo, safeHi);
        const bool atSafeEdge = pitchDeg >= safeHi || pitchDeg <= safeLo;
        if (m_pitchStopSampleCount[cur] >= kFreezeMinFrames || atSafeEdge)
            m_pitchStopDirDone[cur] = true;
    }
    if (!m_pitchStopScanStarted && !m_pitchStopDirDone[0] && !m_pitchStopDirDone[1]) {
        // FIRST sweep only: prefer the side that has room; near an existing
        // limit choose the opposite direction. Once started, keep sweeping in
        // that direction — the ±40° MODEL corridor must NOT turn a stop scan
        // away from the configured ±90° envelope.
        const auto d = chooseStepDirection(0.0, pitchDeg, 1,
                                           pitchDeg >= 0.0 ? 1.0 : -1.0);
        m_pitchStopDir = d.skip ? 0 : static_cast<int>(d.sign);
    } else if (!m_pitchStopDirDone[0]) {
        m_pitchStopDir = 1;
    } else if (!m_pitchStopDirDone[1]) {
        m_pitchStopDir = -1;
    } else {
        m_pitchStopDir = 0;   // both sides scanned: stop issuing commands
    }
    m_pitchStopFrames = 0;
    m_pitchStopFirstMs = 0;
    if (m_pitchStopDir != 0) {
        m_pitchStopScanStarted = true;
        if (m_sink) m_sink->log("info", std::string("[ID] PITCH_STOP scan dir=") +
            (m_pitchStopDir > 0 ? "+ (toward +side)" : "- (toward -side)") +
            " pitch=" + std::to_string(pitchDeg) +
            " cmd=" + std::to_string(kP1Speed) + " deg/s" +
            " safeEnvelope=+-" + std::to_string(kPitchSafeFromCenterDeg) + " deg");
    }
}

void PlatformIdentifier::observePitchStop(std::int64_t tMs, float cmdPitch,
                                          float pitchAngle, float telPitch,
                                          std::int64_t telMs, bool newTelFrame,
                                          std::int64_t frontMs)
{
    if (!m_pitchStopProbeActive) {
        m_pitchStopFrames = 0;
        m_pitchStopFirstMs = 0;
        return;
    }
    if (!(std::fabs(cmdPitch) > kResetCmdHigh)) {
        m_pitchStopFrames = 0;
        m_pitchStopFirstMs = 0;
        return;
    }
    if (frontMs > 0 && (tMs - frontMs) < kResponseGraceMs) {
        // Lead-in: the plant is not obliged to move yet. Same grace as the
        // existing freeze detector, never shortened.
        m_pitchStopFrames = 0;
        m_pitchStopFirstMs = 0;
        return;
    }
    if (!newTelFrame) return;   // a repeated cached frame is not a data point
    const int dir = cmdPitch > 0.0f ? 0 : 1;
    const double sign = dir == 0 ? 1.0 : -1.0;
    const double pos = static_cast<double>(telPitch);
    // Only a plateau within the SAFE ±60° sweep envelope (near the configured
    // ±90° side) counts. The ±90° config is a direction gate, NEVER the value
    // written to the Field; the safe envelope keeps the plant off the stop.
    const double fromCenter = pos - m_centerPitch;
    if (!std::isfinite(pos) || fromCenter * sign <= 0.0 ||
        std::fabs(fromCenter) < kPitchSafeFromCenterDeg - kPitchStopNearBandDeg) {
        m_pitchStopFrames = 0;
        m_pitchStopFirstMs = 0;
        return;
    }
    // BOTH angle sources must stand still, as in the existing freeze detector.
    const bool still = std::fabs(telPitch - m_prevTelPitch) <= kFreezeDeg &&
                       std::fabs(pitchAngle - m_prevPitch) <= kFreezeDeg;
    if (!still) {
        m_pitchStopFrames = 0;
        m_pitchStopFirstMs = 0;
        return;
    }
    if (m_pitchStopFrames == 0) m_pitchStopFirstMs = telMs;
    ++m_pitchStopFrames;
    if (m_pitchStopFrames < kFreezeMinFrames ||
        telMs - m_pitchStopFirstMs < static_cast<std::int64_t>(kFreezeMinWindowMs))
        return;
    int &count = m_pitchStopSampleCount[dir];
    if (count < kPitchStopMaxSamples) {
        m_pitchStopSamples[dir][count++] = pos;
        if (count == 1 && m_sink) m_sink->log("info",
            std::string("[ID] PITCH_STOP plateau confirmed dir=") +
            (dir == 0 ? "+ (positive)" : "- (negative)") +
            " angle=" + std::to_string(pos) + " deg frames=" +
            std::to_string(m_pitchStopFrames));
    }
}

void PlatformIdentifier::pitchSafeLimits(double &loDeg, double &hiDeg) const
{
    loDeg = std::max(kPitchMin + kPitchHardStopBandDeg,
                     m_centerPitch - kPitchSafeFromCenterDeg);
    hiDeg = std::min(kPitchMax - kPitchHardStopBandDeg,
                     m_centerPitch + kPitchSafeFromCenterDeg);
}

bool PlatformIdentifier::verticalStopDetected(std::int64_t nowMs, double &pitchDeg)
{
    double yaw = 0.0;
    std::int64_t frameMs = 0;
    // Relaxed freshness: on the board [GSP] frames can arrive ~1 Hz, and a
    // mechanical stop is a persistent physical state, not a fast transient.
    if (!freshTelemetryAngle(yaw, pitchDeg, true, &frameMs) ||
        !std::isfinite(pitchDeg) ||
        std::fabs(pitchDeg) < kPitchMax - kPitchHardStopBandDeg) {
        m_verticalStopFirstMs = 0;
        return false;
    }
    if (m_verticalStopFirstMs <= 0) m_verticalStopFirstMs = frameMs > 0 ? frameMs : nowMs;
    // Require the SAME stop to persist across the existing minimum window;
    // one stale/odd frame never produces a hardware-limit verdict.
    return nowMs - m_verticalStopFirstMs >=
           static_cast<std::int64_t>(kFreezeMinWindowMs);
}

PlatformIdentifier::Excitation PlatformIdentifier::excitationForTick()
{
    Excitation e;
    e.phase = m_phase;
    // SAFE AMPLITUDE GATE — applies to EVERY phase that can command pitch
    // (P1/P2, the P2 stop sweep, and P3_VMAX if a pitch component is ever
    // added). It uses FRESH STATUS only, is not a model measurement, and
    // never relaxes a detection threshold: it only REFUSES a command.
    auto enforceSafePitchAmplitude = [&]() {
        if (!(std::fabs(e.pitchDegS) > kResetCmdHigh)) return;
        double telYaw = 0.0, telPitch = 0.0;
        std::int64_t frameMs = 0;
        if (!freshTelemetryAngle(telYaw, telPitch, true, &frameMs)) {
            e.pitchDegS = 0.0f;   // no fresh STATUS ⇒ never drive pitch blindly
            return;
        }
        double safeLo = 0.0, safeHi = 0.0;
        pitchSafeLimits(safeLo, safeHi);
        const double cmd = static_cast<double>(e.pitchDegS);
        // At the safe edge: refuse to drive further toward ±90. Also refuse
        // any command while already outside the band (stale plant position).
        if ((telPitch >= safeHi && cmd > 0.0) ||
            (telPitch <= safeLo && cmd < 0.0) ||
            telPitch < safeLo - kPitchHardStopBandDeg ||
            telPitch > safeHi + kPitchHardStopBandDeg)
            e.pitchDegS = 0.0f;
    };
    if (m_phase == Phase::P0_IDLE) return e;
    const int k = m_phaseTick;
    if (m_phase == Phase::P1_STEPS || m_phase == Phase::P2_SINGLE_AXIS ||
        m_phase == Phase::P3_VMAX) {
        const int within = k % m_stepTicks;
        const int step = k / m_stepTicks;
        const bool p2 = m_phase == Phase::P2_SINGLE_AXIS;
        int axis = p2 && (step % 2 == 1) ? 1 : 0;   // P2 alternates yaw/pitch
        const int fall = kRiseTick + stepHighTicks();
        // Bounded vertical-stop sweep after the eight model steps. This is a
        // SAFE front (|cmd| = kP1Speed <= kSafeOutLim) on the pitch axis only.
        // It deliberately ignores the ±40° model corridor (we are driving TO
        // the configured ±90° envelope), but keeps every other guard: fresh
        // telemetry, wire limit, reset-to-zero, and the response grace.
        if (p2 && step >= kP2Steps) {
            if (within == kRiseTick) {
                double sy = 0.0, sp = 0.0;
                std::int64_t fms = 0;
                if (!freshTelemetryAngle(sy, sp, true, &fms)) {
                    ++m_skippedSteps;
                    m_sink->log("warning", "[ID] PITCH_STOP scan: no fresh telemetry"
                                " for direction — no command issued");
                    return e;
                }
                planPitchStopDirection(sp);
            }
            e.issue = (m_pitchStopDir != 0);
            e.resetControl = (within == 0 || within == kRiseTick);
            if (e.issue && within >= kRiseTick && within < fall)
                e.pitchDegS = static_cast<float>(m_pitchStopDir) *
                              static_cast<float>(kP1Speed);
            enforceSafePitchAmplitude();
            return e;
        }
        float speed = 0.0f;
        if (within >= kRiseTick && within < fall) {
            if (m_phase == Phase::P1_STEPS) {
                speed = (step % 2 == 0 ? 1.0f : -1.0f) * static_cast<float>(kP1Speed);
            } else if (p2) {
                speed = ((step / 2) % 2 == 0 ? 1.0f : -1.0f) * static_cast<float>(kP1Speed);
            } else {
                speed = static_cast<float>(kVmaxLadder[std::min(step, kP3Steps - 1)]);
            }
            // The nominal sign is only a PREFERENCE.  The current angle comes
            // from [GSP] telemetry; a step that would drive into a ±limit is
            // flipped (or skipped) BEFORE any command reaches the board.
            // Availability can be ~1 Hz: the LAST frame is accepted up to
            // 2x the observed median interval (hard cap 2 s), otherwise every
            // single step is skipped and no fronts exist at all.  SET_LIMITS
            // still uses the strict 200 ms gate — relaxation is step-only.
            double telYaw = 0.0, telPitch = 0.0;
            std::int64_t telFrameMs = 0;
            if (!freshTelemetryAngle(telYaw, telPitch, true, &telFrameMs)) {
                if (within == kRiseTick) {
                    ++m_skippedSteps;
                    m_sink->log("warning", "[ID] SKIP step: no telemetry within " +
                        std::to_string(telemetryFreshLimitMs()) +
                        " ms for direction, phase=" +
                        std::to_string(static_cast<int>(m_phase)) +
                        " step=" + std::to_string(step));
                }
                return e;   // e.issue stays false: no command, no fake freeze
            }
            if (within == kRiseTick && telFrameMs > 0 &&
                static_cast<double>(m_sink->nowMs() - telFrameMs) > kTelemetryMaxAgeMs &&
                m_relaxedLoggedPhase != static_cast<int>(m_phase)) {
                m_relaxedLoggedPhase = static_cast<int>(m_phase);
                m_sink->log("warning", "[ID] telemetry freshness RELAXED for"
                    " direction: age=" + std::to_string(m_sink->nowMs() - telFrameMs) +
                    " ms limit=" + std::to_string(telemetryFreshLimitMs()) +
                    " ms (2x median availability=" + std::to_string(m_telMedianMs) +
                    " ms, hard cap 2000 ms); strict 200 ms gate kept in SET_LIMITS");
            }
            const double preferred = speed > 0 ? 1.0 : -1.0;
            const auto dir = chooseStepDirection(telYaw, telPitch, axis, preferred);
            if (dir.skip) {
                if (within == kRiseTick) {
                    ++m_skippedSteps;
                    m_sink->log("warning", "[ID] SKIP step: insufficient corridor"
                        " phase=" + std::to_string(static_cast<int>(m_phase)) +
                        " step=" + std::to_string(step) + " axis=" + std::to_string(axis) +
                        " remaining=" + std::to_string(dir.remainingDeg));
                }
                return e;
            }
            speed = static_cast<float>(std::copysign(std::fabs(static_cast<double>(speed)),
                                                     dir.sign));
        }
        e.issue = true;
        e.resetControl = (within == 0 || within == kRiseTick || within == fall);
        if (p2 && axis == 1) e.pitchDegS = speed; else e.yawDegS = speed;
    }
    enforceSafePitchAmplitude();
    return e;
}

PlatformIdentifier::StepDirection PlatformIdentifier::chooseStepDirection(
    double yawDeg, double pitchDeg, int axis, double preferredSign)
{
    StepDirection out;
    double pos = axis == 0 ? yawDeg : pitchDeg;
    const double lo = axis == 0 ? kYawMin : kPitchMin;
    const double hi = axis == 0 ? kYawMax : kPitchMax;
    // [GSP] rawZ может прийти вне диапазона ±180 — сворачиваем в знаковый круг
    // [-180;180] вместо ошибки. Полный круг — 360°, не 714°.
    if (axis == 0 && std::isfinite(pos)) {
        while (pos > hi) pos -= 360.0;
        while (pos < lo) pos += 360.0;
    }
    if (!std::isfinite(pos) || pos < lo || pos > hi ||
        preferredSign == 0.0) {
        out.skip = true;
        return out;
    }
    const double preferred = preferredSign > 0 ? 1.0 : -1.0;
    auto room = [pos, lo, hi](double dir) {
        return dir > 0 ? hi - pos : pos - lo;
    };
    const double roomPreferred = room(preferred);
    if (roomPreferred >= kCorridorDeg) {
        out.sign = preferred;
        out.remainingDeg = roomPreferred;
        return out;
    }
    // Preferred direction would hit the limit: flip the STEP, not the limits.
    const double opposite = -preferred;
    const double roomOpposite = room(opposite);
    if (roomOpposite >= kCorridorDeg) {
        out.sign = opposite;
        out.remainingDeg = roomOpposite;
        return out;
    }
    out.skip = true;
    out.sign = preferred;
    out.remainingDeg = std::max(0.0, std::max(roomPreferred, roomOpposite));
    return out;
}

double PlatformIdentifier::telemetryFreshLimitMs() const
{
    // Strict by default.  Only a genuinely slow [GSP] source (availability
    // measured from distinct frame timestamps) relaxes the direction/response
    // gate to 2 intervals — never beyond two seconds.
    double limit = static_cast<double>(kTelemetryMaxAgeMs);
    if (m_telMedianMs > 0.0)
        limit = std::max(limit, 2.0 * m_telMedianMs);
    return std::min(limit, static_cast<double>(kTelemetryMaxFreshMs));
}

bool PlatformIdentifier::freshTelemetryAngle(double &yawDeg, double &pitchDeg,
                                              bool relaxed, std::int64_t *frameMs) const
{
    yawDeg = pitchDeg = 0.0;
    if (frameMs) *frameMs = 0;
    if (!m_sink) return false;
    float ty = 0.0f, tp = 0.0f;
    std::int64_t tMs = 0;
    if (!m_sink->telemetryAngle(ty, tp, tMs) || tMs <= 0) return false;
    const double limit = relaxed ? telemetryFreshLimitMs()
                                 : static_cast<double>(kTelemetryMaxAgeMs);
    if (std::fabs(static_cast<double>(m_sink->nowMs() - tMs)) > limit)
        return false;
    yawDeg = ty;    // rawZ
    pitchDeg = tp;  // −rawX, already converted by the Sink
    if (frameMs) *frameMs = tMs;
    return true;
}

const PlatformIdentifier::IssuedFront *PlatformIdentifier::frontAt(int i) const
{
    if (i < 0 || i >= m_frontCount) return nullptr;
    const int start = (m_frontHead - m_frontCount + kIssuedFrontRing) % kIssuedFrontRing;
    return &m_fronts[(start + i) % kIssuedFrontRing];
}

// The front is recorded HERE — at the tick where the command is really handed
// to the sink — not later in observe().  A skipped step therefore never
// produces a front, and a flipped sign is stored exactly as it was issued.
void PlatformIdentifier::noteIssuedFront(const Excitation &e, int step,
                                          std::int64_t tMs)
{
    if (step < 0) return;
    bool recorded = false;
    for (int axis = 0; axis < 2; ++axis) {
        const float cmd = axis == 0 ? e.yawDegS : e.pitchDegS;
        if (!(std::fabs(cmd) > kResetCmdHigh)) continue;
        // One front per ISSUED STEP, even when a sign flip leaves Δcmd==0
        // between two neighbouring steps; a command that actually returned to
        // zero in between is a new, independent front as well.
        const bool newStep = step != m_prevFrontStep;
        const bool reedge = std::fabs(m_prevFrontCmd[axis]) <= kResetCmdHigh;
        if (!newStep && !reedge) continue;
        IssuedFront f;
        f.tMs = tMs;
        f.tick = m_tick;
        // P1/P2/P3 step indices restart at zero.  Offsetting them makes every
        // front carry a UNIQUE step id inside one cycle, so "3 independent
        // fronts" can never be three fits of the same physical step.
        f.step = step + (m_phase == Phase::P2_SINGLE_AXIS ? 100 :
                         m_phase == Phase::P3_VMAX ? 200 : 0);
        f.id = ++m_frontId;
        f.axis = axis;
        f.cmdDegS = cmd;
        f.highTicks = stepHighTicks();
        // Quiet is proven by the setpoints WE issued, not by a wire copy that
        // may be stale / overwritten before observe() sees it.
        f.quietBefore = m_issuedQuietTicks[axis] >= kEdgeQuietTicks;
        m_fronts[m_frontHead] = f;
        m_frontHead = (m_frontHead + 1) % kIssuedFrontRing;
        if (m_frontCount < kIssuedFrontRing) ++m_frontCount;
        m_prevFrontCmd[axis] = cmd;
        if (axis == 0) m_frontYawMs = tMs; else m_frontPitchMs = tMs;
        const std::string front = "[ID] FRONT id=" + std::to_string(f.id) +
            " step=" + std::to_string(f.step) + " axis=" + std::to_string(axis) +
            " cmd=" + std::to_string(cmd) + " t=" + std::to_string(tMs) +
            " highTicks=" + std::to_string(f.highTicks) +
            " quietBefore=" + (f.quietBefore ? "issued" : "wire-only");
        noteMarker(front.c_str());
        if (m_sink) m_sink->log("info", front);
        recorded = true;
    }
    if (recorded) m_prevFrontStep = step;
}

bool PlatformIdentifier::tick(Excitation &out)
{
    out = Excitation{};
    if (!m_running || m_sink == nullptr) return m_running;

    if (m_aborted) { finish(true, m_abortReason); return m_running; }

    switch (m_phase) {
    case Phase::BUSY: {
        // No excitation is issued in BUSY. Readiness comes from the GSP STATUS
        // stream: raw mode != 126 and a stable Stabilization (0xC1) streak.
        const std::int64_t now = m_sink->nowMs();
        std::uint8_t mode = 0;
        std::int64_t modeMs = 0;
        const bool haveMode = m_sink->gspStatusMode(mode, modeMs) && modeMs > 0 &&
                              std::fabs(static_cast<double>(now - modeMs)) <= kTelemetryMaxAgeMs;
        float telYaw = 0.0f, telPitch = 0.0f;
        std::int64_t telMs = 0;
        const bool haveAngle = m_sink->telemetryAngle(telYaw, telPitch, telMs) &&
                               telMs > 0 &&
                               std::fabs(static_cast<double>(now - telMs)) <= kTelemetryMaxAgeMs;
        const bool confirmed = haveMode && haveAngle &&
                               mode != kGspBusyMode &&
                               mode == kGspStabilizationMode &&
                               m_sink->gspStabilizationConfirmed();
        ++m_tick;
        if (confirmed) {
            m_sink->log("info", "[PLATFORM_ID] READY: platform mode=Stabilization(0xC1)"
                                " confirmed by STATUS");
            // The first barrier already parked the platform at (0,0); after
            // READY we only hold the setpoint before the first measurement.
            m_settleStartMs = now;
            setPhase(Phase::SETTLE);
            m_sink->log("info", "[PLATFORM_ID] SETTLE: holding setpoint for " +
                                std::to_string(kPostStabilizationSettleMs) +
                                " ms at motor zero before SET_LIMITS");
            return m_running;
        }
        if (now - m_busyLastLogMs >= kBusyLogEveryMs) {
            m_busyLastLogMs = now;
            std::string msg = "[PLATFORM_ID] BUSY: ";
            if (!haveMode)
                msg += "no fresh STATUS/MODE, waiting platform to leave transition";
            else if (mode == kGspBusyMode)
                msg += "mode=126, waiting platform to leave transition";
            else
                msg += "mode=" + std::to_string(static_cast<int>(mode)) +
                       ", waiting stabilization confirmation";
            msg += " (no excitation)";
            m_sink->log("warning", msg);
        }
        ++m_phaseTick;
        if (now - m_busyStartMs >= kBusyTimeoutMs) {
            abort(haveMode && mode == kGspBusyMode
                  ? "platform_not_ready: mode=126 timeout"
                  : "platform_not_ready: timeout",
                  0.0, m_centerYaw);
            finish(true, m_abortReason);
        }
        return m_running;
    }
    case Phase::HOME_ZERO: {
        // Issue SETPOS(0,0) exactly once; then wait for a STATUS-confirmed
        // hold at absolute zero. No measurement/evaluation before this gate.
        ++m_tick; ++m_phaseTick;
        const std::int64_t now = m_sink->nowMs();
        if (!m_homeZeroIssued) {
            if (!m_sink->goToMotorZero()) {
                const std::string reason = std::string("motor_zero_unavailable: ") +
                                           m_sink->motorZeroFailureReason();
                abort(reason.c_str(), 0.0, m_centerYaw);
                finish(true, m_abortReason);
                return m_running;
            }
            m_homeZeroIssued = true;
            m_sink->log("info", "[PLATFORM_ID] HOME_ZERO: SETPOS(0,0,0.3) issued");
        }
        if (m_sink->motorZeroReached()) {
            // One confirmed zero per barrier: round 0 gates BUSY (the platform
            // is already at (0,0) when stabilization is confirmed); every later
            // round resumes the measurement phase saved by requestHomeZero().
            const bool first = (m_homeZeroRound == 0);
            ++m_homeZeroRound;
            if (first) {
                m_busyStartMs = now;
                m_busyLastLogMs = 0;
                m_sink->log("info", "[PLATFORM_ID] HOME_ZERO: motor position (0,0)"
                                    " confirmed → entering BUSY");
                setPhase(Phase::BUSY);
            } else {
                m_sink->log("info", "[PLATFORM_ID] HOME_ZERO: motor position (0,0)"
                                    " confirmed → resuming measurement phase");
                setPhase(m_resumePhase);
            }
            return m_running;
        }
        // Честный вердикт при механическом упоре: платформа, зажатая у ±90°,
        // не возвращается SETPOS(0,0). Сообщаем hardware_limit с реальным
        // углом вместо ложного motor_zero_timeout; valid остаётся false.
        double stopPitch = 0.0;
        if (m_homeZeroIssued && verticalStopDetected(now, stopPitch)) {
            const std::string reason =
                std::string("hardware_limit_vertical_stop: pitch=") +
                std::to_string(stopPitch) +
                " deg at the configured +-90 deg mechanical stop;"
                " SETPOS(0,0) cannot recover — hardware limit, not a zero-command timeout";
            m_sink->log("warning", std::string("[PLATFORM_ID] HOME_ZERO: ") + reason);
            abort(reason.c_str(), 0.0, stopPitch, stopPitch, true);
            finish(true, m_abortReason);
            return m_running;
        }
        // Никакого abort-а, пока идёт активное движение к нулю: единственная
        // граница отказа — kHomeZeroTimeoutMs (30 с от команды SETPOS).
        if (now - m_homeZeroStartMs >= kHomeZeroTimeoutMs) {
            const std::string sinkReason = m_sink->motorZeroFailureReason();
            // Раньше при таймауте причина была пустой (`motor_zero_timeout:`)
            // и было непонятно, что именно не подтвердилось. Причина хендлера
            // (кадры, |yaw|, |pitch|, возраст STATUS) имеет приоритет; если
            // её нет, фиксируем честное описание самого факта.
            const std::string detail = sinkReason.empty()
                ? std::string("fresh STATUS pair with |yaw|<=0.5 and |pitch|<=0.5 "
                              "deg on >=10 frames over >=1000 ms was not latched")
                : sinkReason;
            const std::string reason = "motor_zero_timeout after " +
                                       std::to_string(kHomeZeroTimeoutMs) + " ms: " +
                                       detail +
                                       (m_sink->motorZeroDriveActive()
                                        ? " (compensated zero drive still active)"
                                        : "");
            m_sink->log("warning", std::string("[PLATFORM_ID] HOME_ZERO: ") + reason);
            abort(reason.c_str(), 0.0, m_centerYaw);
            finish(true, m_abortReason);
        }
        return m_running;
    }
    case Phase::SETTLE: {
        // Ни одной команды: уставка/скорость/режим ГСП НЕ трогаем.
        // Keep-alive/дрейф блокируются хендлером, пока isRunning().
        ++m_tick; ++m_phaseTick;
        if (m_sink->nowMs() - m_settleStartMs >= kPostStabilizationSettleMs) {
            m_sink->log("info", "[PLATFORM_ID] SETTLE done: setpoint held,"
                                " proceeding to SET_LIMITS");
            setPhase(Phase::SET_LIMITS);
        }
        return m_running;
    }
    case Phase::SET_LIMITS: {
        // SET_LIMITS — installed BEFORE any movement. No command is issued here.
        if (!m_sink->canExcite()) {
            abort("excitation_gate_closed", 0.0, m_centerYaw);
            break;
        }
        m_safe = m_baseline;
        m_safe.outLimYaw   = std::min(m_baseline.outLimYaw,   static_cast<float>(kSafeOutLim));
        m_safe.outLimPitch = std::min(m_baseline.outLimPitch, static_cast<float>(kSafeOutLim));
        m_safe.slewLimit   = std::min(m_baseline.slewLimit,   static_cast<float>(kSafeSlew));
        m_safe.maxSpeed    = std::min(m_baseline.maxSpeed,    static_cast<float>(kSafeVmax));
        m_safe.maxAccel    = std::min(m_baseline.maxAccel,    static_cast<float>(kSafeAccel));
        m_safe.maxJerk     = std::min(m_baseline.maxJerk,     static_cast<float>(kSafeJerk));
        m_safe.stepMs      = std::max(5, std::min(100, m_baseline.stepMs));
        m_safe.useVelocityFF = false;   // FF must not fake a speed step
        if (!(m_safe.outLimYaw >= kP1Speed && m_safe.outLimPitch >= kP1Speed)) {
            abort("outlim_below_safe_excitation", 0.0, m_centerYaw);
            break;
        }
        // Angular corridor: ONLY fresh [GSP] telemetry is the current angle.
        // The cached sink angle is a slow UART copy and may be tens of degrees
        // stale — never use it to reject or arm the corridor.
        double yaw = 0.0, pitch = 0.0;
        if (!freshTelemetryAngle(yaw, pitch)) {
            // No fresh telemetry ⇒ no honest corridor.  Do NOT issue commands
            // and do NOT blame the (possibly stale) cached angle.
            m_sink->log("warning", "[PLATFORM_ID] angle_source_mismatch: no fresh"
                " telemetry for corridor; cached sink angle is NOT used");
            abort("no fresh telemetry for corridor", 0.0, m_centerYaw, 0.0, false);
            break;
        }
        if (std::fabs(yaw - m_centerYaw) > kAngleSourceMismatchDeg ||
            std::fabs(pitch - m_centerPitch) > kAngleSourceMismatchDeg) {
            m_sink->log("warning", "[PLATFORM_ID] angle_source_mismatch: SET_LIMITS"
                " corridor uses fresh telemetry yaw=" + std::to_string(yaw) +
                " pitch=" + std::to_string(pitch) + " instead of cached sink yaw=" +
                std::to_string(m_centerYaw) + " pitch=" + std::to_string(m_centerPitch));
        }
        m_centerYaw = yaw;
        m_centerPitch = pitch;
        // ≥40° free room on BOTH axes (X ±359, Z ±90 from AxisTransform).
        bool found = false;
        for (int d : {1, -1}) {
            const double ry = d > 0 ? kYawMax - m_centerYaw   : m_centerYaw - kYawMin;
            const double rp = d > 0 ? kPitchMax - m_centerPitch : m_centerPitch - kPitchMin;
            if (ry >= kCorridorDeg && rp >= kCorridorDeg) {
                m_direction = d;
                m_corridorYaw = ry; m_corridorPitch = rp;
                found = true;
                break;
            }
        }
        if (!found) {
            abort("angular_corridor_below_40deg", 0.0, m_centerYaw,
                  pitch, true);
            break;
        }
        m_sink->applyLimits(m_safe);
        m_guard.active = true;   // from here on, restore is guaranteed
        m_armed = true;
        m_sink->log("info", "[SET_LIMITS] outLim=" +
            std::to_string(m_safe.outLimYaw) + "/" + std::to_string(m_safe.outLimPitch) +
            " slew=" + std::to_string(m_safe.slewLimit) +
            " vmax=" + std::to_string(m_safe.maxSpeed) +
            " accel=" + std::to_string(m_safe.maxAccel) +
            " jerk=" + std::to_string(m_safe.maxJerk) +
            " stepMs=" + std::to_string(m_safe.stepMs) +
            " corridorYaw=" + std::to_string(m_corridorYaw) +
            " corridorPitch=" + std::to_string(m_corridorPitch));
        setPhase(Phase::P0_IDLE);
        break;
    }
    case Phase::P0_IDLE:
        if (m_phaseTick >= kP0Ticks) requestHomeZero(Phase::P1_STEPS);
        break;
    case Phase::P1_STEPS: {
        const int total = kP1Steps * m_stepTicks;
        if (m_phaseTick >= total) {
            // Historical logs (old slew units / hardware clamp) invalidate
            // every derived field — the same rule as identify.py.
            if (m_p1Historical) m_result.historical = true;
            requestHomeZero(Phase::P2_SINGLE_AXIS);
            break;
        }
        break;
    }
    case Phase::P2_SINGLE_AXIS:
        // The bounded pitch-stop sweep runs after the model steps, inside the
        // same phase: no extra HOME_ZERO barrier, so the phase sequence and
        // its five barriers stay exactly as before. It now ends as soon as
        // both safe directions are done (or the plateau budget is filled on
        // both sides) instead of always consuming the 40 s upper ceiling.
        if (m_phaseTick >= kP2Steps * m_stepTicks + kPitchStopProbeTicks ||
            pitchStopSweepComplete())
            requestHomeZero(m_baseline.externalVmaxValid ? Phase::RESTORE_LIMITS
                                                         : Phase::P3_VMAX);
        break;
    case Phase::P3_VMAX:
        if (m_phaseTick >= kP3Steps * m_stepTicks)
            requestHomeZero(Phase::RESTORE_LIMITS);
        break;
    case Phase::RESTORE_LIMITS:
        finish(false, "completed");
        return m_running;
    default:
        break;
    }

    out = excitationForTick();
    m_pitchStopProbeActive = (m_phase == Phase::P2_SINGLE_AXIS &&
        pitchStopProbeTick(m_phaseTick) &&
        std::fabs(out.pitchDegS) > kResetCmdHigh);
    m_expectedYaw = out.yawDegS;
    m_expectedPitch = out.pitchDegS;
    const int issuedPhaseTick = m_phaseTick;
    m_lastStep = (out.issue && (m_phase == Phase::P1_STEPS ||
                                m_phase == Phase::P2_SINGLE_AXIS ||
                                m_phase == Phase::P3_VMAX))
                 ? issuedPhaseTick / m_stepTicks : -1;
    if (m_sink && out.issue) {
        // FRONT authority: the exact issued command, before a later skip or
        // a stale wire copy in observe() can erase it. The issued-quiet streak
        // must still describe the ticks BEFORE this one, so it is updated
        // after noteIssuedFront().
        noteIssuedFront(out, m_lastStep, m_sink->nowMs());
        m_sink->issueSpeed(out.yawDegS, out.pitchDegS, out.resetControl);
    }
    // A quiet/zeroed command means the setpoint really left the active level;
    // the NEXT non-zero command on this axis is an independent front.
    if (std::fabs(out.yawDegS) <= kResetCmdHigh) {
        m_prevFrontCmd[0] = 0.0f;
        ++m_issuedQuietTicks[0];
    } else m_issuedQuietTicks[0] = 0;
    if (std::fabs(out.pitchDegS) <= kResetCmdHigh) {
        m_prevFrontCmd[1] = 0.0f;
        ++m_issuedQuietTicks[1];
    } else m_issuedQuietTicks[1] = 0;
    ++m_tick;
    ++m_phaseTick;
    if (!m_sink->canExcite())
        abort("excitation_gate_lost", m_expectedYaw, m_centerYaw);
    if (m_aborted) finish(true, m_abortReason);
    return m_running;
}

int PlatformIdentifier::progress() const
{
    if (m_phase == Phase::DONE || m_phase == Phase::ABORTED) return 100;
    const int total = 1 + 1 + 1 + kP0Ticks + kP1Steps * m_stepTicks + kP2Steps * m_stepTicks
                    + kPitchStopProbeTicks + kP3Steps * m_stepTicks + 1;
    return std::max(0, std::min(100, static_cast<int>(100.0 * m_tick / total)));
}

void PlatformIdentifier::noteMarker(const char *text)
{
    if (text == nullptr) return;
    const int idx = m_markerHead;
    std::snprintf(m_markers[idx], sizeof(m_markers[idx]), "%s", text);
    m_markerHead = (m_markerHead + 1) % (sizeof(m_markers) / sizeof(m_markers[0]));
    if (m_markerCount < static_cast<int>(sizeof(m_markers) / sizeof(m_markers[0])))
        ++m_markerCount;
}

const PlatformIdentifier::Record *PlatformIdentifier::sampleAt(int i) const
{
    if (i < 0 || i >= m_sampleCount) return nullptr;
    const int cap = static_cast<int>(sizeof(m_samples) / sizeof(m_samples[0]));
    const int start = (m_sampleHead - m_sampleCount + cap) % cap;
    return &m_samples[(start + i) % cap];
}

void PlatformIdentifier::observe(std::int64_t tMs, float cmdYaw, float cmdPitch,
                                 float yawAngle, float pitchAngle)
{
    if (!m_running || m_aborted) return;
    // BUSY/SETTLE/SET_LIMITS and EVERY HOME_ZERO barrier issue nothing and
    // perform no measurement: a barrier moves the platform back to (0,0) while
    // the previous phase's corridor is still active, so observing it would
    // produce a bogus angular_corridor_limit / freeze verdict.
    if (m_phase == Phase::BUSY || m_phase == Phase::SETTLE ||
        m_phase == Phase::SET_LIMITS || m_phase == Phase::HOME_ZERO) return;

    // ── Hardware-limit / protective-reset detection (P0..P3) ──────────────
    const double wire = std::max(std::fabs(cmdYaw), std::fabs(cmdPitch));
    if (wire > kSafeOutLim + 0.5 || wire > kSafeSlew + 0.5)
        abort("hardware_limit_reached_not_speed_saturation", wire, yawAngle);

    // Corridor travel is measured from the SAME fresh telemetry source that
    // defined the corridor at SET_LIMITS.  The cached sink angle is only a
    // diagnostic input for freeze detection, never a corridor authority.
    double corrYaw = 0.0, corrPitch = 0.0;
    if (freshTelemetryAngle(corrYaw, corrPitch)) {
        const double travelledYaw = (corrYaw - m_centerYaw) * m_direction;
        const double travelledPitch = (corrPitch - m_centerPitch) * m_direction;
        // During the deliberate stop sweep the ±40° MODEL corridor is not
        // applicable (we are driving toward the configured ±90° stop). The
        // hard ±90° envelope is still enforced, with a small lag allowance.
        const bool yawBad = travelledYaw > kCorridorMargin * m_corridorYaw ||
                            corrYaw < kYawMin || corrYaw > kYawMax;
        // Use the whole bounded probe WINDOW, not just the held-command ticks:
        // a gap tick at the limit must not be read as a corridor violation.
        const bool pitchBad = pitchStopProbeTick(m_phaseTick)
            ? (corrPitch < kPitchMin - 10.0 || corrPitch > kPitchMax + 10.0)
            : (travelledPitch > kCorridorMargin * m_corridorPitch ||
               corrPitch < kPitchMin || corrPitch > kPitchMax);
        if (yawBad || pitchBad)
            abort("angular_corridor_limit", wire, corrYaw, corrPitch, true);
    }

    // Freeze: non-zero COMMAND and BOTH angle sources standing still across a
    // window that spans at least TWO fresh telemetry frame intervals.  Only a
    // NEW [GSP] frame (new timestamp) is a data point — a repeated cached
    // STATUS value from the same frame is not evidence of anything.
    float telYaw = 0.0f, telPitch = 0.0f;
    std::int64_t telMs = 0;
    const bool telFresh = m_sink->telemetryAngle(telYaw, telPitch, telMs) &&
                          telMs > 0 &&
                          std::fabs(static_cast<double>(tMs - telMs)) <= kTelemetryMaxAgeMs;
    // Availability is measured from DISTINCT frame timestamps regardless of
    // their age.  Otherwise a ~1 Hz source whose frames never fall inside the
    // strict 200 ms window could never enable the 2x-availability relaxation.
    // Freeze detection still requires a STRICT-fresh new frame (below).
    const bool rawTelFrame = telMs > 0 && (m_lastTelFrameMs <= 0 || telMs > m_lastTelFrameMs);
    const bool newTelFrame = telFresh && rawTelFrame;
    if (rawTelFrame) {
        if (m_lastTelFrameMs > 0) {
            const double interval = static_cast<double>(telMs - m_lastTelFrameMs);
            if (interval > 0.0 && interval <= kFreezeMaxWindowMs) {
                m_telIntervals[m_telIntervalHead] = interval;
                m_telIntervalHead = (m_telIntervalHead + 1) % kTelIntervalRing;
                if (m_telIntervalCount < kTelIntervalRing) ++m_telIntervalCount;
            }
        }
        m_lastTelFrameMs = telMs;
    }
    if (m_telIntervalCount > 0) {
        std::vector<double> iv(m_telIntervals, m_telIntervals + m_telIntervalCount);
        m_telMedianMs = median(iv);
    } else {
        m_telMedianMs = 0.0;
    }
    const double medianInterval = m_telMedianMs > 0.0 ? m_telMedianMs
                                                      : kTelemetryMaxAgeMs;
    const double freezeWindowMs = std::min(kFreezeMaxWindowMs,
        std::max(kFreezeMinWindowMs, 2.0 * medianInterval));
    // LEAD-IN GATE: фронт уставки → 200 мс тишины (100 мс delay + 60 мс τ
    // + 2 такта STATUS). До t_front+grace угол физически НЕ обязан drift-
    // нуться: ранний freeze был ложным срабатыванием на реальной плате.
    // Fronts are NOT detected here any more: noteIssuedFront() records them
    // at the actual issue point in tick(), including flipped signs and steps
    // whose wire copy may be overwritten before this observe() call.
    // [GSP] angle for the response-sign estimator — same relaxed availability
    // rule as the direction gate, but still capped at 2 s.
    double obsTelYaw = 0.0, obsTelPitch = 0.0;
    std::int64_t obsTelMs = 0;
    const bool obsTelValid = freshTelemetryAngle(obsTelYaw, obsTelPitch,
                                                 true, &obsTelMs);

    auto freezeCheck = [&](float cmd, float angle, float prev,
                           float telAngle, float telPrev, std::int64_t frontMs,
                           int &sinkCounter, int &telCounter,
                           std::int64_t &firstTelMs, bool &mismatchReported,
                           const char *axis, bool stopProbe) {
        const bool commanded = std::fabs(cmd) > kResetCmdHigh;
        if (!commanded) {
            sinkCounter = telCounter = 0;
            firstTelMs = 0;
            mismatchReported = false;
            return;
        }
        if (frontMs > 0 && (tMs - frontMs) < kResponseGraceMs) {
            // Отсчёт окна начинается ТОЛЬКО от t_front + grace.
            sinkCounter = telCounter = 0;
            firstTelMs = 0;
            mismatchReported = false;
            return;
        }
        sinkCounter = (std::fabs(angle - prev) <= kFreezeDeg) ? sinkCounter + 1 : 0;
        if (!newTelFrame) {
            // Нет НОВОЙ точки данных: «угол не изменился» означает лишь,
            // что кадр не пришёл. freeze НЕ объявляется, warning — раз в секунду.
            if (!telFresh && m_lastTelFrameMs > 0 &&
                tMs - m_lastTelFrameMs > kTelemetryMaxAgeMs &&
                tMs - m_noTelWarnMs >= 1000) {
                m_noTelWarnMs = tMs;
                if (m_sink) m_sink->log("warning",
                    std::string("[ID] no fresh telemetry for freeze axis=") + axis +
                    " lastFrameMs=" + std::to_string(m_lastTelFrameMs) +
                    " — freeze NOT declared");
            }
            return;
        }
        const bool unchanged = std::fabs(telAngle - telPrev) <= kFreezeDeg;
        telCounter = unchanged ? telCounter + 1 : 0;
        if (!unchanged || telCounter == 0) firstTelMs = 0;
        if (unchanged && telCounter == 1) firstTelMs = telMs;
        const bool diverge = telFresh &&
                             std::fabs(angle - telAngle) > kAngleSourceMismatchDeg;
        const std::int64_t span = firstTelMs > 0 ? telMs - firstTelMs : 0;
        const bool telFrozen = telCounter >= kFreezeMinFrames &&
                               span >= static_cast<std::int64_t>(freezeWindowMs);
        const bool sinkFrozen = sinkCounter >= kFreezeTicks &&
                                span >= static_cast<std::int64_t>(freezeWindowMs);
        if (telFrozen && sinkFrozen && !diverge) {
            // A plateau at the mechanical stop under a deliberately held safe
            // command is a MEASUREMENT (observePitchStop), not a bogus freeze
            // abort. All other freezes — including the whole yaw axis — keep
            // the existing verdict and set hardwareLimit.
            if (stopProbe) return;
            abort("angle_frozen_under_command", cmd, angle, telAngle, telFresh);
            return;
        }
        const bool insufficient = !telFresh && sinkCounter >= kFreezeTicks;
        if ((sinkFrozen != telFrozen || diverge || insufficient) && !mismatchReported) {
            mismatchReported = true;
            addEvent("angle_source_mismatch", cmd, angle, telAngle, telFresh);
            if (m_sink) m_sink->log("warning",
                std::string("[ID] angle_source_mismatch axis=") + axis +
                " cmd=" + std::to_string(cmd) +
                " angle_from_sink=" + std::to_string(angle) +
                " angle_from_telemetry=" + (telFresh ? std::to_string(telAngle)
                                                     : std::string("null")) +
                " — freeze NOT declared (both sources required)");
        }
        if (!sinkFrozen && !telFrozen && !diverge && !insufficient)
            mismatchReported = false;
    };
    // Vertical-stop observation runs BEFORE the prev-angle cache is updated:
    // it compares this fresh frame against the previous one, exactly like the
    // freeze detector. No plateau ⇒ no field changes (honest fitted default).
    observePitchStop(tMs, cmdPitch, pitchAngle, telPitch, telMs,
                     newTelFrame, m_frontPitchMs);
    freezeCheck(m_expectedYaw, yawAngle, m_prevYaw,
                telYaw, m_prevTelYaw, m_frontYawMs,
                m_frozenYaw, m_frozenTelYaw, m_freezeFirstTelMs[0],
                m_mismatchYawReported, "yaw", false);
    freezeCheck(m_expectedPitch, pitchAngle, m_prevPitch,
                telPitch, m_prevTelPitch, m_frontPitchMs,
                m_frozenPitch, m_frozenTelPitch, m_freezeFirstTelMs[1],
                m_mismatchPitchReported, "pitch", m_pitchStopProbeActive);

    // Reset-to-zero: wire command was >5 °/s and, while the SETPOINT is still
    // non-zero, drops to <=0.05 °/s in ONE tick (watchdog / protective reset).
    if (m_prevWireValid && std::fabs(m_prevWireYaw) > kResetCmdHigh &&
        std::fabs(cmdYaw) <= kResetCmdLow && std::fabs(m_expectedYaw) > kResetCmdHigh)
        abort("command_reset_to_zero", cmdYaw, yawAngle);
    if (m_prevWireValid && std::fabs(m_prevWirePitch) > kResetCmdHigh &&
        std::fabs(cmdPitch) <= kResetCmdLow && std::fabs(m_expectedPitch) > kResetCmdHigh)
        abort("command_reset_to_zero", cmdPitch, pitchAngle);
    m_prevWireYaw = cmdYaw; m_prevWirePitch = cmdPitch; m_prevWireValid = true;
    m_prevYaw = yawAngle; m_prevPitch = pitchAngle;
    m_prevExpectedYaw = m_expectedYaw; m_prevExpectedPitch = m_expectedPitch;
    if (newTelFrame) { m_prevTelYaw = telYaw; m_prevTelPitch = telPitch; }

    if (wire > 60.0) m_p1Historical = true;

    Record &r = m_samples[m_sampleHead];
    r.tMs = tMs; r.cmdYaw = cmdYaw; r.cmdPitch = cmdPitch;
    r.yaw = yawAngle; r.pitch = pitchAngle;
    r.telYaw = obsTelValid ? static_cast<float>(obsTelYaw) : 0.0f;
    r.telPitch = obsTelValid ? static_cast<float>(obsTelPitch) : 0.0f;
    r.telValid = obsTelValid;
    r.phase = m_phase;
    r.step = (m_phase == Phase::P1_STEPS || m_phase == Phase::P2_SINGLE_AXIS ||
              m_phase == Phase::P3_VMAX) ? m_lastStep : -1;
    m_sampleHead = (m_sampleHead + 1) %
                   (static_cast<int>(sizeof(m_samples) / sizeof(m_samples[0])));
    if (m_sampleCount < static_cast<int>(sizeof(m_samples) / sizeof(m_samples[0])))
        ++m_sampleCount; else ++m_dropped;
}

// ═══════════════════════════════════════════════════════════════════════════
// One log-slope fit, identical criteria to identify.py::estimate_tau():
//   · window = 12 control samples after the measured delay (see estimateAll)
//   · |v_inf - v0| >= 2 deg/s, R^2 >= 0.60, negative log-slope
//   · regression x axis is SECONDS (k*dtMs/1000), as in the Python etalon
// The only difference is that v_inf comes from a plateau-aware exponential
// fit instead of the last four samples of a still-rising window.  Taking the
// last four samples as v_inf makes residual(v_inf - v) decay faster than the
// plant itself; on a clean 200 ms step it reports ~75 ms.  The 3-tap smoother
// is one-sided at the window edges and distorts the same exponential, so only
// interior points are fitted.
PlatformIdentifier::TauWindowFit PlatformIdentifier::fitTauWindow(
    const std::vector<double> &speed, int first, int count, double dtMs, double sign)
{
    TauWindowFit out;
    if (!(dtMs > 0.0) || count < kTauMinPoints || first < 0 ||
        first > static_cast<int>(speed.size()) - count)
        return out;

    std::vector<double> w(speed.begin() + first, speed.begin() + first + count);
    const auto sm = movingAverage(w, 1);
    const int lo = 1;
    const int hi = static_cast<int>(sm.size()) - 2;   // inclusive, BOTH ends dropped
    if (hi - lo + 1 < kTauMinPoints) return out;
    const double v0 = sm[lo];
    const double dtS = dtMs / 1000.0;

    // Fit v(t) = c + b*exp(-t/tau) with tau searched geometrically.  c is the
    // plateau, b the (negative for positive steps) initial deviation.
    double bestSse = std::numeric_limits<double>::infinity();
    double bestTauMs = 0.0, bestC = 0.0, bestR2 = 0.0;
    for (double tauMs = 2.0 * dtMs; tauMs <= kTauGridMaxMs; tauMs *= kTauGridRatio) {
        const double tauS = tauMs / 1000.0;
        double se = 0, sy = 0, see = 0, sey = 0;
        for (int i = lo; i <= hi; ++i) {
            const double e = std::exp(-static_cast<double>(i - lo) * dtS / tauS);
            se += e; sy += sm[i]; see += e * e; sey += e * sm[i];
        }
        const double n = static_cast<double>(hi - lo + 1);
        const double den = n * see - se * se;
        if (!(den > 1e-12)) continue;
        const double b = (n * sey - se * sy) / den;
        const double c = (sy - b * se) / n;
        if ((c - v0) * sign <= 0.0) continue;   // must advance toward plateau
        double ssRes = 0, ssTot = 0;
        const double meanY = sy / n;
        for (int i = lo; i <= hi; ++i) {
            const double e = std::exp(-static_cast<double>(i - lo) * dtS / tauS);
            const double res = sm[i] - (c + b * e);
            ssRes += res * res;
            ssTot += (sm[i] - meanY) * (sm[i] - meanY);
        }
        if (ssRes < bestSse) {
            bestSse = ssRes;
            bestTauMs = tauMs;
            bestC = c;
            bestR2 = ssTot > 1e-12 ? 1.0 - ssRes / ssTot : 0.0;
        }
    }
    if (!std::isfinite(bestSse) || !(bestTauMs > 0.0)) return out;
    out.vInfDegS = bestC;
    out.v0DegS = v0;
    if (std::fabs(out.vInfDegS - v0) < 2.0 || bestR2 < kTauMinR2) return out;

    // Log-slope of the residual against fitted v_inf (identify.py criterion).
    const double amp = out.vInfDegS - v0;
    std::vector<std::pair<double,double>> pts;
    for (int i = lo; i <= hi; ++i) {
        const double r = out.vInfDegS - sm[i];
        if (r * amp > 0.0 && std::fabs(r) > 0.05 * std::fabs(amp))
            pts.emplace_back(static_cast<double>(i - lo) * dtS, std::log(std::fabs(r)));
    }
    const auto fit = linreg(pts);
    if (!fit.ok || !(fit.slope < 0.0) || !(fit.slope > -1e6) ||
        fit.r2 < kTauMinR2)
        return out;
    const double tauMs = -1000.0 / fit.slope;   // x was seconds ⇒ tau → ms
    if (!(tauMs > 0.0) || std::fabs(tauMs - bestTauMs) > 0.5 * bestTauMs)
        return out;
    out.r2 = fit.r2;                             // certified log-fit R^2
    out.tauMs = tauMs;
    out.ok = true;
    return out;
}

bool PlatformIdentifier::tauBelowPhysicalFloor(double tauMs, double dtMs,
                                               double delayMs)
{
    return std::isfinite(tauMs) && dtMs > 0.0 &&
           delayMs >= kTauFloorDelayMinMs &&
           tauMs < kTauFloorDtFactor * dtMs;
}

bool PlatformIdentifier::applyPhysicalFloorGuard(Field &field, Sink *sink,
                                                 double tauMs, double dtMs,
                                                 double delayMs)
{
    if (!tauBelowPhysicalFloor(tauMs, dtMs, delayMs)) return false;
    const std::string why =
        "tau below physical response floor: " + std::to_string(tauMs) +
        " ms < 2*dt (" + std::to_string(kTauFloorDtFactor * dtMs) +
        " ms) with delay " + std::to_string(delayMs) + " ms";
    if (sink) sink->log("warning", why);
    // Honest rejection: fitted default only, never measured, never 225 ms.
    field.fit(60.0, why);
    field.method = "rejected: tau below physical response floor";
    field.repeatCount = 0;
    field.spread = 0.0;
    field.confidence = 0.0;
    return true;
}

// ═══════════════════════════════════════════════════════════════════════════
// Robust slow trend on the zero-command P0 window.  See the contract in the
// header: independent >=1 s windows, a median increment AND a Theil-Sen median
// of pairwise slopes per window, plus a separate MAD noise estimate.  A plain
// LS angle regression is deliberately NOT used: on the board run it produced
// R^2=0.039 while the drift itself was constant and measurable.
PlatformIdentifier::TrendEstimate PlatformIdentifier::estimateRobustTrend(
    const std::vector<std::pair<std::int64_t, double>> &samples,
    double windowMs, double incrementMs, int minWindows, double maxSpreadFraction)
{
    TrendEstimate out;
    if (!(windowMs >= incrementMs) || !(incrementMs > 0.0) ||
        minWindows < 2 || !(maxSpreadFraction > 0.0) || samples.size() < 2)
        return out;

    std::vector<std::pair<std::int64_t, double>> p = samples;
    std::stable_sort(p.begin(), p.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<std::pair<std::int64_t, double>> t;
    t.reserve(p.size());
    for (const auto &q : p)
        if (t.empty() || q.first > t.back().first) t.push_back(q);
    if (t.size() < 2) return out;

    const double span = static_cast<double>(t.back().first - t.front().first);
    const int nWin = static_cast<int>(std::floor(span / windowMs));
    if (nWin < minWindows) return out;

    std::vector<double> slopes, increments, noises;
    const std::int64_t t0 = t.front().first;
    for (int w = 0; w < nWin; ++w) {
        const double wa = static_cast<double>(t0) + w * windowMs;
        const double wb = wa + windowMs;
        std::vector<std::pair<std::int64_t, double>> win;
        for (const auto &q : t) {
            if (static_cast<double>(q.first) < wa) continue;
            if (static_cast<double>(q.first) > wb && w + 1 < nWin) continue;
            win.push_back(q);
        }
        if (static_cast<int>(win.size()) < kDriftMinWindowSamples) continue;

        // Median of >=1 s increments (robust to tick quantization / spikes).
        std::vector<double> inc;
        const int stride = std::max(1, static_cast<int>(win.size()) / 24);
        for (size_t i = 0; i < win.size(); i += stride) {
            for (size_t j = i + 1; j < win.size(); ++j) {
                const double dt = static_cast<double>(win[j].first - win[i].first);
                if (dt >= incrementMs) {
                    inc.push_back((win[j].second - win[i].second) / (dt / 1000.0));
                    break;
                }
            }
        }
        if (inc.empty()) continue;
        const double incMed = median(inc);

        // Theil-Sen: median of pairwise slopes.  Pairs closer than one
        // increment are excluded — at 20 ms they are pure quantization noise.
        const int tsStride = std::max(1, static_cast<int>(win.size()) / 60);
        std::vector<double> pairSlopes;
        for (size_t i = 0; i < win.size(); i += tsStride) {
            for (size_t j = i + tsStride; j < win.size(); j += tsStride) {
                const double dt = static_cast<double>(win[j].first - win[i].first);
                if (dt < 0.8 * incrementMs) continue;
                pairSlopes.push_back((win[j].second - win[i].second) / (dt / 1000.0));
            }
        }
        if (pairSlopes.empty()) continue;
        const double ts = median(pairSlopes);
        if (!std::isfinite(ts) || !std::isfinite(incMed)) continue;
        // Independent estimators must not contradict each other. A zero
        // increment median (fine drift vs. the angle quantum) is not a
        // contradiction; only opposite, non-zero signs are.
        if (incMed != 0.0 && ts != 0.0 && incMed * ts < 0.0) continue;

        // Noise is measured SEPARATELY: MAD of 20 ms increments, scaled to
        // deg/s. It never widens the repeatability gate.
        std::vector<double> tickRates, deviations;
        for (size_t i = 1; i < win.size(); ++i) {
            const double dt = static_cast<double>(win[i].first - win[i - 1].first);
            if (!(dt > 0.0)) continue;
            tickRates.push_back((win[i].second - win[i - 1].second) / (dt / 1000.0));
        }
        if (tickRates.empty()) continue;
        const double tickMed = median(tickRates);
        for (double r : tickRates) deviations.push_back(std::fabs(r - tickMed));
        noises.push_back(1.4826 * median(deviations));

        slopes.push_back(ts);
        increments.push_back(incMed);
    }

    out.windows = static_cast<int>(slopes.size());
    out.slopePerS = median(slopes);
    out.incrementPerS = median(increments);
    out.noisePerS = median(noises);
    out.spread = halfIqr(slopes);
    const bool enough = out.windows >= minWindows;
    const bool dominant = std::isfinite(out.slopePerS) &&
        std::fabs(out.slopePerS) >= kBiasRateMax; // never certify numeric noise
    const bool repeatable = std::isfinite(out.spread) &&
        out.spread < maxSpreadFraction * std::fabs(out.slopePerS);
    const bool agrees = out.incrementPerS == 0.0 ||
                        out.incrementPerS * out.slopePerS > 0.0;
    out.ok = enough && dominant && repeatable && agrees;
    out.detail = std::to_string(out.windows) + " independent " +
        std::to_string(static_cast<int>(windowMs)) + " ms windows, Theil-Sen="
        + std::to_string(out.slopePerS) + " deg/s, increment="
        + std::to_string(out.incrementPerS) + " deg/s, half-IQR="
        + std::to_string(out.spread) + " deg/s, tick-noise MAD="
        + std::to_string(out.noisePerS) + " deg/s" +
        (enough ? "" : " (too few windows)") +
        (dominant ? "" : " (below the 0.01 deg/s measurement floor)") +
        (repeatable ? "" : " (spread >= 50% of median)") +
        (agrees ? "" : " (increment/slope sign conflict)");
    return out;
}

// ═══════════════════════════════════════════════════════════════════════════
void PlatformIdentifier::publishPitchStops()
{
    auto publish = [&](Field &f, int dir, const char *limitName) {
        const int count = m_pitchStopSampleCount[dir];
        if (count <= 0) {
            // No real plateau: stay an explicit fitted default with the
            // reason. The configured ±90° is NEVER written as "measured".
            f.hasValue = false;
            f.value = 0.0;
            f.valid = false;
            f.measured = false;
            f.fitted = true;
            f.n = 0;
            f.repeatCount = 0;
            f.spread = 0.0;
            f.confidence = 0.0;
            f.reason = std::string("no angle plateau under a continuing safe pitch"
                                   " front toward the ") + limitName +
                       " deg configured stop (within the +-" +
                       std::to_string(kPitchSafeFromCenterDeg) +
                       " deg safe sweep envelope)";
            f.source = "fitted default (no measured pitch stop)";
            return;
        }
        std::vector<double> v(m_pitchStopSamples[dir],
                              m_pitchStopSamples[dir] + count);
        const double med = median(v);
        const double spread = halfIqr(v);
        f.set(med, true, count,
              std::string("angle plateau at ") + std::to_string(med) +
              " deg while a safe pitch command was still held toward the " +
              limitName + " deg configured stop (within the +-" +
              std::to_string(kPitchSafeFromCenterDeg) +
              " deg safe sweep envelope; " + std::to_string(count) +
              " plateau frames, half-IQR=" + std::to_string(spread) + " deg)",
              "in-service safe pitch stop sweep (P2)");
        f.method = "median of [GSP] pitch angles on consecutive fresh frames with"
                   " both angle sources standing still under a held command";
        f.repeatCount = count;
        f.spread = spread;
        f.confidence = std::min(1.0, count /
            static_cast<double>(kPitchStopMaxSamples));
    };
    publish(m_result.pitchStopPosDeg, 0, "+90");
    publish(m_result.pitchStopNegDeg, 1, "-90");
}

void PlatformIdentifier::estimateAll()
{
    std::vector<Record> s(m_sampleCount);
    for (int i = 0; i < m_sampleCount; ++i) s[i] = *sampleAt(i);
    const int n = static_cast<int>(s.size());
    if (n < 12) return;

    // dt — median [PATH] sample period, 1..100 ms (identify.py estimate_dt).
    std::vector<double> diffs;
    for (int i = 1; i < n; ++i) {
        const double d = static_cast<double>(s[i].tMs - s[i - 1].tMs);
        if (d > 0 && d < 500) diffs.push_back(d);
    }
    const double dtMs = median(diffs);
    const bool dtValid = !diffs.empty() && dtMs >= kDtMinMs && dtMs <= kDtMaxMs;
    if (dtValid) m_result.dtMs.set(dtMs, true, static_cast<int>(diffs.size()),
                                   "median control-sample period (1..100 ms)");
    const double dtS = dtValid ? dtMs / 1000.0 : 0.020;

    // Command edges: |Δcmd| > 5, |cmd| >= 8, quiet pre-front.
    const double sigThr = std::max(0.02, 2.0 * (kQuantBinUdeg / 1e6));
    struct Edge
    {
        int i; int axis; double sign; double cmd;
        int step; int id; int highTicks; bool issuedQuiet;
    };
    std::vector<Edge> edges;
    // FRONTS ARE THE AUTHORITY.  Scanning wire commands alone used to invent
    // edges from stale/repeated samples and, after the direction fix, lost
    // fronts when a step was skipped or flipped.  Every edge has to be backed
    // by a command step that tick() really issued, with the same sign on the
    // wire.  When the issued setpoints prove >=3 quiet ticks before the front,
    // the wire Δcmd / wire-quiet reconstruction is NOT required: on the board
    // the wire copy can hold the previous level through the whole zero gap,
    // which used to collapse 12 P1 steps into only two detected fronts.
    for (int fi = 0; fi < m_frontCount; ++fi) {
        const IssuedFront &f = *frontAt(fi);
        bool already = false;
        for (const Edge &e : edges)
            if (e.id == f.id) already = true;
        if (already) continue;
        int best = -1;
        double wireCmd = 0.0;
        for (int i = 4; i < n; ++i) {
            if (std::fabs(s[i].tMs - f.tMs) > kFrontWireMatchMs) continue;
            const double cmd = f.axis == 0 ? s[i].cmdYaw : s[i].cmdPitch;
            const double prev = i > 0 ? (f.axis == 0 ? s[i - 1].cmdYaw
                                                    : s[i - 1].cmdPitch) : 0.0;
            if (std::fabs(cmd) < kEdgeCmdMin) continue;
            if (cmd * f.cmdDegS <= 0.0) continue;       // wire sign mismatch
            if (!f.quietBefore && std::fabs(cmd - prev) <= kEdgeDcmdMin)
                continue;                               // old wire-only rule
            best = i; wireCmd = cmd; break;
        }
        if (best < 0) continue;   // issued but never confirmed on the wire
        if (!f.quietBefore) {
            bool quiet = true;
            for (int k = best - 3; k < best; ++k) {
                const double a = f.axis == 0 ? s[k].yaw : s[k].pitch;
                const double b = f.axis == 0 ? s[k - 1].yaw : s[k - 1].pitch;
                if (std::fabs(a - b) > sigThr) quiet = false;
            }
            if (!quiet) continue;
        }
        edges.push_back({best, f.axis, f.cmdDegS > 0 ? 1.0 : -1.0,
                         wireCmd, f.step, f.id, f.highTicks, f.quietBefore});
    }
    std::sort(edges.begin(), edges.end(), [](const Edge &a, const Edge &b) {
        return a.i < b.i;
    });

    // Discrete speeds (deg/s), as identify.py does.
    std::vector<double> vy(n, 0), vp(n, 0);
    for (int i = 1; i < n; ++i) {
        vy[i] = (s[i].yaw - s[i - 1].yaw) / dtS;
        vp[i] = (s[i].pitch - s[i - 1].pitch) / dtS;
    }

    // delay: first significant angle change after each edge.
    std::vector<double> delays;
    int delayTicks = 3;
    for (const Edge &e : edges) {
        const double prev = e.axis == 0 ? s[e.i - 1].yaw : s[e.i - 1].pitch;
        for (int j = e.i; j < std::min(n, e.i + 21); ++j) {
            const double now = e.axis == 0 ? s[j].yaw : s[j].pitch;
            const double d = now - prev;
            if (std::fabs(d) > sigThr && d * e.sign > 0) {
                delays.push_back(s[j].tMs - s[e.i].tMs);
                break;
            }
        }
    }
    if (dtValid && static_cast<int>(delays.size()) >= kDelayMinEdges) {
        const double med = median(delays);
        delayTicks = static_cast<int>(std::lround(med / dtMs));
        m_result.delayMs.set(med, true, static_cast<int>(delays.size()),
            "median of >=6 isolated |cmd|>=8 edges; cross-correlation is diagnostic only");
    }

    // tau: log-slope fit with R^2 >= 0.60 (identify.py estimate_tau).
    // Several shifted windows PER front plus many fronts (P1 and P2) give
    // independent estimates; a single lucky fit is never certified.
    // Independence is counted by the GLOBALLY UNIQUE issued-front id / step id,
    // never by the position of a fit in this vector.  Window length is capped
    // by the commanded high interval: fitting past its falling edge measured
    // the plant's STOP, not its rise, and threw away usable fronts.
    struct TauFit { double valueMs; int id; int window; };
    std::vector<TauFit> tauFits;
    const int delay = std::max(1, delayTicks);
    for (const Edge &e : edges) {
        const std::vector<double> &rate = e.axis == 0 ? vy : vp;
        const int high = e.highTicks > 0 ? e.highTicks : 12;
        for (int shift : {0, 1, 2}) {
            const int a = e.i + delay + shift;
            if (a >= n) continue;
            int count = std::min(12, high - delay - shift);
            count = std::min(count, n - a);
            // fitTauWindow drops both smoothed ends: >=kTauMinPoints+2 raw
            // samples are needed to keep its >=8-point interior gate.
            if (count < kTauMinPoints + 2) continue;
            // fitTauWindow returns MILLISECONDS; the old code stored the
            // seconds-valued -1/slope straight into a "ms" field (×1000 bug).
            const auto fit = fitTauWindow(rate, a, count, dtMs, e.sign);
            if (fit.ok) tauFits.push_back({fit.tauMs, e.id, shift});
        }
    }
    std::vector<int> tauFronts;
    std::vector<double> taus;
    for (const auto &f : tauFits) {
        taus.push_back(f.valueMs);
        if (std::find(tauFronts.begin(), tauFronts.end(), f.id) == tauFronts.end())
            tauFronts.push_back(f.id);
    }
    const int tauIndependent = static_cast<int>(tauFronts.size());
    const double tauSpread = halfIqr(taus);
    if (tauIndependent >= kTauMinIndependent &&
        static_cast<int>(taus.size()) >= kTauMinIndependent) {
        const double tauMs = median(taus);
        // Physical floor: a plant that needed >=50 ms to begin moving cannot
        // settle in less than two control periods.  Reject honestly — never
        // replace the measurement with a "known good" 60/225 ms value.
        if (applyPhysicalFloorGuard(m_result.tauMs, m_sink, tauMs, dtMs,
                                    m_result.delayMs.value)) {
            // Guard already published the warning and the fitted-only field.
        } else {
            m_result.tauMs.set(tauMs, true, static_cast<int>(taus.size()),
                "median log-slope fits R^2>=0.60: " + std::to_string(taus.size()) +
                " windows / " + std::to_string(tauIndependent) +
                " independent fronts with unique step ids,"
                " half-IQR=" + std::to_string(tauSpread) + " ms");
            m_result.tauMs.method = "median log-slope speed fit, multi-window per front";
            m_result.tauMs.repeatCount = tauIndependent;
            m_result.tauMs.spread = tauSpread;
            m_result.tauMs.confidence = std::min(1.0,
                tauIndependent / static_cast<double>(kTauMinIndependent * 2));
        }
    } else {
        m_result.tauMs.fit(60.0, "only " + std::to_string(taus.size()) + " fit(s) from " +
            std::to_string(tauIndependent) + " fronts (<" +
            std::to_string(kTauMinIndependent) + " independent estimates); do not certify");
    }

    // resonance: >=3 zero crossings + >=2 peaks of the detrended speed.
    std::vector<double> zetas, wns;
    for (const Edge &e : edges) {
        const int a = std::max(1, e.i - 2);
        const int b = std::min(e.i + 24, n - 1);
        if (b - a < 11) continue;
        std::vector<double> v;
        for (int k = a; k < b; ++k) v.push_back(e.axis == 0 ? vy[k] : vp[k]);
        const auto trend = movingAverage(v, 4);
        std::vector<double> resid;
        for (size_t k = 0; k < v.size(); ++k) resid.push_back(v[k] - trend[k]);
        std::vector<int> cross;
        for (size_t k = 1; k < resid.size(); ++k)
            if (resid[k - 1] * resid[k] < 0) cross.push_back(static_cast<int>(k));
        if (static_cast<int>(cross.size()) < kResMinCrossings) continue;
        std::vector<double> intervals;
        for (size_t k = 1; k < cross.size(); ++k)
            intervals.push_back((cross[k] - cross[k - 1]) * dtMs);
        const double periodMs = 2.0 * median(intervals);
        std::vector<double> peaks;
        for (size_t k = 1; k < cross.size(); ++k) {
            double p = 0;
            for (int j = cross[k - 1]; j <= cross[k]; ++j)
                p = std::max(p, std::fabs(resid[j]));
            if (p > 0) peaks.push_back(p);
        }
        if (static_cast<int>(peaks.size()) < kResMinPeaks || !(periodMs > 0)) continue;
        std::vector<std::pair<double,double>> pts;
        for (size_t k = 0; k < peaks.size(); ++k)
            pts.emplace_back(static_cast<double>(k), std::log(peaks[k]));
        const auto fit = linreg(pts);
        const double delta = fit.ok ? -2.0 * fit.slope : 0.0;
        if (!(delta > 0)) continue;
        zetas.push_back(delta / std::sqrt(4.0 * kPi * kPi + delta * delta));
        wns.push_back(2.0 * kPi / (periodMs / 1000.0));
    }
    if (!zetas.empty()) {
        m_result.zeta.set(median(zetas), true, static_cast<int>(zetas.size()),
                          "log decrement from >=3 crossings / >=2 peaks");
        m_result.resHz.set(median(wns) / (2.0 * M_PI), true,
                           static_cast<int>(wns.size()),
                           "zero-crossing period of detrended speed residual");
    }

    // Stationary Hold windows are kept IDENTICAL to identify.py: |rate| <
    // 0.01 deg/s, >=10 samples, |cmd| <=3 deg/s, >=3 groups.  The threshold
    // is NOT lowered — these windows are simply not the primary bias source
    // any more, because with a real drift they are unreachable by definition.
    struct Group { double cy = 0, cp = 0; };
    std::vector<Group> quiet;
    int run = 0;
    double sy = 0, sp = 0;
    auto flush = [&]() {
        if (run >= kBiasMinSamples) {
            quiet.push_back({sy / run, sp / run});
        }
        run = 0; sy = sp = 0;
    };
    for (int i = 1; i < n; ++i) {
        const double rateY = (s[i].yaw - s[i - 1].yaw) / dtS;
        const double rateP = (s[i].pitch - s[i - 1].pitch) / dtS;
        if (std::fabs(rateY) < kBiasRateMax && std::fabs(rateP) < kBiasRateMax) {
            ++run; sy += s[i].cmdYaw; sp += s[i].cmdPitch;
        } else flush();
    }
    flush();
    std::vector<double> by, bp;
    for (const auto &g : quiet)
        if (std::fabs(g.cy) <= kBiasCmdMax && std::fabs(g.cp) <= kBiasCmdMax) {
            by.push_back(g.cy); bp.push_back(g.cp);
        }

    // Drift: robust estimator on the last 10 s of the zero-command P0 window.
    // Ten independent 1 s windows with a spread below 50 % of the median are
    // required.  No LS R^2 is used: R^2=0.039 on the board was an honest
    // rejection of a regression distorted by a few bad frames, not evidence of
    // zero drift.
    std::int64_t p0LastMs = 0;
    for (const Record &r : s)
        if (r.phase == Phase::P0_IDLE) p0LastMs = r.tMs;
    std::vector<std::pair<std::int64_t, double>> driftYawPts, driftPitchPts;
    for (const Record &r : s) {
        if (r.phase != Phase::P0_IDLE || p0LastMs <= 0) continue;
        if (p0LastMs - r.tMs > kDriftWindowMs) continue;
        if (std::fabs(r.cmdYaw) > kBiasCmdMax || std::fabs(r.cmdPitch) > kBiasCmdMax)
            continue;
        driftYawPts.emplace_back(r.tMs, r.yaw);
        driftPitchPts.emplace_back(r.tMs, r.pitch);
    }
    const TrendEstimate dy = estimateRobustTrend(driftYawPts, kDriftWindowStepMs,
        kDriftIncrementMs, kDriftMinWindows, kDriftMaxSpreadFraction);
    const TrendEstimate dp = estimateRobustTrend(driftPitchPts, kDriftWindowStepMs,
        kDriftIncrementMs, kDriftMinWindows, kDriftMaxSpreadFraction);
    auto writeDrift = [](Field &f, const TrendEstimate &e) {
        if (!e.ok) {
            f.fit(0.0, "P0 robust drift: " + e.detail);
            f.method = "median >=1 s increment + Theil-Sen windows (not certified)";
            f.repeatCount = e.windows;
            f.spread = e.spread;
            f.confidence = 0.0;
            return;
        }
        f.set(e.slopePerS, true, e.windows, "P0 robust drift: " + e.detail);
        f.method = "median >=1 s increments + Theil-Sen median pairwise slopes,"
                   " independent 1 s windows, MAD noise reported separately";
        f.repeatCount = e.windows;
        f.spread = e.spread;
        f.confidence = std::min(1.0,
            e.windows / static_cast<double>(kDriftMinWindows * 2));
    };
    writeDrift(m_result.driftYawDegS, dy);
    writeDrift(m_result.driftPitchDegS, dp);
    // Explicit provenance for the 10 s drift budget and the real window count:
    // the certifying chain needs >=10 independent 1 s windows on BOTH axes.
    if (m_sink) m_sink->log("info", "[ID] DRIFT filter=" +
        std::to_string(kDriftWindowMs) + " ms, step=" +
        std::to_string(kDriftWindowStepMs) + " ms, minWindows=" +
        std::to_string(kDriftMinWindows) + ", yawWindows=" +
        std::to_string(dy.windows) + ", pitchWindows=" +
        std::to_string(dp.windows) + (dy.ok && dp.ok ? " (certified)" :
        " (not certified)"));

    // Bias is the WIRE COMMAND that cancels the measured drift:
    //     wire = adapter_command + bias,  bias = -drift.
    // This is a real measurement chain (P0 angle stream -> drift -> wire
    // compensation), not a fitted value presented as measured. The untouched
    // Hold-window estimator remains an honest fallback when drift cannot be
    // certified but stationary windows really exist.
    auto writeBias = [](Field &f, const TrendEstimate &e,
                        const std::vector<double> &hold, double fitted) {
        if (e.ok) {
            f.set(-e.slopePerS, true, e.windows,
                  "wire command compensating measured P0 drift: bias = -(" +
                  std::to_string(e.slopePerS) + " deg/s); " + e.detail);
            f.method = "bias = -measured P0 drift (median >=1 s increment + Theil-Sen)";
            f.repeatCount = e.windows;
            f.spread = e.spread;
            f.confidence = std::min(1.0,
                e.windows / static_cast<double>(kDriftMinWindows * 2));
        } else if (static_cast<int>(hold.size()) >= kBiasMinGroups) {
            f.set(median(hold), true, static_cast<int>(hold.size()),
                  "stationary Hold windows (rate<0.01 deg/s, >=10 samples;"
                  " threshold NOT lowered)");
            f.method = "median command in stationary Hold windows";
            f.repeatCount = static_cast<int>(hold.size());
            f.spread = halfIqr(hold);
            f.confidence = std::min(1.0, hold.size() / 6.0);
        } else {
            f.fit(fitted, "no measured P0 drift to compensate (bias = -drift);"
                  " no stationary Hold window at rate<0.01 deg/s");
            f.method.clear();
            f.repeatCount = 0;
            f.spread = 0.0;
            f.confidence = 0.0;
        }
    };
    writeBias(m_result.biasYaw, dy, by, 0.627131);
    writeBias(m_result.biasPitch, dp, bp, -0.307684);

    // angle STATUS increment: smallest repeatable |delta angle| between
    // consecutive control ticks on the float32 STATUS ring. This is NOT the
    // identify.py encoder-quantum estimator: identify.py reads the 6-digit
    // TEXTUAL [PATH] angle, whereas here we see float32 STATUS frames during an
    // excitation sweep (availability-jitter limited). Keep the histogram >=80%
    // algorithm but publish it under its honest observable name.
    std::vector<int> diffsU;
    for (int i = 1; i < n; ++i) {
        for (int ax = 0; ax < 2; ++ax) {
            const double a = ax ? s[i - 1].pitch : s[i - 1].yaw;
            const double b = ax ? s[i].pitch : s[i].yaw;
            if (b != a) diffsU.push_back(static_cast<int>(std::lround(std::fabs(b - a) * 1e6)));
        }
    }
    if (!diffsU.empty()) {
        std::vector<int> bins = diffsU;
        std::sort(bins.begin(), bins.end());
        bins.erase(std::unique(bins.begin(), bins.end()), bins.end());
        int chosen = 0;
        for (int b : bins) {
            if (std::count(diffsU.begin(), diffsU.end(), b) < kQuantMinHits) continue;
            int explained = 0;
            for (int d : diffsU) {
                const int k = std::lround(static_cast<double>(d) / b);
                if (k >= 1 && std::fabs(d - k * b) <=
                    0.5 * k * kPrintResUdeg + 0.5 * b) ++explained;
            }
            if (explained >= kQuantMinFrac * static_cast<int>(diffsU.size())) {
                chosen = b; break;
            }
        }
        if (chosen > 0) {
            std::vector<double> singles;
            for (int d : diffsU) if (d <= 1.5 * chosen) singles.push_back(d / 1e6);
            if (static_cast<int>(singles.size()) >= kQuantMinHits) {
                m_result.quantDeg.set(median(singles), true,
                                      static_cast<int>(diffsU.size()),
                                      kStatusIncrementReason);
                m_result.quantDeg.method = kStatusIncrementMethod;
                m_result.quantDeg.repeatCount = static_cast<int>(singles.size());
                m_result.quantDeg.spread = halfIqr(singles);
                m_result.quantDeg.confidence = std::min(1.0,
                    static_cast<double>(singles.size()) / (kQuantMinHits * 10));
            }
        }
    }

    // SECOND estimator of the SAME in-service observable. We never pick the
    // "nicer" of the two: both are published with method labels, and a >2x
    // disagreement is reported as a warning. This is the median of the smallest
    // cluster of nonzero |delta angle| (anchored at the 5th percentile, ignoring
    // float32 print noise) — unlike the histogram>=80% bin it is not biased by
    // fast motion steps. Both are STATUS-frame angle increments, NOT the R26
    // encoder quantum.
    std::vector<double> nonzero;
    nonzero.reserve(diffsU.size());
    for (int dU : diffsU) {
        const double d = dU / 1e6;
        if (d > kQuantNoiseFloorDeg) nonzero.push_back(d);
    }
    if (static_cast<int>(nonzero.size()) >= kQuantMinHits) {
        const double anchor = quantile(nonzero, 0.05);
        std::vector<double> smallCluster;
        for (double d : nonzero)
            if (d >= 0.5 * anchor && d <= 1.5 * anchor) smallCluster.push_back(d);
        if (static_cast<int>(smallCluster.size()) >= kQuantMinHits) {
            const double alt = median(smallCluster);
            m_result.quantDegAlt.set(alt, true, static_cast<int>(smallCluster.size()),
                "median small nonzero |delta angle| cluster, anchor=" +
                std::to_string(anchor) + " deg - STATUS-frame angle increment during"
                " P0-P3 excitation, NOT encoder quantum (float noise below " +
                std::to_string(kQuantNoiseFloorDeg) + " deg ignored)");
            m_result.quantDegAlt.method = kStatusIncrementAltMethod;
            m_result.quantDegAlt.repeatCount = static_cast<int>(smallCluster.size());
            m_result.quantDegAlt.spread = halfIqr(smallCluster);
            m_result.quantDegAlt.confidence = std::min(1.0,
                static_cast<double>(smallCluster.size()) / nonzero.size());
        } else {
            m_result.quantDegAlt.fit(0.00067,
                "fewer than " + std::to_string(kQuantMinHits) +
                " nonzero differences in the small cluster around " +
                std::to_string(anchor) + " deg");
        }
    }
    if (m_result.quantDeg.valid && m_result.quantDegAlt.valid && m_sink) {
        const double a = m_result.quantDeg.value, b = m_result.quantDegAlt.value;
        const double ratio = std::max(a, b) / std::max(1e-12, std::min(a, b));
        if (ratio > kQuantRatioWarn) {
            m_sink->log("warning", "[PLATFORM_ID] STATUS angle-increment methods disagree by " +
                std::to_string(ratio) + "x: histogram80=" + std::to_string(a) +
                " deg vs medianSmall=" + std::to_string(b) +
                " deg (both are STATUS-frame increments, NOT the R26 encoder quantum;"
                " both kept, none silently chosen)");
        }
    }

    // direction: response sign matches the ISSUED front command in >=6 edges,
    // and ALL compared edges must agree.  The response is read from the fresh
    // [GSP] angle source — the same one that chose the step direction.  With
    // ~1 Hz availability the first change may land up to two frames later, so
    // the observation window follows the measured availability; the 6/6 gate
    // itself is unchanged.
    const double dirWindowMs = std::min(3000.0,
        std::max(240.0, 2.0 * m_telMedianMs + 2.0 * dtMs));
    const int dirWindow = std::max(12, static_cast<int>(std::ceil(dirWindowMs / dtMs)));
    const int stepWindowTicks = stepHighTicks() + kRiseTick;
    int dirOk = 0;
    for (size_t ei = 0; ei < edges.size(); ++ei) {
        const Edge &e = edges[ei];
        // The sign belongs to THIS FRONT.step — never borrow the response of
        // the next (possibly sign-flipped) step.
        int jEnd = std::min(n, e.i + std::min(dirWindow, stepWindowTicks));
        for (size_t k = ei + 1; k < edges.size(); ++k) {
            if (edges[k].step == e.step) continue;
            jEnd = std::min(jEnd, edges[k].i);
            break;
        }
        double prev = 0.0;
        bool havePrev = false;
        for (int k = e.i - 1; k >= 0; --k) {
            if (!s[k].telValid) continue;
            prev = e.axis == 0 ? s[k].telYaw : s[k].telPitch;
            havePrev = true;
            break;
        }
        if (!havePrev) continue;
        for (int j = e.i; j < jEnd; ++j) {
            if (!s[j].telValid) continue;
            const double now = e.axis == 0 ? s[j].telYaw : s[j].telPitch;
            if (std::fabs(now - prev) > sigThr) {
                if ((now - prev) * e.sign > 0.0) ++dirOk;
                break;
            }
        }
    }
    if (dirOk >= kDirMinEdges && dirOk == static_cast<int>(edges.size()))
        m_result.dir.set(1.0, true, dirOk,
                         "angle response sign from [GSP] telemetry matches issued"
                         " front command in >=6/6 edges; window=" +
                         std::to_string(dirWindowMs) + " ms");

    // crossCoupling: P2 single-axis steps.  Step indices are recorded per
    // sample, so the estimator is independent of ring position / dropped
    // samples.  Two windows per step (early and late in the high interval)
    // and 6 steps ⇒ ≥3 independent estimates required to certify.
    auto stepIndices = [&](Phase phase, int step) {
        std::vector<int> idx;
        for (int i = 0; i < n; ++i)
            if (s[i].phase == phase && s[i].step == step) idx.push_back(i);
        return idx;
    };
    struct CrossFit { double ratio; int step, window; };
    std::vector<CrossFit> crossFits;
    for (int step = 0; step < kP2Steps; ++step) {
        const std::vector<int> idx = stepIndices(Phase::P2_SINGLE_AXIS, step);
        for (int shift : {0, 4}) {
            const int lo = kRiseTick + 2 + shift,
                      hi = kRiseTick + stepHighTicks() - 1;
            if (static_cast<int>(idx.size()) <= hi) continue;
            std::vector<double> driven, other;
            for (int k = lo; k <= hi; ++k) {
                const int i = idx[k];
                if (step % 2 == 0) {
                    driven.push_back(vy[i]); other.push_back(vp[i]);
                } else {
                    driven.push_back(vp[i]); other.push_back(vy[i]);
                }
            }
            const double d = median(driven), o = median(other);
            if (std::fabs(d) > 1.0)
                crossFits.push_back({std::fabs(o / d), step, shift});
        }
    }
    std::vector<int> crossSteps;
    std::vector<double> coupling;
    for (const auto &f : crossFits) {
        coupling.push_back(f.ratio);
        if (std::find(crossSteps.begin(), crossSteps.end(), f.step) == crossSteps.end())
            crossSteps.push_back(f.step);
    }
    const int crossIndependent = static_cast<int>(crossSteps.size());
    const double crossSpread = halfIqr(coupling);
    if (crossIndependent >= kCrossMinIndependent &&
        static_cast<int>(coupling.size()) >= kCrossMinIndependent) {
        m_result.crossCoupling.set(median(coupling), true,
            static_cast<int>(coupling.size()),
            "P2 single-axis steps: median cross/driven speed ratio; " +
            std::to_string(coupling.size()) + " windows / " +
            std::to_string(crossIndependent) + " steps, half-IQR=" +
            std::to_string(crossSpread));
        m_result.crossCoupling.method =
            "P2 cross/driven speed ratio, 2 windows per step";
        m_result.crossCoupling.repeatCount = crossIndependent;
        m_result.crossCoupling.spread = crossSpread;
        m_result.crossCoupling.confidence = std::min(1.0,
            crossIndependent / static_cast<double>(kCrossMinIndependent * 2));
    } else {
        m_result.crossCoupling.fit(0.0,
            "only " + std::to_string(coupling.size()) + " ratio(s) from " +
            std::to_string(crossIndependent) + " P2 steps (<" +
            std::to_string(kCrossMinIndependent) + " independent estimates)");
    }

    // vmax: only a genuine SPEED PLATEAU inside the safe corridor counts.
    // The P3 windows above become REAL PlatformVmaxAttempt observations (held
    // setpoint, attained speed, monotonic motion, remaining corridor). Agent
    // B's evaluatePlatformVmax() makes the decision — its >=5-window, >=1 s
    // hold, flat-speed and corridor gates are NOT re-implemented or relaxed.
    if (!m_hardwareLimit) {
        std::vector<PlatformVmaxAttempt> attempts;
        const double holdMs = p3HighTicks() * dtMs;
        for (int step = 0; step < kP3Steps; ++step) {
            const std::vector<int> idx = stepIndices(Phase::P3_VMAX, step);
            const int lo = kRiseTick + 2,
                      hi = kRiseTick + p3HighTicks() - 1;
            if (static_cast<int>(idx.size()) <= hi) continue;
            std::vector<double> v;
            for (int k = lo; k <= hi; ++k) v.push_back(vy[idx[k]]);
            const double cmd = kVmaxLadder[step];
            const double da = s[idx[hi]].yaw - s[idx[lo]].yaw;
            int sameSign = 0, moved = 0;
            for (int k = lo + 1; k <= hi; ++k) {
                const double d = s[idx[k]].yaw - s[idx[k - 1]].yaw;
                if (std::fabs(d) <= kFreezeDeg) continue;
                ++moved;
                if (d * cmd > 0) ++sameSign;
            }
            const bool monotonic = da * cmd > kFreezeDeg &&
                                   moved >= 3 && sameSign >= 0.7 * moved;
            // Remaining room in the direction actually commanded. A platform
            // sitting on a mechanical stop is NOT a speed plateau.
            const double yaw = s[idx[hi]].yaw;
            const double room = cmd > 0 ? kYawMax - yaw : yaw - kYawMin;
            PlatformVmaxAttempt a;
            a.cmdDegS = std::fabs(cmd);
            a.attainedDegS = std::fabs(median(v));
            a.monotonic = monotonic;
            a.nearStop = room < kCorridorDeg;
            a.holdMs = holdMs;
            a.corridorDeg = room;
            attempts.push_back(a);
        }

        const PlatformVmaxPlateau plateau = evaluatePlatformVmax(attempts, kSafeVmax);
        if (!m_baseline.externalVmaxValid && plateau.valid) {
            m_result.vmaxDegS.set(plateau.valueDegS, true, plateau.windows,
                plateau.reason, "in-service P3 windows via evaluatePlatformVmax");
            m_result.vmaxDegS.method = plateau.method;
            m_result.vmaxDegS.repeatCount = plateau.windows;
            m_result.vmaxDegS.spread = plateau.spreadDegS;
            m_result.vmaxDegS.confidence = std::min(1.0, plateau.windows / 6.0);
        } else if (!m_baseline.externalVmaxValid) {
            // The fitted default stays fitted: a failing plateau gate is never
            // presented as a certified measurement.
            m_result.vmaxDegS.reason = plateau.reason;
        }
        // Diagnostic ONLY: an attained speed is not a certified vmax.
        if (plateau.lowerBoundN > 0) {
            std::vector<double> attained;
            for (const auto &a : attempts)
                if (a.monotonic && !a.nearStop) attained.push_back(a.attainedDegS);
            m_result.vmaxLowerBound.hasValue = true;
            m_result.vmaxLowerBound.value = plateau.lowerBoundDegS;
            m_result.vmaxLowerBound.valid = false;
            m_result.vmaxLowerBound.measured = true;
            m_result.vmaxLowerBound.fitted = false;
            m_result.vmaxLowerBound.certified = false;
            m_result.vmaxLowerBound.n = plateau.lowerBoundN;
            m_result.vmaxLowerBound.method =
                "evaluatePlatformVmax: max attained speed in clean P3 windows";
            m_result.vmaxLowerBound.repeatCount = plateau.lowerBoundN;
            m_result.vmaxLowerBound.spread = halfIqr(attained);
            m_result.vmaxLowerBound.confidence =
                std::min(1.0, plateau.lowerBoundN / static_cast<double>(kP3Steps));
            m_result.vmaxLowerBound.reason =
                "attained speed " + std::to_string(plateau.lowerBoundDegS) +
                (plateau.valid
                 ? " deg/s (diagnostic lower bound; certified plateau published separately)"
                 : " deg/s (lower bound only; no certified plateau)");
            m_result.vmaxLowerBound.source =
                "in-service P3 excitation (uncertified lower bound)";
        }
        if (m_baseline.externalVmaxValid) {
            m_result.vmaxDegS.set(m_baseline.externalVmaxDegS, true, 0,
                "measured by the parallel limits agent; P3 excitation skipped",
                "external agent measurement via PlatformModel.VmaxDegS");
        }
    }

    // Additional stop observations: publish only REAL plateaus. These Fields
    // are NOT in the mandatory `certifiable` conjunction below.
    publishPitchStops();

    if (m_p1Historical) {
        m_result.historical = true;
        for (Field *f : {&m_result.dtMs, &m_result.quantDeg, &m_result.quantDegAlt,
                         &m_result.delayMs, &m_result.tauMs, &m_result.resHz,
                         &m_result.zeta, &m_result.biasYaw, &m_result.biasPitch,
                         &m_result.driftYawDegS, &m_result.driftPitchDegS,
                         &m_result.crossCoupling, &m_result.dir, &m_result.vmaxDegS,
                         &m_result.statusPollMs, &m_result.statusReplyMs,
                         &m_result.pitchStopPosDeg, &m_result.pitchStopNegDeg}) {
            f->valid = false; f->measured = false; f->fitted = true;
            f->reason = "historical log / old slew units: values are diagnostics only";
        }
    }
}

void PlatformIdentifier::finalize()
{
    if (m_result.generatedUtc.empty()) {
        std::time_t now = std::time(nullptr);
        std::tm utc{};
        gmtime_r(&now, &utc);
        char buf[40] = {};
        std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &utc);
        m_result.generatedUtc = buf;
    }
    estimateAll();

    // STATUS timing comes from the daemon's internal frame markers (no UART
    // trace, no qInfo).  The sink supplies a summary; the identifier never
    // guesses these values from config defaults.
    Sink::StatusTiming st;
    const bool haveStatus = m_sink && m_sink->statusTiming(st);
    if (haveStatus && st.pollN >= kStatusMinPolls && st.pollMs > 0.0 &&
        st.pollMs < kStatusMaxGapMs) {
        m_result.statusPollMs.set(st.pollMs, true, st.pollN,
            std::string("statusGapInternalMs: median gap of ") + std::to_string(st.pollN) +
            " internal STATUS markers; spread=" + std::to_string(st.pollSpreadMs) +
            " ms — different quantity from R26 statusPollMs (UART TX interval)");
        m_result.statusPollMs.method = st.method.empty()
            ? "median gap of internal STATUS RX markers (statusGapInternalMs proxy)"
            : st.method;
        m_result.statusPollMs.repeatCount = st.pollN;
        m_result.statusPollMs.spread = st.pollSpreadMs;
        m_result.statusPollMs.confidence = std::min(1.0,
            st.pollN / static_cast<double>(kStatusMinPolls * 2));
    } else {
        m_result.statusPollMs.fit(16.0, haveStatus
            ? "only " + std::to_string(st.pollN) + " internal STATUS frames (<" +
              std::to_string(kStatusMinPolls) + ")"
            : "no internal STATUS timing markers in the daemon");
    }
    if (haveStatus && st.replyN >= kStatusMinReplies && st.replyMs > 0.0 &&
        st.replyMs < kStatusMaxGapMs) {
        m_result.statusReplyMs.set(st.replyMs, true, st.replyN,
            std::string("statusReplyProxyMs: median first angle change after an ") +
            "internal STATUS marker, " + std::to_string(st.replyN) +
            " pairs; spread=" + std::to_string(st.replySpreadMs) +
            " ms — reply + mechanical lag, not the R26 statusReplyMs");
        m_result.statusReplyMs.method = st.method.empty()
            ? "median first angle change after STATUS (statusReplyProxyMs = reply + mechanical lag)"
            : st.method;
        m_result.statusReplyMs.repeatCount = st.replyN;
        m_result.statusReplyMs.spread = st.replySpreadMs;
        m_result.statusReplyMs.confidence = std::min(1.0,
            st.replyN / static_cast<double>(kStatusMinReplies * 2));
    } else {
        m_result.statusReplyMs.fit(16.0, haveStatus
            ? "only " + std::to_string(st.replyN) + " STATUS/reply pairs (<" +
              std::to_string(kStatusMinReplies) + ")"
            : "no internal STATUS timing markers in the daemon");
    }
    if (m_p1Historical) {
        for (Field *f : {&m_result.statusPollMs, &m_result.statusReplyMs}) {
            f->valid = false; f->measured = false; f->fitted = true;
            f->reason = "historical log / old slew units: values are diagnostics only";
        }
    }

    // accelDegS2 / slewDegS / aReal: REAL measurements from agent B's native
    // STATUS estimator. Only axes that passed the estimator's own gates
    // (fronts>=3, half-IQR, R²) contribute; their numbers are copied verbatim.
    // No 100 Hz RX requirement: aReal is the low-frequency ramp component of
    // the 62 Hz STATUS ring.
    const PlatformMotionEstimate my = m_sink ? m_sink->motionEstimate(0)
                                             : PlatformMotionEstimate{};
    const PlatformMotionEstimate mp = m_sink ? m_sink->motionEstimate(1)
                                             : PlatformMotionEstimate{};
    const bool motionOk = my.valid || mp.valid;
    if (motionOk) {
        auto value = [&](double PlatformMotionEstimate::*m) {
            if (my.valid && mp.valid) return 0.5 * (my.*m + mp.*m);
            return (my.valid ? my : mp).*m;
        };
        const int fronts = (my.valid ? my.fronts : 0) + (mp.valid ? mp.fronts : 0);
        const double spread = std::max(my.valid ? my.spread : 0.0,
                                       mp.valid ? mp.spread : 0.0);
        const double confidence = std::min(my.valid ? my.confidence : 1.0,
                                           mp.valid ? mp.confidence : 1.0);
        const std::string method = (my.valid && mp.valid)
            ? std::string("median of yaw/pitch: ") + my.method
            : (my.valid ? my.method : mp.method);
        const std::string reason =
            std::string("native 62 Hz STATUS ramp estimate (agent B): yaw[") +
            (my.valid ? my.reason : std::string("no certified estimate")) +
            "] pitch[" + (mp.valid ? mp.reason : std::string("no certified estimate")) + "]";
        auto publish = [&](Field &f, double v) {
            f.set(v, true, fronts, reason,
                  "native 62 Hz STATUS motion ring (agent B) via Sink::motionEstimate");
            f.method = method;
            f.repeatCount = fronts;
            f.spread = spread;
            f.confidence = confidence;
        };
        publish(m_result.accelDegS2, value(&PlatformMotionEstimate::accelDegS2));
        publish(m_result.slewDegS,   value(&PlatformMotionEstimate::slewDegS));
        publish(m_result.aReal,      value(&PlatformMotionEstimate::aRealDegS2));
    } else {
        // Estimator rejected the run: keep the explicit fitted defaults, and
        // publish WHY (never a "nice" number presented as measured).
        const std::string why = std::string("native STATUS ramp estimator: yaw[") +
            my.reason + "] pitch[" + mp.reason + "]";
        m_result.accelDegS2.reason = why;
        m_result.slewDegS.reason = why;
        m_result.aReal.reason = why;
    }

    const bool certifiable = m_result.dtMs.valid && m_result.quantDeg.valid &&
        m_result.delayMs.valid && m_result.tauMs.valid && m_result.resHz.valid &&
        m_result.zeta.valid && m_result.biasYaw.valid && m_result.biasPitch.valid &&
        m_result.driftYawDegS.valid && m_result.driftPitchDegS.valid &&
        m_result.statusPollMs.valid && m_result.statusReplyMs.valid &&
        m_result.crossCoupling.valid && m_result.dir.valid && m_result.vmaxDegS.valid &&
        m_result.accelDegS2.valid && m_result.slewDegS.valid && m_result.aReal.valid;
    m_result.valid = certifiable && !m_aborted && !m_hardwareLimit && !m_p1Historical;
    m_result.reason = m_result.valid ? "all certifiable fields measured honestly"
                    : (m_aborted ? m_abortReason
                                 : "some fields could not be measured; fitted values kept");
    // Honest mirror, no longer a hard-coded false and no RX>=100 Hz gate.
    m_result.aRealCertified = m_result.aReal.valid;
}

void PlatformIdentifier::finish(bool aborted, const std::string &reason)
{
    if (!m_running) return;
    if (aborted && !m_aborted) {
        m_aborted = true;
        m_abortReason = reason;
        addEvent(reason.c_str(), m_expectedYaw, m_centerYaw);
    }
    const bool wasArmed = m_armed;
    // RAII guard is the FINALLY: baseline limits + zero speed on every path.
    if (m_guard.active && m_sink) {
        m_sink->zeroSpeed();
        m_sink->restoreLimits(m_baseline);
        m_guard.active = false;
        m_sink->log("info", "[RESTORE_LIMITS] baseline outLim=" +
            std::to_string(m_baseline.outLimYaw) + "/" +
            std::to_string(m_baseline.outLimPitch) +
            " slew=" + std::to_string(m_baseline.slewLimit));
    }
    m_armed = false;
    finalize();
    if (!aborted && wasArmed) {
        const std::string path = m_workDir.empty() ? std::string("platform_model.json")
                               : (m_workDir + "/platform_model.json");
        if (!writeJson(path) && m_sink)
            m_sink->log("warning", "[PLATFORM_ID] cannot write " + path);
    }
    m_phase = aborted ? Phase::ABORTED : Phase::DONE;
    m_running = false;
    if (m_sink) m_sink->log(aborted ? "warning" : "info",
        std::string("[PLATFORM_ID] ") + (aborted ? "ABORTED" : "DONE") +
        " valid=" + (m_result.valid ? "true" : "false") +
        " reason=" + m_result.reason);
}

std::string PlatformIdentifier::json() const
{
    std::ostringstream os;
    os << "{\n  \"_meta\": {\n"
       << "    \"harness\": \"Software/src/app/gpf/platform_identifier.cpp\",\n"
       << "    \"source\": " << jsonString(m_result.source) << ",\n"
       << "    \"generatedUtc\": " << jsonString(m_result.generatedUtc) << ",\n"
       << "    \"protocol\": \"SET_LIMITS -> P0 -> P1 -> P2 -> P3 -> RESTORE_LIMITS -> SAVE\",\n"
       << "    \"aRealCertified\": " << (m_result.aRealCertified ? "true" : "false") << ",\n"
       << "    \"copyStep\": \"AUTOMATIC in-service measurement; no manual substitution\"\n"
       << "  },\n";
    // v3 schema: the in-service marker metrics are published under names that
    // say WHAT they measure. They are NOT aliased to R26 statusPollMs/status-
    // ReplyMs here — that would present different quantities as one field.
    const char *names[] = {"dtMs", "quantDeg", "delayMs", "tauMs", "resHz", "zeta",
        "biasYaw", "biasPitch", "crossCoupling", "dir", "vmaxDegS",
        "statusGapInternalMs", "statusReplyProxyMs",
        "accelDegS2", "slewDegS", "quantDegAlt", "driftYawDegS",
        "driftPitchDegS", "vmaxLowerBound", "aReal",
        "pitchStopPosDeg", "pitchStopNegDeg"};
    const Field *fields[] = {&m_result.dtMs, &m_result.quantDeg, &m_result.delayMs,
        &m_result.tauMs, &m_result.resHz, &m_result.zeta, &m_result.biasYaw,
        &m_result.biasPitch, &m_result.crossCoupling, &m_result.dir,
        &m_result.vmaxDegS, &m_result.statusPollMs, &m_result.statusReplyMs,
        &m_result.accelDegS2, &m_result.slewDegS, &m_result.quantDegAlt,
        &m_result.driftYawDegS, &m_result.driftPitchDegS,
        &m_result.vmaxLowerBound, &m_result.aReal,
        &m_result.pitchStopPosDeg, &m_result.pitchStopNegDeg};
    constexpr size_t kFieldCount = sizeof(names) / sizeof(names[0]);
    os << "  \"fields\": {\n";
    for (size_t i = 0; i < kFieldCount; ++i) {
        os << "    \"" << names[i] << "\": " << fieldJson(*fields[i]);
        os << (i + 1 == kFieldCount ? "\n" : ",\n");
    }
    os << "  },\n";
    // Quality report: per-field repeatability / spread / method / confidence.
    // The two legacy keys are ALIASES (marked aliasOf), not extra measurements.
    os << "  \"quality\": {\n";
    for (size_t i = 0; i < kFieldCount; ++i) {
        os << "    \"" << names[i] << "\": " << qualityJson(*fields[i]) << ",\n";
    }
    os << "    \"statusPollMs\": "
       << qualityAliasJson(m_result.statusPollMs, "statusGapInternalMs") << ",\n"
       << "    \"statusReplyMs\": "
       << qualityAliasJson(m_result.statusReplyMs, "statusReplyProxyMs") << "\n";
    os << "  },\n";
    // Aliases used by MODEL_PROVENANCE / model_round2.json consumers.
    // `angleStatusIncrementDeg` is the IN-SERVICE STATUS-frame |delta angle|.
    // It is deliberately NOT aliased to R26 `angleQuantDeg` (the 6-digit
    // textual encoder quantum): they are DIFFERENT observables, by the same
    // precedent as statusGapInternalMs / statusReplyProxyMs. Publishing this
    // value under the R26 name would invent a dual-measured conflict.
    os << "  \"aliases\": {\n"
       << "    \"dtS\": " << fieldJson(m_result.dtMs) << ",\n"
       << "    \"delayTicks\": " << fieldJson(m_result.delayMs) << ",\n"
       << "    \"rateTauS\": " << fieldJson(m_result.tauMs) << ",\n"
       << "    \"resonanceWn\": " << fieldJson(m_result.resHz) << ",\n"
       << "    \"resonanceZeta\": " << fieldJson(m_result.zeta) << ",\n"
       << "    \"biasYawDegS\": " << fieldJson(m_result.biasYaw) << ",\n"
       << "    \"biasPitchDegS\": " << fieldJson(m_result.biasPitch) << ",\n"
       << "    \"" << kStatusIncrementField << "\": " << fieldJson(m_result.quantDeg) << ",\n"
       << "    \"cmdLimitDegS\": " << fieldJson(m_result.vmaxDegS) << "\n"
       << "  },\n";
    os << "  \"events\": [";
    int count = 0;
    for (int i = 0; i < m_eventCount; ++i) {
        const Event &e = m_events[i];
        if (i) os << ",";
        os << "{\"tMs\":" << e.tMs << ",\"tick\":" << e.tick
           << ",\"samples\":" << e.samples << ",\"reason\":"
           << jsonString(e.reason) << ",\"cmd\":" << e.cmdDegS
           << ",\"angle\":" << e.angleDeg
           << ",\"angle_from_sink\":" << e.angleFromSink
           << ",\"angle_from_telemetry\":" << e.angleFromTelemetry
           << ",\"telemetry_valid\":" << (e.telemetryValid ? "true" : "false") << "}";
        ++count;
    }
    (void)count;
    os << "],\n  \"valid\": " << (m_result.valid ? "true" : "false")
       << ",\n  \"reason\": " << jsonString(m_result.reason) << "\n}\n";
    return os.str();
}

bool PlatformIdentifier::writeJson(const std::string &path) const
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f.good()) return false;
    const std::string data = json();
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    f.flush();
    return f.good();
}
