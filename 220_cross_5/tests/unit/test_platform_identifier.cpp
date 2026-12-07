// Host unit test for the REAL PlatformIdentifier + REAL SettingsManager.
// No board, no UART, no daemon event loop: deterministic stub sink and plant.
#include "gpf/platform_identifier.h"
#include "gpf/GyroPlatformHandler.h"
#include "settingsmanager.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QSettings>
#include <QDebug>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { \
    std::cerr << "FAIL " << __LINE__ << ": " << (msg) << std::endl; ++g_fail; \
} } while (0)

// ── Нативный STATUS-эстиматор accel/slew/a_real (62 Гц, без 100 Гц RX) ──
// Синтетический привод: линейный рамп до плато, затем 12.5 Гц пульсация и
// затухающий резонансный хвост. Угол квантуется 0.00067° как в STATUS-кадре.
struct MotionTraceCfg
{
    double dtMs = 1000.0 / 62.0;
    double rippleAmp = 0.35, rippleHz = 12.5;
    double tailAmp = 2.5, tailHz = 4.0, tailStartMs = 350.0, tailTauMs = 90.0;
    double quantum = 0.00067;
    bool   ripple = true, tail = true;
};

void appendMotionFront(const MotionTraceCfg &cfg,
                       std::vector<PlatformMotionSample> &out, double &angle,
                       std::int64_t t0, double accel, double plateau)
{
    const double rampMs = 1000.0 * plateau / accel;
    for (double age = -50.0; age <= 700.0; age += cfg.dtMs) {
        double v = 0.0;
        if (age >= 0.0) {
            v = (age <= rampMs) ? accel * age / 1000.0 : plateau;
            if (cfg.ripple)
                v += cfg.rippleAmp *
                     std::sin(2.0 * 3.141592653589793 * cfg.rippleHz *
                              static_cast<double>(t0 + age) / 1000.0);
            if (cfg.tail && age > cfg.tailStartMs)
                v += cfg.tailAmp *
                     std::exp(-(age - cfg.tailStartMs) / cfg.tailTauMs) *
                     std::sin(2.0 * 3.141592653589793 * cfg.tailHz *
                              (age - cfg.tailStartMs) / 1000.0);
        }
        angle += v * cfg.dtMs / 1000.0;
        out.push_back({static_cast<std::int64_t>(std::llround(
                           static_cast<double>(t0) + age)),
                       std::round(angle / cfg.quantum) * cfg.quantum});
    }
}

struct StubSink final : PlatformIdentifier::Sink
{
    bool     gate = true;
    bool     rx100 = false;
    bool     freezeAngle = false;          // sink (cached) angle stuck
    bool     freezeTelemetryAngle = false; // fresh [GSP] angle raw stuck
    bool     modeReady = true;              // STATUS/MODE 0xC1 confirmed
    std::uint8_t rawMode = 0xC1;            // 0x7E(126) = platform in transition
    bool     telemetryValid = true;
    // Repeated HOME_ZERO barrier: the base Sink defaults already model a host
    // stub parked at absolute (0,0); these knobs/counters let the barrier tests
    // reject a SETPOS and certify every return-to-zero between phases.
    int      homeZeroCommandCount = 0;
    bool     motorZeroCommandOk = true;
    bool     motorZeroReachedFlag = true;
    std::string motorZeroFailure = "STATUS zero not confirmed";
    int      homeZeroConfirmCount = 0;   // STATUS-confirmed (0,0) holds, one/barrier
    int      barrierTickCount = 0;       // control ticks in Phase::HOME_ZERO
    int      responseDelayMs = -1;  // >=0: угол начинает двигаться через N мс после фронта
    std::int64_t frontMs = -1;
    std::int64_t frontPitchMs = -1;
    std::int64_t firstFrontMs = -1;  // резонанс затухает от ПЕРВОГО фронта
    int      resetAfter = -1;   // >=0: inject one zero-wire tick after N high ticks
    std::int64_t clock = 1000;
    std::int64_t telemetryMs = 1000;
    PlatformIdentifier::LimitSnapshot baseline;
    PlatformIdentifier::LimitSnapshot applied, restored;
    int applyCount = 0, restoreCount = 0, zeroCount = 0, issueCount = 0;
    std::vector<std::string> logs;
    float pendingYaw = 0, pendingPitch = 0;
    float angleYaw = 0, anglePitch = 0;
    float telAngleYaw = 0, telAnglePitch = 0;
    float wireYaw = 0, wirePitch = 0;
    bool sawNegativePitchCmd = false; // evidence that a P2 pitch step was flipped
    std::vector<float> issuedYaw;      // all actually issued yaw setpoints, in order
    std::vector<float> delays;
    int delayIdx = 0;
    std::vector<float> speedHist, speedHistP;
    bool haveSavedVmax = false;
    double savedVmax = 0;
    // New estimator inputs: internal STATUS markers and a small real drift.
    bool provideStatusTiming = true;
    bool sparseTelemetry = false;       // [GSP] frame once per telemetryIntervalMs
    int  telemetryIntervalMs = 1000;
    // Only the [GSP] FRAME CADENCE is sparse: the angle value still follows the
    // plant, so direction/sign estimators see realistic ~1 Hz availability.
    int  telemetryAvailabilityMs = 0;
    int  telemetryFrameOffsetMs = 0;    // age of the latest frame at a control tick
    bool shortExcitationSteps = false;  // 25 ticks = 0.5 s, native angle stream only
    float telYawPerFrameDeg = 1.0f;     // real motion between sparse frames
    int  telemetryAgeMs = 0;            // >0: make telemetry deliberately stale
    double driftBiasYawDegS = 0.15, driftBiasPitchDegS = -0.08;
    // Board-like v6 impairments: the wire copy keeps the previous high level
    // through the issued zero gap, and STATUS angle jitters above the old
    // 0.02° wire-quiet gate. Fronts must still be unique and certifiable.
    bool staleWireHold = false;   // REPORTED wire copy holds the last high level
    float heldWireYaw = 0.0f;
    bool angleJitter = false;
    bool noPlateau = false;  // speed follows cmd instead of saturating
    // Synthetic mechanical pitch (TPV) stops: clamp BOTH angle sources at the
    // configured-envelope-like value while the safe sweep command keeps coming.
    // Off by default ⇒ no plateau, no measured stop field, existing tests intact.
    bool  pitchStopClamp = false;
    // Inside the ±60° safe sweep envelope and STILL not the config ±90:
    // the plateau angle must be published as measured, not the limit.
    float pitchStopPosDeg = 58.0f;
    float pitchStopNegDeg = -58.0f;
    // E2 regression: pin pitch on the ±90° hard stop and refuse to confirm
    // motor zero — the board failure at the P3 entry barrier.
    bool  simulateVerticalHardStop = false;
    int   hardStopAfterTicks = 0;
    float hardStopPitchDeg = -90.7f;
    bool  hardStopActive = false;
    int   plantTickCount = 0;
    float maxAbsPitch = 0.0f;   // safe-amplitude witness for the whole cycle
    std::vector<std::int64_t> statusFrames, angleChanges;
    // REAL agent-B estimator fed with the same deterministic 62 Hz STATUS
    // ramp trace used by the estimator unit test (5 fronts, ~40/~10 deg/s²).
    PlatformMotionEstimator motion;
    bool provideMotion = true;
    StubSink()
    {
        MotionTraceCfg cfg;
        double angle = 0.0;
        std::vector<PlatformMotionSample> trace;
        for (int i = 0; i < 5; ++i) {
            const std::int64_t t0 = 1000 + i * 1500 + 100;
            appendMotionFront(cfg, trace, angle, t0, 40.0, 10.0);
            motion.addCommand(t0, 10.0, 10.0);
        }
        for (const auto &s : trace) {
            motion.addAngle(0, s.tMs, s.deg);  // yaw (rawZ)
            motion.addAngle(1, s.tMs, s.deg);  // internal pitch (−rawX)
        }
    }
    PlatformMotionEstimate motionEstimate(int axis) const override
    {
        if (!provideMotion) return PlatformMotionEstimate{};
        return motion.estimate(axis == 0 ? 0 : 1);
    }

    bool canExcite() const override { return gate; }
    int  excitationStepTicks() const override { return shortExcitationSteps ? 25 : 0; }
    std::int64_t nowMs() const override { return clock; }
    bool rxTelemetry100Hz() const override { return rx100; }
    void limits(PlatformIdentifier::LimitSnapshot &out) const override {
        out = baseline;
        out.externalVmaxDegS = savedVmax;
        out.externalVmaxValid = haveSavedVmax;
    }
    void applyLimits(const PlatformIdentifier::LimitSnapshot &s) override {
        applied = s; ++applyCount;
    }
    void restoreLimits(const PlatformIdentifier::LimitSnapshot &b) override {
        restored = b; ++restoreCount;
    }
    void issueSpeed(float y, float p, bool) override {
        issuedYaw.push_back(y);
        if (p < -5.0f) sawNegativePitchCmd = true;
        if (std::fabs(y) > 5.0f && std::fabs(pendingYaw) <= 5.0f) {
            frontMs = clock;
            if (firstFrontMs < 0) firstFrontMs = clock;
        }
        if (std::fabs(p) > 5.0f && std::fabs(pendingPitch) <= 5.0f) frontPitchMs = clock;
        pendingYaw = y; pendingPitch = p; ++issueCount;
    }
    void zeroSpeed() override { ++zeroCount; pendingYaw = pendingPitch = 0; }
    void log(const char *, const std::string &m) override { logs.push_back(m); }

    bool gspStatusMode(std::uint8_t &mode, std::int64_t &tMs) const override {
        mode = rawMode; tMs = clock; return true;
    }
    bool gspStabilizationConfirmed() const override {
        return modeReady && rawMode == 0xC1;
    }
    bool goToMotorZero() override
    {
        ++homeZeroCommandCount;
        return motorZeroCommandOk;
    }
    bool motorZeroReached() override
    {
        if (hardStopActive) return false;  // SETPOS cannot recover from the stop
        if (motorZeroReachedFlag) ++homeZeroConfirmCount;
        return motorZeroReachedFlag;
    }
    std::string motorZeroFailureReason() const override { return motorZeroFailure; }
    bool telemetryAngle(float &y, float &p, std::int64_t &tMs) const override {
        if (!telemetryValid) return false;
        y = telAngleYaw; p = telAnglePitch;
        tMs = telemetryMs - telemetryAgeMs;
        if (sparseTelemetry && telemetryAgeMs == 0)
            tMs = 1000 + ((telemetryMs - 1000) / telemetryIntervalMs) * telemetryIntervalMs;
        if (telemetryAvailabilityMs > 0 && telemetryAgeMs == 0)
            tMs = 1000 + ((telemetryMs - 1000) / telemetryAvailabilityMs) *
                         telemetryAvailabilityMs - telemetryFrameOffsetMs;
        return true;
    }
    bool statusTiming(StatusTiming &out) const override {
        if (!provideStatusTiming || statusFrames.size() < 2) return false;
        std::vector<double> gaps, replies;
        for (size_t i = 1; i < statusFrames.size(); ++i) {
            const double gap = static_cast<double>(statusFrames[i] - statusFrames[i - 1]);
            if (gap <= 0 || gap >= 2000) continue;
            gaps.push_back(gap);
            for (std::int64_t ch : angleChanges) {
                if (ch > statusFrames[i - 1] && ch <= statusFrames[i]) {
                    replies.push_back(static_cast<double>(ch - statusFrames[i - 1]));
                    break;
                }
            }
        }
        auto med = [](std::vector<double> v) {
            if (v.empty()) return 0.0;
            std::sort(v.begin(), v.end());
            return v[v.size() / 2];
        };
        out.pollMs = med(gaps);
        out.replyMs = med(replies);
        out.pollN = static_cast<int>(gaps.size());
        out.replyN = static_cast<int>(replies.size());
        out.pollSpreadMs = 0.0;
        out.replySpreadMs = 0.0;
        out.method = "stub internal STATUS markers (RX gaps / angle-change pairs)";
        return !gaps.empty();
    }

    bool anyLogContains(const char *needle) const {
        for (const auto &s : logs) if (s.find(needle) != std::string::npos) return true;
        return false;
    }

    // Deterministic plant: first-order lag 0.35, decaying 8-tick resonance,
    // modeled speed plateau 8 °/s, 0.00067° angle quantization.
    void advancePlant()
    {
        const double dt = 0.020;
        ++plantTickCount;
        if (simulateVerticalHardStop && plantTickCount >= hardStopAfterTicks)
            hardStopActive = true;
        statusFrames.push_back(clock);
        const float prevYaw = angleYaw, prevPitch = anglePitch;
        delays.push_back(pendingYaw);
        const float cmd = delays[delayIdx++];
        wireYaw = cmd;
        if (staleWireHold && std::fabs(cmd) > 5.0f) heldWireYaw = cmd;
        if (resetAfter >= 0 && std::fabs(pendingYaw) > 5.0f) {
            if (resetAfter == 0) { wireYaw = 0.0f; resetAfter = -2; }
            else --resetAfter;
        }
        wirePitch = pendingPitch;
        static const double quantum = 0.00067;
        auto lag = [&](double target, std::vector<float> &hist, double amp,
                       std::int64_t axisFrontMs) {
            (void)axisFrontMs;
            // Резонанс живёт в early P1 и затухает от ПЕРВОГО фронта:
            // SETTLE занимает 5 с до excitation, отсчёт от clock-1000
            // убивал резонанс ещё до первого такта возбуждения.
            const double k = static_cast<double>(clock -
                (firstFrontMs > 0 ? firstFrontMs : 1000)) / 20.0;
            const double prev = hist.empty() ? 0.0 : hist.back();
            double v = prev + 0.35 * (target - prev);
            // Резонанс заметен в early P1, но полностью затухает к концу P1 —
            // иначе не бывает тихих окон для измерения bias.
            const double decay = (k < 180.0)
                ? std::exp(-k / 400.0)
                : std::exp(-180.0 / 400.0) * std::exp(-(k - 180.0) / 10.0);
            v += amp * std::sin(2.0 * 3.141592653589793 * k / 8.0) * decay;
            if (target == 0.0 && std::fabs(v) < 0.02) v = 0.0;
            hist.push_back(static_cast<float>(v));
            return v;
        };
        // Модельное плато 8 °/с: ступени P3 (7/10/13) выходят на него,
        // при этом команда остаётся ниже безопасного потолка 15 °/с.
        const double ty = noPlateau ? static_cast<double>(cmd)
                          : std::max(-8.0, std::min(8.0, static_cast<double>(cmd)));
        const double tp = std::max(-8.0, std::min(8.0,
                                   static_cast<double>(pendingPitch)));
        const double v = lag(ty, speedHist, 0.8, frontMs);
        const double vp = lag(tp, speedHistP, 0.4, frontPitchMs);
        // Отклик не может начаться раньше front+responseDelayMs (мёртвое время).
        const bool responded = responseDelayMs < 0 || frontMs < 0 ||
                               (clock - frontMs) >= responseDelayMs;
        // Два НЕЗАВИСИМЫХ источника угла — как в сервисе: кэш observe() и
        // свежая телеметрия [GSP] angle raw. Залипать могут по отдельности.
        if (!freezeAngle && responded) {
            angleYaw = static_cast<float>(std::round((angleYaw +
                       (v + driftBiasYawDegS) * dt) / quantum) * quantum);
            anglePitch = static_cast<float>(std::round((anglePitch +
                       (vp + driftBiasPitchDegS) * dt) / quantum) * quantum);
        }
        if (!freezeTelemetryAngle && responded) {
            telAngleYaw = static_cast<float>(std::round((telAngleYaw +
                          (v + driftBiasYawDegS) * dt) / quantum) * quantum);
            telAnglePitch = static_cast<float>(std::round((telAnglePitch +
                          (vp + driftBiasPitchDegS) * dt) / quantum) * quantum);
        }
        if (sparseTelemetry) {
            // Один [GSP] STATUS-кадр в секунду, угол реально едет ~1°/кадр.
            const std::int64_t frame = (clock - 1000) / telemetryIntervalMs;
            const float yaw = 100.0f + static_cast<float>(frame) * telYawPerFrameDeg;
            angleYaw = telAngleYaw = yaw;
            anglePitch = telAnglePitch = 0.0f;
        }
        if (pitchStopClamp) {
            // Continuing command + frozen angle at the stop: the observable
            // the identifier must recognise as a MEASURED vertical stop.
            anglePitch = std::max(pitchStopNegDeg,
                                  std::min(pitchStopPosDeg, anglePitch));
            telAnglePitch = std::max(pitchStopNegDeg,
                                     std::min(pitchStopPosDeg, telAnglePitch));
        }
        if (hardStopActive) {
            anglePitch = telAnglePitch = hardStopPitchDeg;
        }
        maxAbsPitch = std::max(maxAbsPitch,
                               std::max(std::fabs(anglePitch),
                                        std::fabs(telAnglePitch)));
        if (angleYaw != prevYaw || anglePitch != prevPitch)
            angleChanges.push_back(clock);
        if (angleJitter) {
            const float j = ((clock / 20) % 2 == 0) ? 0.03f : -0.03f;
            angleYaw += j; telAngleYaw += j;
            anglePitch += j; telAnglePitch += j;
        }
        telemetryMs = clock;
        clock += 20;
    }
};

PlatformIdentifier::LimitSnapshot goodBaseline()
{
    PlatformIdentifier::LimitSnapshot b{};
    b.outLimYaw = 20; b.outLimPitch = 20;
    b.iLimYaw = 1; b.iLimPitch = 1;
    b.slewLimit = 30;
    b.maxSpeed = 30; b.maxAccel = 200; b.maxJerk = 2000;
    b.stepMs = 20;
    b.useDtPid = true; b.useVelocityFF = true;
    b.valid = true;
    return b;
}

// setPhase() writes "[ID] phase=<name> tick=<n>" on every transition, so the
// real repeated HOME_ZERO barrier is verified from the identifier's own log.
std::vector<std::string> phaseTrace(const StubSink &sink)
{
    std::vector<std::string> out;
    const std::string key = "[ID] phase=";
    for (const auto &msg : sink.logs) {
        const size_t pos = msg.find(key);
        if (pos == std::string::npos) continue;
        const std::string rest = msg.substr(pos + key.size());
        const size_t end = rest.find(' ');
        out.push_back(rest.substr(0, end));
    }
    return out;
}

int firstPhaseIndex(const StubSink &sink, const char *name)
{
    const auto trace = phaseTrace(sink);
    for (size_t i = 0; i < trace.size(); ++i)
        if (trace[i] == name) return static_cast<int>(i);
    return -1;
}

bool barrierBetween(const StubSink &sink, const char *before, const char *after)
{
    bool seenBefore = false;
    for (const auto &p : phaseTrace(sink)) {
        if (!seenBefore) {
            if (p == before) seenBefore = true;
        } else if (p == "HOME_ZERO") {
            return true;
        } else if (p == after) {
            return false;
        }
    }
    return false;
}

// Phase markers from setPhase() interleaved with "STATUS zero confirmed"
// records, in the identifier's own log order. Only public observations are used.
std::vector<std::string> phaseAndZeroTrace(const StubSink &sink)
{
    std::vector<std::string> out;
    const std::string ph = "[ID] phase=";
    const std::string zero = "HOME_ZERO: motor position (0,0) confirmed";
    for (const auto &msg : sink.logs) {
        const size_t pos = msg.find(ph);
        if (pos != std::string::npos) {
            const std::string rest = msg.substr(pos + ph.size());
            const size_t end = rest.find(' ');
            out.push_back(rest.substr(0, end));
        } else if (msg.find(zero) != std::string::npos) {
            out.push_back("ZERO_CONFIRMED");
        }
    }
    return out;
}

// True only for an ADJACENT before → HOME_ZERO → confirmed zero → after run.
// "before" may itself be HOME_ZERO (the very first barrier before BUSY).
bool confirmedBarrierBetween(const StubSink &sink, const char *before,
                             const char *after)
{
    const auto seq = phaseAndZeroTrace(sink);
    for (size_t i = 0; i < seq.size(); ++i) {
        if (seq[i] != before) continue;
        const size_t h = (i + 1 < seq.size() && seq[i + 1] == "HOME_ZERO")
                         ? i + 1 : i;
        return h + 2 < seq.size() && seq[h + 1] == "ZERO_CONFIRMED" &&
               seq[h + 2] == after;
    }
    return false;
}

// A HOME_ZERO tick is a pure barrier: no speed command, no control reset.
// Before SET_LIMITS the excitation must stay disarmed. After SET_LIMITS the
// arm flag is intentionally kept set (only the command is suppressed), so the
// barrier must not spuriously toggle it — e.issue=false is the real guarantee.
void checkHomeZeroBarrierTick(PlatformIdentifier &id, StubSink &sink,
                              PlatformIdentifier::Excitation &e)
{
    ++sink.barrierTickCount;
    CHECK(!e.issue, "HOME_ZERO barrier issues no speed command");
    CHECK(!e.resetControl, "HOME_ZERO barrier does not reset control");
    if (sink.applyCount == 0)
        CHECK(!id.exciteArmed(), "HOME_ZERO before SET_LIMITS keeps excitation disarmed");
    else
        CHECK(id.exciteArmed(), "HOME_ZERO after SET_LIMITS keeps the arm flag stable");
}

void stepCycle(PlatformIdentifier &id, StubSink &sink)
{
    PlatformIdentifier::Excitation e;
    const bool barrierTick = id.phase() == PlatformIdentifier::Phase::HOME_ZERO;
    if (!id.tick(e)) return;
    if (barrierTick || id.phase() == PlatformIdentifier::Phase::HOME_ZERO)
        checkHomeZeroBarrierTick(id, sink, e);
    sink.advancePlant();
    const float reportedYaw = sink.staleWireHold &&
                              std::fabs(sink.heldWireYaw) > 5.0f
                              ? sink.heldWireYaw : sink.wireYaw;
    id.observe(sink.clock - 20, reportedYaw, sink.wirePitch,
               sink.angleYaw, sink.anglePitch);
}

void advanceToSetLimits(PlatformIdentifier &id, StubSink &sink,
                        PlatformIdentifier::Excitation &e)
{
    int guard = 0;
    while (id.isRunning() && id.phase() != PlatformIdentifier::Phase::SET_LIMITS &&
           guard++ < 500) {
        const bool barrierTick = id.phase() == PlatformIdentifier::Phase::HOME_ZERO;
        id.tick(e);
        if (barrierTick || id.phase() == PlatformIdentifier::Phase::HOME_ZERO)
            checkHomeZeroBarrierTick(id, sink, e);
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
    }
    if (id.phase() == PlatformIdentifier::Phase::SET_LIMITS) id.tick(e);
}

// HOME_ZERO → BUSY → SETTLE(5 c) → SET_LIMITS → P0 → HOME_ZERO → P1:
// останавливаемся на первом такте с уставкой >5 °/с (m_expectedYaw уже
// выставлен, observe ещё не вызывался).
void driveToActiveSetpoint(PlatformIdentifier &id, StubSink &sink)
{
    PlatformIdentifier::Excitation e;
    int guard = 0;
    while (id.isRunning() && guard++ < 5000) {   // P0 holds a 10.4 s drift window
        const bool barrierTick = id.phase() == PlatformIdentifier::Phase::HOME_ZERO;
        id.tick(e);
        if (barrierTick || id.phase() == PlatformIdentifier::Phase::HOME_ZERO)
            checkHomeZeroBarrierTick(id, sink, e);
        if (e.issue && std::fabs(e.yawDegS) > 5.0f) return;
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
    }
}

// Держим externally заданную уставку, не вызывая tick(): m_expectedYaw
// остаётся высоким, freeze-детектор измеряет чистое время отклика.
void holdSetpoint(PlatformIdentifier &id, StubSink &sink, float cmd, int ticks)
{
    for (int i = 0; i < ticks && id.isRunning(); ++i) {
        sink.advancePlant();
        id.observe(sink.clock - 20, cmd, 0.0f,
                   sink.angleYaw, sink.anglePitch);
    }
}

// ── 1. SET_LIMITS is mandatory and precedes P0 ──────────────────────────────
void testSetLimitsMandatory()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.baseline.valid = false;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(!id.start(sink.baseline, 0, 0), "start without verified limits must fail");
    CHECK(!id.exciteArmed(), "excite must stay disarmed without SET_LIMITS");
    CHECK(sink.applyCount == 0, "no limits applied on rejected start");

    // excitation gate closed (autotune/tracking/SETPOS/STAB off) ⇒ START rejected
    sink.baseline = goodBaseline();
    sink.gate = false;
    PlatformIdentifier gated(&sink, "/tmp");
    CHECK(!gated.start(sink.baseline, 0, 0),
          "START rejected while excitation gate closed (autotune/tracking/setpos)");
    sink.gate = true;

    sink.baseline = goodBaseline();
    sink.modeReady = false;
    sink.rawMode = 126;
    PlatformIdentifier id2(&sink, "/tmp");
    CHECK(id2.start(sink.baseline, 0, 0), "start with verified limits");
    CHECK(!id2.exciteArmed(), "excite disarmed BEFORE SET_LIMITS tick");
    CHECK(id2.phase() == PlatformIdentifier::Phase::HOME_ZERO,
          "start enters HOME_ZERO before BUSY (changed position → zero)");
    PlatformIdentifier::Excitation e;
    CHECK(id2.tick(e), "first HOME_ZERO tick keeps cycle running");
    checkHomeZeroBarrierTick(id2, sink, e);
    CHECK(sink.homeZeroCommandCount == 1, "SETPOS(0,0) issued once at cycle start");
    CHECK(sink.anyLogContains("HOME_ZERO: motor position (0,0) confirmed → entering BUSY"),
          "first barrier confirms the zero before BUSY");
    CHECK(firstPhaseIndex(sink, "HOME_ZERO") >= 0 &&
          firstPhaseIndex(sink, "HOME_ZERO") < firstPhaseIndex(sink, "BUSY"),
          "HOME_ZERO stands between cycle start and BUSY, which precedes SET_LIMITS");
    CHECK(id2.phase() == PlatformIdentifier::Phase::BUSY,
          "BUSY follows confirmed motor zero and precedes SET_LIMITS");
    CHECK(!e.issue, "BUSY must not issue any speed command");
    CHECK(!id2.exciteArmed(), "BUSY keeps excitation disarmed");
    sink.rawMode = 0xC1;
    sink.modeReady = true;
    CHECK(id2.tick(e), "BUSY→SETTLE transition tick");
    CHECK(id2.phase() == PlatformIdentifier::Phase::SETTLE,
          "SETTLE follows READY (platform already at motor zero)");
    CHECK(!e.issue, "SETTLE must not issue any speed command");
    int settleGuard = 0;
    while (id2.phase() == PlatformIdentifier::Phase::SETTLE &&
           settleGuard++ < 400) {
        CHECK(id2.tick(e), "SETTLE tick keeps cycle running");
        CHECK(!e.issue, "SETTLE must not issue any speed command");
        sink.advancePlant();
        id2.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                    sink.angleYaw, sink.anglePitch);
    }
    CHECK(id2.phase() == PlatformIdentifier::Phase::SET_LIMITS,
          "SETTLE ends in SET_LIMITS");
    CHECK(id2.tick(e), "SET_LIMITS tick keeps cycle running");
    CHECK(!e.issue, "SET_LIMITS must not issue any speed command");
    CHECK(id2.exciteArmed(), "SET_LIMITS arms excitation");
    CHECK(sink.applyCount == 1, "limits applied exactly once");
    CHECK(sink.applied.outLimYaw <= PlatformIdentifier::kSafeOutLim,
          "safe outLim installed before movement");
    CHECK(sink.applied.slewLimit <= PlatformIdentifier::kSafeSlew, "safe slew");
    CHECK(sink.applied.maxSpeed <= PlatformIdentifier::kSafeVmax, "safe vmax");
    CHECK(!sink.applied.useVelocityFF, "FF disabled for crisp steps");
    id2.stop("test done");
}

// ── 1b. HOME_ZERO rejects an unavailable SETPOS and an unconfirmed zero ─────
void testHomeZeroBarrierFailures()
{
    {   // SETPOS(0,0) rejected ⇒ honest abort before any measurement.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.motorZeroCommandOk = false;
        sink.motorZeroFailure = "SETPOS rejected by GSP";
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0, 0), "unavailable-zero cycle start");
        CHECK(id.phase() == PlatformIdentifier::Phase::HOME_ZERO,
              "unavailable zero still starts at the barrier");
        PlatformIdentifier::Excitation e;
        CHECK(!id.tick(e), "SETPOS rejection aborts inside the barrier tick");
        CHECK(!id.isRunning(), "unavailable SETPOS aborts the cycle");
        CHECK(!e.issue, "no speed command on zero rejection");
        CHECK(!id.exciteArmed(), "no excitation armed on zero rejection");
        CHECK(sink.homeZeroCommandCount == 1, "SETPOS attempted exactly once");
        CHECK(sink.homeZeroConfirmCount == 0, "no confirmed zero after rejected SETPOS");
        CHECK(sink.applyCount == 0, "no limits installed before confirmed zero");
        CHECK(id.result().reason.find("motor_zero_unavailable") != std::string::npos,
              std::string("honest unavailable reason, got ") + id.result().reason);
    }
    {   // SETPOS accepted but STATUS never confirms (0) ⇒ timeout abort.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.motorZeroReachedFlag = false;
        sink.motorZeroFailure = "STATUS no zero hold";
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0, 0), "unconfirmed-zero cycle start");
        int guard = 0;
        // kHomeZeroTimeoutMs was raised 15 → 30 s; the host loop must live
        // longer than 30 s of simulated ticks, or it reports a false failure.
        while (id.isRunning() && guard++ < 2200) stepCycle(id, sink);
        CHECK(!id.isRunning(), "unconfirmed zero times out");
        CHECK(sink.homeZeroCommandCount == 1, "SETPOS re-issued only once per barrier");
        CHECK(sink.homeZeroConfirmCount == 0, "no zero confirmation while unconfirmed");
        CHECK(sink.issueCount == 0, "no speed command while zero is unconfirmed");
        CHECK(sink.applyCount == 0, "no excitation before confirmed zero");
        CHECK(id.result().reason.find("motor_zero_timeout") != std::string::npos,
              std::string("honest timeout reason, got ") + id.result().reason);
    }
}

// ── 1c. Repeated HOME_ZERO barrier between EVERY measurement phase ──────────
void testRepeatedHomeZeroBarrier()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "barrier cycle start");
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    CHECK(!id.isRunning(), "barrier cycle completes");
    CHECK(guard < 8000, "barrier cycle finishes within the tick budget");
    CHECK(sink.restoreCount == 1, "baseline restored after the last barrier");

    // The FIRST barrier is before BUSY; its zero is confirmed before any phase.
    const auto seq = phaseAndZeroTrace(sink);
    CHECK(seq.size() >= 3 && seq[0] == "HOME_ZERO" &&
          seq[1] == "ZERO_CONFIRMED" && seq[2] == "BUSY",
          "HOME_ZERO with confirmed zero precedes BUSY");
    CHECK(firstPhaseIndex(sink, "HOME_ZERO") >= 0 &&
          firstPhaseIndex(sink, "HOME_ZERO") < firstPhaseIndex(sink, "BUSY"),
          "first HOME_ZERO stands before BUSY, which precedes SET_LIMITS");

    // Explicit P0→P1, P1→P2, P2→P3 evidence: a HOME_ZERO is entered, its
    // STATUS-confirmed return to 0 is logged, and only then the next phase
    // starts. barrierBetween() additionally checks the raw phase trace.
    CHECK(confirmedBarrierBetween(sink, "P0_IDLE", "P1_STEPS"),
          "confirmed HOME_ZERO (return to 0) between P0 and P1");
    CHECK(confirmedBarrierBetween(sink, "P1_STEPS", "P2_SINGLE_AXIS"),
          "confirmed HOME_ZERO (return to 0) between P1 and P2");
    CHECK(confirmedBarrierBetween(sink, "P2_SINGLE_AXIS", "P3_VMAX"),
          "confirmed HOME_ZERO (return to 0) between P2 and P3");
    CHECK(confirmedBarrierBetween(sink, "P3_VMAX", "RESTORE_LIMITS"),
          "confirmed HOME_ZERO before RESTORE_LIMITS");
    CHECK(barrierBetween(sink, "P0_IDLE", "P1_STEPS") &&
          barrierBetween(sink, "P1_STEPS", "P2_SINGLE_AXIS") &&
          barrierBetween(sink, "P2_SINGLE_AXIS", "P3_VMAX"),
          "phase trace has a HOME_ZERO between every measurement pair");

    // One SETPOS + one confirmed hold per barrier: first + P0/P1/P2/P3.
    CHECK(sink.homeZeroCommandCount == 5,
          std::string("SETPOS issued once per barrier (5), got ") +
          std::to_string(sink.homeZeroCommandCount));
    CHECK(sink.homeZeroConfirmCount == 5,
          std::string("STATUS zero confirmed once per barrier (5), got ") +
          std::to_string(sink.homeZeroConfirmCount));
    CHECK(sink.barrierTickCount >= 5,
          std::string("barrier ticks observed by helpers, got ") +
          std::to_string(sink.barrierTickCount));
    CHECK(sink.applyCount == 1, "safe limits installed exactly once in the cycle");
    CHECK(id.result().valid, "repeated barriers do not spoil the honest cycle");
}

// ── 2. Narrow angular corridor (<40°) blocks excitation ────────────────────
void testNarrowCorridor()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    // The corridor now comes from FRESH telemetry, so both sources must
    // describe the narrow corner; otherwise the test would be meaningless.
    sink.angleYaw = 179.0f; sink.anglePitch = -89.0f;   // оба оси у границ знакового круга
    sink.telAngleYaw = 179.0f; sink.telAnglePitch = -89.0f;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 179.0, -89.0), "start at +X/-Z corner: no 40deg direction");
    PlatformIdentifier::Excitation e;
    while (id.isRunning()) {
        CHECK(!e.issue, "narrow corridor must never issue a command");
        if (!id.tick(e)) break;
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
        if (sink.applyCount) break;
    }
    CHECK(!id.exciteArmed(), "narrow corridor: not armed");
    CHECK(sink.applyCount == 0, "narrow corridor: no limits installed");
    CHECK(!id.result().valid, "narrow corridor: result invalid");
    CHECK(id.result().reason.find("angular_corridor_below_40deg") != std::string::npos,
          "narrow corridor: honest reason");
}

// ── 2b. Коридор считается ТОЛЬКО по свежей телеметрии ───────────────────────
// Сценарий с платы: кэш sink=-162.46°, а свежий [GSP] raw X=-17.34 Z=-108.53
// даёт yaw=-108.53°, internal pitch=+17.34°. Коридор считается от -108.53°,
// а не от застарелого кэша.
void reachSetLimits(PlatformIdentifier &id, StubSink &sink,
                    PlatformIdentifier::Excitation &e)
{
    int guard = 0;
    while (id.isRunning() &&
           id.phase() != PlatformIdentifier::Phase::SET_LIMITS && guard++ < 5000) {
        const bool barrierTick = id.phase() == PlatformIdentifier::Phase::HOME_ZERO;
        id.tick(e);
        if (barrierTick || id.phase() == PlatformIdentifier::Phase::HOME_ZERO)
            checkHomeZeroBarrierTick(id, sink, e);
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
    }
}

void testCorridorUsesFreshTelemetry()
{
    {
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.angleYaw = -162.46f; sink.anglePitch = 17.34f;      // stale cache
        sink.telAngleYaw = -108.53f; sink.telAnglePitch = 17.34f; // rawZ / -rawX
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, -162.46, 17.34), "fresh-telemetry cycle start");
        PlatformIdentifier::Excitation e;
        advanceToSetLimits(id, sink, e);
        CHECK(id.isRunning(), "corridor from -108.53 deg must NOT abort");
        CHECK(sink.applyCount == 1, "fresh telemetry allows SET_LIMITS");
        CHECK(id.exciteArmed(), "excitation armed from fresh telemetry");
        CHECK(id.result().reason.find("angular_corridor") == std::string::npos,
              "no corridor reason with fresh telemetry");
        CHECK(sink.anyLogContains("angle_source_mismatch"),
              "stale cache vs fresh telemetry reported as mismatch");
        // Несколько тактов P0: застарелый кэш не должен СПОЗДАЛО оборвать цикл.
        for (int i = 0; i < 20 && id.isRunning(); ++i) stepCycle(id, sink);
        CHECK(id.isRunning(), "no late angular_corridor_limit from stale sink angle");
        CHECK(id.result().reason.find("angular_corridor") == std::string::npos,
              "stale cache never becomes a corridor abort reason");
        id.stop("test done");
    }
    {
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.angleYaw = -162.46f; sink.anglePitch = 17.34f;
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, -162.46, 17.34), "no-telemetry cycle start");
        PlatformIdentifier::Excitation e;
        // BUSY gate needs fresh telemetry; drop it only at SET_LIMITS entry.
        reachSetLimits(id, sink, e);
        CHECK(id.phase() == PlatformIdentifier::Phase::SET_LIMITS,
              "reached SET_LIMITS with telemetry");
        sink.telemetryValid = false;   // нет свежего [GSP] angle raw
        id.tick(e);
        CHECK(!id.isRunning(), "no telemetry ⇒ honest abort before excitation");
        CHECK(!id.exciteArmed(), "no excitation without fresh telemetry");
        CHECK(sink.applyCount == 0, "no limits installed without telemetry");
        CHECK(id.result().reason.find("no fresh telemetry for corridor") !=
              std::string::npos,
              std::string("honest reason, got: ") + id.result().reason);
        CHECK(id.result().reason.find("angular_corridor") == std::string::npos,
              "stale cache is NOT reported as a corridor violation");
    }
    {
        StubSink sink;
        sink.baseline = goodBaseline();
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0.0, 0.0), "stale-telemetry cycle start");
        PlatformIdentifier::Excitation e;
        reachSetLimits(id, sink, e);
        CHECK(id.phase() == PlatformIdentifier::Phase::SET_LIMITS,
              "reached SET_LIMITS before telemetry went stale");
        sink.telemetryAgeMs = 1000;               // свежести нет (>200 мс)
        id.tick(e);
        CHECK(!id.isRunning(), "telemetry older than 200 ms aborts honestly");
        CHECK(!id.exciteArmed() && sink.applyCount == 0,
              "stale telemetry never arms excitation");
        CHECK(id.result().reason.find("no fresh telemetry for corridor") !=
              std::string::npos, "staleness reason, not corridor_limit");
    }
}

// ── 2c. Направление шага выбирается от текущего угла ────────────────────────
void testStepDirectionFromTelemetry()
{
    using Dir = PlatformIdentifier::StepDirection;
    const double kMin = PlatformIdentifier::kCorridorDeg;

    // Бортовой случай: pitch_internal=+88°, номинальный шаг +10° ⇒ переворот.
    const Dir nearCeiling = PlatformIdentifier::chooseStepDirection(0.0, 88.0, 1, +1.0);
    CHECK(!nearCeiling.skip && nearCeiling.sign < 0.0,
          "pitch=+88: +10 step flipped to negative");
    CHECK(nearCeiling.remainingDeg >= kMin, "flipped pitch step keeps >=40 deg");
    CHECK(std::fabs(nearCeiling.remainingDeg - 178.0) < 1e-6,
          "pitch room downward is 88 - (-90) = 178 deg");

    // Обычный случай: pitch=0, +10 остаётся +10.
    const Dir centered = PlatformIdentifier::chooseStepDirection(0.0, 0.0, 1, +1.0);
    CHECK(!centered.skip && centered.sign > 0.0,
          "pitch=0: +10 step keeps its sign");
    CHECK(std::fabs(centered.remainingDeg - 90.0) < 1e-6,
          "pitch room upward is 90 deg");

    // Полный круг = 360°. Yaw=355° сворачивается в −5°, +шаг остаётся
    // положительным; оставшийся путь всегда ≤360° на полный круг.
    const Dir yawTop = PlatformIdentifier::chooseStepDirection(355.0, 0.0, 0, +1.0);
    CHECK(!yawTop.skip && yawTop.sign > 0.0, "yaw=355 → −5: +step stays positive");
    CHECK(std::fabs(yawTop.remainingDeg - 185.0) < 1e-6,
          "yaw room upward is 180 − (−5) = 185 deg");
    const Dir yawWrap = PlatformIdentifier::chooseStepDirection(361.0, 0.0, 0, +1.0);
    CHECK(!yawWrap.skip && yawWrap.sign > 0.0,
          "wrapped rawZ=361 normalized to +1 deg, +step stays positive");

    // Нет корректного угла ⇒ шаг НЕ посылается.
    CHECK(PlatformIdentifier::chooseStepDirection(
          0.0, std::numeric_limits<double>::quiet_NaN(), 1, +1.0).skip,
          "non-finite telemetry angle ⇒ SKIP step");
}

// ── 2c-bis. 10 P1 steps, sign flip and ~1 Hz [GSP] availability ───────────────
// Regression for the vanished fronts: strict 200 ms freshness inside P1 made
// every step SKIP; fronts (hence tau/dir) never appeared.  The nominal +step
// at yaw=357 is flipped negative by chooseStepDirection(), so Δcmd between
// adjacent steps can be zero — fronts must still be one per ISSUED step.
void testFrontsSignFlipOneHzAvailability()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.angleYaw = -3.0f; sink.anglePitch = 0.0f;   // 357° в знаковом круге = −3°
    sink.telAngleYaw = -3.0f; sink.telAnglePitch = 0.0f;
    sink.driftBiasYawDegS = 0.0; sink.driftBiasPitchDegS = 0.0;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, -3.0, 0.0), "1 Hz cycle start");
    PlatformIdentifier::Excitation e;
    advanceToSetLimits(id, sink, e);          // SET_LIMITS keeps strict 200 ms
    CHECK(id.isRunning() && id.exciteArmed(), "armed with fast telemetry at SET_LIMITS");
    sink.telemetryAvailabilityMs = 1000;      // availability drops to ~1 Hz
    sink.telemetryFrameOffsetMs = 600;        // every frame is 600..1600 ms old
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    CHECK(!id.isRunning(), "1 Hz cycle completes");

    const auto &r = id.result();
    CHECK(std::fabs(id.medianTelemetryIntervalMs() -
                    static_cast<double>(PlatformIdentifier::kTelemetryMaxFreshMs) / 2.0) < 1.0,
          std::string("median [GSP] availability ~1000 ms, got ") +
          std::to_string(id.medianTelemetryIntervalMs()));
    bool sawFlippedFirstStep = false;
    for (float y : sink.issuedYaw) {
        if (std::fabs(y) <= 5.0f) continue;
        sawFlippedFirstStep = (y > 5.0f);
        break;
    }
    CHECK(sawFlippedFirstStep, "signed-circle +10 P1 step is issued with its sign");
    CHECK(id.skippedStepCount() == 0,
          std::string("no step skipped at 1 Hz, got ") +
          std::to_string(id.skippedStepCount()));
    CHECK(id.issuedFrontCount() >= 6,
          std::string("fronts recorded for issued steps, got ") +
          std::to_string(id.issuedFrontCount()));
    CHECK(sink.anyLogContains("telemetry freshness RELAXED"),
          "relaxed 2x-availability gate is explicitly labelled in the log");
    CHECK(r.dir.valid && r.dir.n >= 6,
          std::string("dir measured on >=6 issued fronts, got valid=") +
          std::to_string(r.dir.valid) + " n=" + std::to_string(r.dir.n) +
          " reason=" + r.dir.reason);
    CHECK(r.tauMs.valid && r.tauMs.n >= 3,
          std::string("tau measured on >=3 independent fronts, got valid=") +
          std::to_string(r.tauMs.valid) + " n=" + std::to_string(r.tauMs.n) +
          " reason=" + r.tauMs.reason);
    CHECK(r.tauMs.repeatCount >= 3, "tau has >=3 independent issued fronts");
    std::cout << "  1 Hz sign-flip: fronts=" << id.issuedFrontCount()
              << " skipped=" << id.skippedStepCount()
              << " dir n=" << r.dir.n << " tau n=" << r.tauMs.n << "/"
              << r.tauMs.repeatCount << " ms=" << r.tauMs.value << std::endl;
}

// ── 2c-ter. 62 Гц нативный [GSP] поток, шаг 0.5 с, 10 P1-фронтов ─────────────
// Debug-лог network.cpp печатает угол раз в секунду, но идентификатор обязан
// читать нативный поток STATUS-кадров: при 16 мс/кадру удлинять шаги НЕ нужно.
void testNativeAngleStreamShortSteps()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.telemetryAvailabilityMs = 16;   // ~62 Гц, нативный поток, без троттля
    sink.shortExcitationSteps = true;    // 25 тактов × 20 мс = 0.5 с/шаг
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0.0, 0.0), "native-stream cycle start");
    PlatformIdentifier::Excitation e;
    advanceToSetLimits(id, sink, e);
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    CHECK(!id.isRunning(), "native-stream 0.5 s cycle completes");

    const auto &r = id.result();
    CHECK(id.medianTelemetryIntervalMs() <= 25.0,
          std::string("native availability ~16-20 ms, got ") +
          std::to_string(id.medianTelemetryIntervalMs()) + " ms");
    CHECK(sink.anyLogContains("native [GSP] angle stream, not the 1 Hz debug log"),
          "cadence log explicitly says the native stream is used");
    CHECK(id.issuedFrontCount() >= 6,
          std::string(">=6 issued fronts with 0.5 s steps, got ") +
          std::to_string(id.issuedFrontCount()));
    CHECK(r.dir.valid && r.dir.n >= 6,
          std::string("dir on >=6 native-response fronts, valid=") +
          std::to_string(r.dir.valid) + " n=" + std::to_string(r.dir.n) +
          " reason=" + r.dir.reason);
    CHECK(r.tauMs.valid && r.tauMs.n >= 3,
          std::string("tau on >=3 fronts, valid=") + std::to_string(r.tauMs.valid) +
          " n=" + std::to_string(r.tauMs.n) + " reason=" + r.tauMs.reason);
    std::cout << "  native 62 Hz / 0.5 s: fronts=" << id.issuedFrontCount()
              << " dir n=" << r.dir.n << " tau n=" << r.tauMs.n << "/"
              << r.tauMs.repeatCount << " ms=" << r.tauMs.value << std::endl;
}

void testPitchNearLimitNoFreeze()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    // [GSP] raw X=-88 → internal pitch=+88°, ровно тот бортовой сценарий.
    sink.angleYaw = 0.0f; sink.anglePitch = 88.0f;
    sink.telAngleYaw = 0.0f; sink.telAnglePitch = 88.0f;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0.0, 88.0), "pitch-near-limit cycle start");
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    const auto &r = id.result();
    CHECK(r.reason.find("angle_frozen_under_command") == std::string::npos,
          std::string("pitch near +90 must not freeze, got: ") + r.reason);
    CHECK(!id.isRunning(), "cycle reaches P3/finish without abort");
    CHECK(sink.sawNegativePitchCmd, "P2 pitch command was flipped to negative");
    CHECK(sink.anglePitch < 87.0f,
          std::string("pitch moved away from +90, got ") +
          std::to_string(sink.anglePitch));
    CHECK(sink.restoreCount == 1, "baseline restored after flipped steps");
}

// ── 2d. Freeze: свежесть кадров и адаптивное окно ──────────────────────────
void testFreezeSparseTelemetryMovingAngle()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.sparseTelemetry = true;
    sink.telemetryIntervalMs = 1000;   // availability STATUS ~1 Гц
    sink.telYawPerFrameDeg = 1.0f;     // угол реально меняется ~1°/с
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 100.0, 0.0), "sparse-telemetry cycle start");
    driveToActiveSetpoint(id, sink);
    CHECK(sink.frontMs > 0, "command front recorded");
    holdSetpoint(id, sink, 10.0f, 150);   // 3 с при 20 мс/такт
    CHECK(id.result().reason.find("angle_frozen_under_command") == std::string::npos,
          std::string("moving angle with 1 Hz frames must NOT freeze, got: ") +
          id.result().reason);
    CHECK(sink.anyLogContains("no fresh telemetry for freeze"),
          "stale gap logged without abort");
    id.stop("test done");
}

void testFreezeFastTelemetryTwoSeconds()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.freezeAngle = true;
    sink.freezeTelemetryAngle = true;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0.0, 0.0), "frozen-angle cycle start");
    driveToActiveSetpoint(id, sink);
    CHECK(sink.frontMs > 0, "command front recorded");
    holdSetpoint(id, sink, 10.0f, 100);   // 2 с при свежих кадрах раз в 20 мс
    PlatformIdentifier::Excitation fin;
    id.tick(fin);
    CHECK(id.result().reason.find("angle_frozen_under_command") != std::string::npos,
          std::string("2 s standstill with fast frames ⇒ freeze, got: ") +
          id.result().reason);
    int count = 0;
    const auto *ev = id.events(count);
    CHECK(count >= 1, "freeze event recorded");
    if (count >= 1)
        CHECK(ev[0].tMs - sink.frontMs >= 300,
              "freeze not before front+grace+adaptive window");
}

// ── 3. FINALLY: baseline restored on STOP and on exception ─────────────────
void testRestoreOnStopAndException()
{
    {
        StubSink sink;
        sink.baseline = goodBaseline();
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        PlatformIdentifier::Excitation e;
        advanceToSetLimits(id, sink, e);   // BUSY → SETTLE → SET_LIMITS
        id.stop("external STOP");
        CHECK(sink.restoreCount == 1, "STOP restores baseline once");
        CHECK(sink.zeroCount >= 1, "STOP zeroes speed");
        CHECK(std::fabs(sink.restored.slewLimit - sink.baseline.slewLimit) < 1e-6,
              "slew baseline restored");
        CHECK(std::fabs(sink.restored.outLimYaw - sink.baseline.outLimYaw) < 1e-6,
              "outLim baseline restored");
    }
    {
        StubSink sink;
        sink.baseline = goodBaseline();
        try {
            PlatformIdentifier id(&sink, "/tmp");
            id.start(sink.baseline, 0, 0);
            PlatformIdentifier::Excitation e;
            advanceToSetLimits(id, sink, e);
            throw std::runtime_error("injected failure");
        } catch (const std::exception &) {}
        CHECK(sink.restoreCount == 1, "exception: destructor restores baseline");
        CHECK(sink.zeroCount >= 1, "exception: destructor zeroes speed");
    }
}

// ── 4/5. Hardware-limit signatures: freeze and reset-to-zero ───────────────
void testHardwareLimitSignatures()
{
    for (int mode = 0; mode < 2; ++mode) {
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.freezeAngle = (mode == 0);
        sink.freezeTelemetryAngle = (mode == 0);  // both sources agree: real freeze
        sink.resetAfter = (mode == 1) ? 1 : -1;
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        if (mode == 0) {
            // Оба источника залипли. Держим уставку >300 мс вручную: в P1
            // высокий интервал короче, чем grace(200)+5 тактов.
            driveToActiveSetpoint(id, sink);
            holdSetpoint(id, sink, 10.0f, 20);   // 400 мс при 20 мс/такт
            PlatformIdentifier::Excitation fin;
            id.tick(fin);   // finish() сделает reason видимым
        } else {
            int guard = 0;
            while (id.isRunning() && guard++ < 6000) stepCycle(id, sink);
        }
        CHECK(!id.result().valid, mode == 0 ? "frozen angle ⇒ invalid" :
                                            "reset-to-zero ⇒ invalid");
        const char *needle = mode == 0 ? "angle_frozen_under_command"
                                       : "command_reset_to_zero";
        CHECK(id.result().reason.find(needle) != std::string::npos,
              std::string("honest reason: ") + needle + " got " + id.result().reason);
        CHECK(sink.restoreCount == 1, "hardware-limit abort restores baseline");
        int count = 0;
        const auto *ev = id.events(count);
        CHECK(count >= 1, "abort recorded in events with timestamps");
        if (count >= 1) CHECK(ev[0].tMs > 0, "event has timestamp");
    }
}

// ── 6. Clean speed plateau inside safe corridor ⇒ vmax certifiable ─────────
void testCleanPlateau()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "start clean cycle");
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    CHECK(!id.isRunning(), "cycle completed");
    CHECK(guard < 8000, "cycle finished within deterministic tick budget");
    CHECK(sink.restoreCount == 1, "RESTORE_LIMITS once");
    CHECK(id.result().vmaxDegS.valid, "clean plateau certifies vmax");
    CHECK(id.result().tauMs.valid && id.result().crossCoupling.valid,
          "repeatable tau/cross certified in the clean cycle");
    CHECK(id.result().driftYawDegS.valid && id.result().driftPitchDegS.valid,
          "drift measured in the clean cycle");
    // Честно: при измеримом дрейфе окна |rate|<0.01°/s НЕвозможны, поэтому
    // biasYaw/biasPitch остаются fitted и общий valid=false. Порог НЕ ослаблен.
    CHECK(id.result().biasYaw.valid && id.result().biasYaw.measured,
          "biasYaw measured as -driftYaw");
    CHECK(id.result().biasPitch.valid && id.result().biasPitch.measured,
          "biasPitch measured as -driftPitch");
    CHECK(std::fabs(id.result().biasYaw.value + id.result().driftYawDegS.value) < 1e-9,
          "wire biasYaw = -measured driftYaw");
    CHECK(std::fabs(id.result().biasPitch.value + id.result().driftPitchDegS.value) < 1e-9,
          "wire biasPitch = -measured driftPitch");
    CHECK(id.result().valid, "all measured fields ⇒ overall valid=true (absolute)");
    CHECK(id.result().reason.find("all certifiable fields measured honestly") !=
          std::string::npos, "honest overall reason");
    // accel/slew/aReal are REAL values copied from agent B's STATUS estimator.
    const auto &r = id.result();
    CHECK(r.accelDegS2.valid && r.accelDegS2.measured && !r.accelDegS2.fitted,
          "accel measured, not fitted");
    CHECK(r.slewDegS.valid && r.slewDegS.measured && !r.slewDegS.fitted,
          "slew measured, not fitted");
    CHECK(r.aReal.valid && r.aReal.measured && !r.aReal.fitted,
          "aReal measured from the low-frequency STATUS component");
    CHECK(std::fabs(r.accelDegS2.value - 40.0) < 8.0, "accel ~40 deg/s² from STATUS");
    CHECK(std::fabs(r.aReal.value - 40.0) < 8.0, "aReal ~40 deg/s², no 100 Hz RX gate");
    CHECK(std::fabs(r.slewDegS.value - 10.0) < 2.0, "slew ~10 deg/s, not fitted 30");
    CHECK(r.accelDegS2.n >= 6 && r.aReal.n >= 6, "both axes contribute independent fronts");
    CHECK(r.vmaxDegS.valid && r.vmaxDegS.measured &&
          std::fabs(r.vmaxDegS.value - 8.0) < 0.5,
          "vmax is the measured plateau from evaluatePlatformVmax");
    CHECK(r.vmaxDegS.n >= 5, "vmax plateau uses >=5 consecutive setpoint windows");
    CHECK(r.vmaxDegS.reason.find("plateau") != std::string::npos,
          "vmax reason is the estimator's own plateau decision");
    CHECK(r.aRealCertified && r.aReal.valid,
          "aRealCertified mirrors the real measurement (no hard-coded false)");
    CHECK(id.json().find("\"aRealCertified\": true") != std::string::npos,
          "JSON records aRealCertified=true for the measured field");
}

// ── 6b. Sink без нативного STATUS-эстиматора: поля остаются fitted ─────────
void runFullCycle(PlatformIdentifier &id, StubSink &sink);
void testNoNativeMotionStaysFitted()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.provideMotion = false;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "start cycle without motion estimator");
    runFullCycle(id, sink);
    const auto &r = id.result();
    CHECK(!r.accelDegS2.valid && !r.accelDegS2.measured && r.accelDegS2.fitted,
          "accel stays fitted without a real sink estimator");
    CHECK(!r.slewDegS.valid && !r.aReal.valid,
          "slew/aReal stay uncertified without a real sink estimator");
    CHECK(!r.aRealCertified, "aRealCertified stays false without a measurement");
    CHECK(!r.valid, "overall valid=false when a measurement group is absent");
    CHECK(r.accelDegS2.reason.find("native STATUS ramp estimator") != std::string::npos,
          "honest reason for the absent estimator");
}

// ── 7. SettingsManager round-trip + auto-cycle gate ─────────────────────────
void testSettingsRoundTrip()
{
    QTemporaryDir dir;
    CHECK(dir.isValid(), "temp dir");
    const QString path = dir.path() + "/config.ini";

    {   // Valid=false at startup ⇒ auto-cycle pending, no saved model.
        SettingsManager sm(path);
        sm.loadSettings();
        CHECK(!sm.settings_store.platformModel.valid, "default PlatformModel.Valid=false");
    }
    {   // Save a HONEST valid result.
        SettingsManager sm(path);
        sm.loadSettings();
        PlatformIdentifier::Result r;
        r.valid = true;
        r.reason = "all certifiable fields measured honestly";
        r.source = "in-service platform identification";
        r.generatedUtc = "2026-11-26T00:00:00Z";
        auto setField = [](PlatformIdentifier::Field &f, double v, int n) {
            f.set(v, true, n, "measured");
        };
        setField(r.dtMs, 20.0, 749);
        setField(r.quantDeg, 0.00067, 428);
        setField(r.delayMs, 100.0, 8);
        setField(r.tauMs, 60.0, 8);
        setField(r.resHz, 6.0, 4);
        setField(r.zeta, 0.25, 4);
        setField(r.biasYaw, 0.5, 3);
        setField(r.biasPitch, -0.2, 3);
        setField(r.crossCoupling, 0.05, 4);
        setField(r.dir, 1.0, 6);
        setField(r.vmaxDegS, 12.0, 4);
        sm.savePlatformModel(r);
        CHECK(sm.settings_store.platformModel.valid, "in-memory Valid set by save");
    }
    {   // Reopen: Valid=true ⇒ no auto-cycle, params loaded.
        SettingsManager sm(path);
        sm.loadSettings();
        const auto &pm = sm.settings_store.platformModel;
        CHECK(pm.valid, "PlatformModel.Valid round-trip true");
        CHECK(std::fabs(pm.delayMs - 100.0) < 1e-9, "delayMs round-trip");
        CHECK(std::fabs(pm.tauMs - 60.0) < 1e-9, "tauMs round-trip");
        CHECK(std::fabs(pm.vmaxDegS - 12.0) < 1e-9, "vmax round-trip");
        CHECK(pm.delayMeasured && pm.vmaxMeasured, "measured flags round-trip");
        CHECK(pm.delayN == 8, "n round-trip");
        CHECK(pm.reason.find("measured honestly") != std::string::npos,
              "reason round-trip");
    }
    {   // Invalid result must NOT flip Valid to true.
        SettingsManager sm(path);
        sm.loadSettings();
        PlatformIdentifier::Result bad;
        bad.valid = false;
        bad.reason = "hardware limit reached, not speed saturation";
        sm.savePlatformModel(bad);
        CHECK(sm.settings_store.platformModel.valid,
              "invalid result does not clear an already saved model");
    }
    {   // writeAllSettings() also persists the keys.
        SettingsManager sm(path);
        sm.loadSettings();
        sm.settings_store.platformModel.valid = false;
        sm.writeAllSettings();
    }
    {
        QSettings ini(path, QSettings::IniFormat);
        CHECK(ini.contains("PlatformModel.Valid"), "PlatformModel.Valid key written");
        CHECK(!ini.value("PlatformModel.Valid").toBool(),
              "writeAllSettings persisted Valid=false ⇒ auto-cycle next start");
    }
}

// ── 8. BUSY: STATUS/MODE 126 ⇒ no command until REAL stabilization ─────────
void testBusyGate()
{
    {   // MODE never confirmed (raw 126 forever) ⇒ abort, zero commands.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.modeReady = false;
        sink.rawMode = 126;   // 0x7E — platform still leaving transition
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0, 0), "BUSY test start");
        CHECK(id.phase() == PlatformIdentifier::Phase::HOME_ZERO,
              "start enters HOME_ZERO before BUSY");
        CHECK(!id.exciteArmed(), "HOME_ZERO keeps excitation disarmed before BUSY");
        int guard = 0;
        while (id.isRunning() && guard++ < 1400) stepCycle(id, sink);
        CHECK(!id.isRunning(), "BUSY timeout finishes cycle");
        CHECK(sink.issueCount == 0, "BUSY timeout issues NO speed command");
        CHECK(sink.applyCount == 0, "BUSY timeout installs NO limits");
        CHECK(!id.result().valid, "BUSY timeout: Valid stays false");
        CHECK(id.result().reason.find("platform_not_ready: mode=126 timeout") !=
              std::string::npos,
              std::string("BUSY timeout reason: ") + id.result().reason);
        CHECK(sink.anyLogContains("BUSY: mode=126, waiting platform to leave transition"),
              "throttled BUSY log with raw mode 126");
        int count = 0;
        const auto *ev = id.events(count);
        CHECK(count >= 1, "BUSY timeout recorded as event");
        if (count >= 1) CHECK(std::string(ev[0].reason).find("platform_not_ready") !=
                              std::string::npos, "BUSY event reason");
    }
    {   // 126 → 0xC1 ⇒ BUSY → SETTLE(5 c) → SET_LIMITS, no command before.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.modeReady = false;
        sink.rawMode = 126;
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        CHECK(id.phase() == PlatformIdentifier::Phase::HOME_ZERO,
              "cycle starts at HOME_ZERO before BUSY");
        PlatformIdentifier::Excitation e;
        CHECK(id.tick(e), "first HOME_ZERO tick keeps cycle running");
        checkHomeZeroBarrierTick(id, sink, e);
        CHECK(firstPhaseIndex(sink, "HOME_ZERO") < firstPhaseIndex(sink, "BUSY"),
              "HOME_ZERO stands before BUSY, which precedes SET_LIMITS");
        CHECK(id.phase() == PlatformIdentifier::Phase::BUSY, "HOME_ZERO → BUSY");
        CHECK(e.issue == false, "BUSY issues nothing");
        CHECK(sink.issueCount == 0, "no command while mode=126");
        sink.rawMode = 0xC1;
        sink.modeReady = true;
        int guard = 0;
        while (id.phase() == PlatformIdentifier::Phase::BUSY && guard++ < 10) {
            id.tick(e);   // BUSY tick: still no excitation
            sink.advancePlant();
            id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                       sink.angleYaw, sink.anglePitch);
        }
        CHECK(id.phase() == PlatformIdentifier::Phase::SETTLE,
              "stable 0xC1 ⇒ SETTLE");
        guard = 0;
        while (id.phase() == PlatformIdentifier::Phase::SETTLE && guard++ < 400) {
            id.tick(e);
            CHECK(!e.issue, "no excitation during SETTLE");
            sink.advancePlant();
            id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                       sink.angleYaw, sink.anglePitch);
        }
        (void)guard;
        CHECK(id.phase() == PlatformIdentifier::Phase::SET_LIMITS,
              "SETTLE ⇒ SET_LIMITS");
        CHECK(sink.issueCount == 0, "no command before SET_LIMITS tick");
        CHECK(sink.anyLogContains("READY: platform mode=Stabilization"),
              "READY logged after real confirmation");
        CHECK(sink.anyLogContains("SETTLE: holding setpoint for 5000 ms"),
              "SETTLE logged on entry");
        CHECK(sink.anyLogContains("SETTLE done: setpoint held"),
              "SETTLE done logged");
        CHECK(id.tick(e), "SET_LIMITS tick");
        CHECK(id.exciteArmed(), "excitation armed only after SETTLE");
    }
}

// ── 9. Two angle sources: a single frozen source must NOT abort ────────────
void testAngleSourceConfirmation()
{
    for (int mode = 0; mode < 2; ++mode) {
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.freezeAngle = (mode == 0);            // sink stuck, telemetry moves
        sink.freezeTelemetryAngle = (mode == 1);   // telemetry stuck, sink moves
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        int guard = 0;
        while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
        CHECK(id.result().reason.find("angle_frozen_under_command") == std::string::npos,
              mode == 0 ? "frozen sink + moving telemetry: no freeze abort"
                        : "frozen telemetry + moving sink: no freeze abort");
        CHECK(sink.anyLogContains("angle_source_mismatch"),
              "source divergence reported as mismatch");
        int count = 0;
        const auto *ev = id.events(count);
        bool mismatchEvent = false;
        for (int i = 0; i < count; ++i)
            if (std::string(ev[i].reason) == "angle_source_mismatch") mismatchEvent = true;
        CHECK(mismatchEvent, "mismatch recorded in EVENT");
        if (count >= 1) {
            CHECK(ev[0].angleFromSink != ev[0].angleFromTelemetry,
                  "EVENT logs both angle sources");
        }
    }
}

// ── 10. SETTLE: 5 с без commanding, уставка НЕ обнуляется ──────────────────
void testSettleHold()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.modeReady = false;
    sink.rawMode = 126;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "SETTLE test start");
    CHECK(id.phase() == PlatformIdentifier::Phase::HOME_ZERO,
          "start enters HOME_ZERO before BUSY/SETTLE");
    PlatformIdentifier::Excitation e;
    CHECK(id.tick(e), "HOME_ZERO tick keeps cycle running");
    checkHomeZeroBarrierTick(id, sink, e);
    CHECK(id.phase() == PlatformIdentifier::Phase::BUSY, "confirmed zero precedes BUSY");
    sink.rawMode = 0xC1;
    sink.modeReady = true;
    int guard = 0;
    while (id.phase() == PlatformIdentifier::Phase::BUSY && guard++ < 10) id.tick(e);
    CHECK(id.phase() == PlatformIdentifier::Phase::SETTLE, "READY ⇒ SETTLE");

    // Внешняя команда SET_SPEED уже исполнена — её уставку держим.
    sink.issueSpeed(12.0f, 0.0f, false);
    const float held = sink.pendingYaw;
    const int issuedBefore = sink.issueCount;
    const int zeroBefore = sink.zeroCount;
    CHECK(id.tick(e), "SETTLE tick keeps cycle running");
    CHECK(!e.issue, "excitation attempt during SETTLE rejected");
    CHECK(sink.issueCount == issuedBefore, "no internal command during SETTLE");

    guard = 0;
    while (id.phase() == PlatformIdentifier::Phase::SETTLE && guard++ < 400) {
        CHECK(id.tick(e), "SETTLE tick");
        CHECK(!e.issue, "no excitation anywhere in SETTLE");
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
    }
    CHECK(id.phase() == PlatformIdentifier::Phase::SET_LIMITS, "SETTLE → SET_LIMITS");
    CHECK(guard >= 250, std::string("SETTLE held ~5000 ms, ticks=") +
                        std::to_string(guard));
    CHECK(sink.pendingYaw == held, "setpoint NOT zeroed/reduced during SETTLE");
    CHECK(sink.zeroCount == zeroBefore, "zeroSpeed not called during SETTLE");
    CHECK(!id.exciteArmed(), "SETTLE keeps excitation disarmed");
    CHECK(sink.anyLogContains("SETTLE: holding setpoint for 5000 ms"), "SETTLE log");
    CHECK(sink.anyLogContains("SETTLE done: setpoint held"), "SETTLE done log");
    CHECK(id.tick(e), "SET_LIMITS tick");
    CHECK(id.exciteArmed(), "armed only after SETTLE");
}

void testExternalCommandDuringSettle()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.modeReady = true;
    sink.rawMode = 0xC1;
    PlatformIdentifier id(&sink, "/tmp");
    id.start(sink.baseline, 0, 0);
    PlatformIdentifier::Excitation e;
    int guard = 0;
    while (id.phase() != PlatformIdentifier::Phase::SETTLE && guard++ < 10) {
        id.tick(e);
        sink.advancePlant();
        id.observe(sink.clock - 20, sink.wireYaw, sink.wirePitch,
                   sink.angleYaw, sink.anglePitch);
    }
    CHECK(id.phase() == PlatformIdentifier::Phase::SETTLE, "SETTLE active");

    sink.issueSpeed(12.0f, 0.0f, false);   // внешний SET_SPEED исполнен
    id.stop("external_command");            // путь коллеги
    CHECK(!id.isRunning(), "external command finishes identification");
    CHECK(id.result().reason.find("external_command") != std::string::npos,
          "honest reason=external_command");
    CHECK(sink.pendingYaw == 12.0f, "external setpoint survives abort");
    CHECK(sink.zeroCount == 0, "no zeroSpeed on external abort in SETTLE");
}

// ── 11. Lead-in grace: отклик 160 мс не freeze, 300 мс standstill — freeze ──
void testFreezeGrace()
{
    {   // Отклик через 160 мс < grace 200 мс ⇒ НЕ abort.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.responseDelayMs = 160;
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        driveToActiveSetpoint(id, sink);
        CHECK(sink.frontMs > 0, "command front recorded");
        holdSetpoint(id, sink, 10.0f, 20);   // 400 мс удержания уставки
        CHECK(id.result().reason.find("angle_frozen_under_command") == std::string::npos,
              std::string("160 ms response inside grace, got: ") + id.result().reason);
    }
    {   // Угол стоит 300 мс при cmd>0 ⇒ abort, но НЕ раньше 200+5*20 мс.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.freezeAngle = true;
        sink.freezeTelemetryAngle = true;
        PlatformIdentifier id(&sink, "/tmp");
        id.start(sink.baseline, 0, 0);
        driveToActiveSetpoint(id, sink);
        holdSetpoint(id, sink, 10.0f, 20);   // 400 мс
        PlatformIdentifier::Excitation fin;
        id.tick(fin);   // добираем finish(): reason становится виден в result()
        CHECK(id.result().reason.find("angle_frozen_under_command") != std::string::npos,
              std::string("300 ms standstill ⇒ freeze, got: ") + id.result().reason);
        int count = 0;
        const auto *ev = id.events(count);
        CHECK(count >= 1, "freeze event recorded");
        if (count >= 1) {
            CHECK(ev[0].tMs - sink.frontMs >= 300,
                  std::string("abort not before front+grace+5 ticks: ") +
                  std::to_string(ev[0].tMs - sink.frontMs));
        }
    }
}

// ── 12. Повторяемость τ/cross, quality-секция и новые эстиматоры ────────────
void runFullCycle(PlatformIdentifier &id, StubSink &sink)
{
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    // stepCycle() certifies each individual HOME_ZERO tick (no issue, no
    // control reset, correct arm state); the full-cycle helper also requires
    // that all five barriers really took place.
    CHECK(sink.homeZeroCommandCount >= 5, "full cycle passes all five HOME_ZERO barriers");
    CHECK(sink.barrierTickCount >= 5, "full cycle observes HOME_ZERO ticks");
}

void testQualityAndRepeatability()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "quality cycle start");
    runFullCycle(id, sink);
    const auto &r = id.result();
    CHECK(!id.isRunning(), "quality cycle finished");
    CHECK(r.tauMs.valid && r.tauMs.n >= 3,
          std::string("tau certified with n>=3, got n=") + std::to_string(r.tauMs.n));
    CHECK(r.tauMs.repeatCount >= 3, "tau has >=3 independent fronts");
    CHECK(r.tauMs.reason.find("independent fronts") != std::string::npos,
          "tau reason reports reproducibility");
    CHECK(r.crossCoupling.valid && r.crossCoupling.n >= 3,
          std::string("cross certified with n>=3, got n=") +
          std::to_string(r.crossCoupling.n));
    CHECK(r.crossCoupling.repeatCount >= 3, "cross has >=3 independent steps");
    CHECK(r.driftYawDegS.valid && r.driftPitchDegS.valid,
          "drift measured on a zero-command P0 window");
    CHECK(r.driftYawDegS.n >= PlatformIdentifier::kDriftMinWindows,
          "drift has >=10 independent >=1 s windows");
    CHECK(r.driftYawDegS.n == PlatformIdentifier::kDriftMinWindows,
          std::string("the 10 s filter yields exactly ten 1 s windows, got n=") +
          std::to_string(r.driftYawDegS.n));
    CHECK(r.driftYawDegS.reason.find("1000 ms windows") != std::string::npos,
          "drift reason states the new 1 s window length");
    CHECK(sink.anyLogContains("[ID] DRIFT filter=10000 ms, step=1000 ms"),
          "the 10 s drift window and its step are logged explicitly");
    CHECK(r.driftYawDegS.reason.find("Theil-Sen=") != std::string::npos,
          "drift publishes the Theil-Sen slope");
    CHECK(r.driftYawDegS.reason.find("half-IQR=") != std::string::npos,
          "drift publishes the window spread");
    CHECK(r.driftYawDegS.reason.find("tick-noise MAD=") != std::string::npos,
          "drift publishes the separately measured noise");
    CHECK(r.statusPollMs.valid && r.statusReplyMs.valid,
          "STATUS poll/reply measured from internal markers");
    CHECK(r.statusPollMs.n >= 10 && r.statusReplyMs.n >= 10,
          "STATUS fields have >=10 pairs");

    const std::string js = id.json();
    CHECK(js.find("\"quality\"") != std::string::npos, "JSON has quality section");
    for (const char *name : {"tauMs", "crossCoupling", "driftYawDegS",
                             "statusReplyMs", "quantDeg", "quantDegAlt"}) {
        const std::string key = std::string("\"") + name + "\": {\"repeatCount\":";
        CHECK(js.find(key) != std::string::npos,
              std::string("quality entry for ") + name);
    }
    CHECK(js.find("\"method\":\"median log-slope speed fit") != std::string::npos,
          "quality method label for tau");
    CHECK(js.find("\"spread\":") != std::string::npos, "quality spread present");
    CHECK(js.find("\"confidence\":") != std::string::npos, "quality confidence present");
    CHECK(r.quantDegAlt.valid && r.quantDegAlt.hasValue,
          "second quantization estimator produces a value");
    CHECK(r.quantDegAlt.method.find("median small") != std::string::npos,
          "second quant estimator has method label");
    CHECK(r.quantDeg.method.find("histogram80") != std::string::npos,
          "primary quant estimator keeps its own method label");
    CHECK(r.quantDeg.valid, "primary quant value not replaced by alternative");
    std::cout << "  quantDeg(histogram80)=" << r.quantDeg.value
              << " deg n=" << r.quantDeg.n
              << " | quantDegAlt(medianSmall)=" << r.quantDegAlt.value
              << " deg n=" << r.quantDegAlt.n
              << " tau n=" << r.tauMs.n << "/" << r.tauMs.repeatCount
              << " fronts cross n=" << r.crossCoupling.n << "/"
              << r.crossCoupling.repeatCount << " steps"
              << " drift=" << r.driftYawDegS.value << "/" << r.driftPitchDegS.value
              << " deg/s" << std::endl;
}

// ── 13. Без плато честно пишется нижняя граница, а не 30 °/с ────────────────
void testVmaxLowerBound()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.noPlateau = true;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "no-plateau cycle start");
    runFullCycle(id, sink);
    const auto &r = id.result();
    CHECK(!r.vmaxDegS.valid, "no plateau ⇒ vmax not certified");
    CHECK(r.vmaxDegS.reason.find("no clean plateau") != std::string::npos,
          "no-plateau reason is explicit");
    CHECK(std::fabs(r.vmaxDegS.value - 30.0) < 1e-9,
          "uncertified fitted 30 deg/s is NOT presented as a measurement");
    CHECK(r.vmaxLowerBound.hasValue, "attained speed recorded as lower bound");
    CHECK(!r.vmaxLowerBound.valid, "lower bound is not certified");
    CHECK(r.vmaxLowerBound.measured && !r.vmaxLowerBound.fitted,
          "lower bound is measured but uncertified");
    CHECK(r.vmaxLowerBound.n >= 3, "lower bound uses several P3 windows");
    CHECK(r.vmaxLowerBound.value > 0.0, "lower bound is the attained speed");
    CHECK(!r.valid, "overall validity stays false without a plateau");
    CHECK(id.json().find("\"vmaxLowerBound\"") != std::string::npos,
          "lower bound exported in JSON");
}

// ── 14. Отсутствие внутренних STATUS-маркеров ≠ подстановка 16 мс ───────────
void testNoStatusMarkersStaysFitted()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.provideStatusTiming = false;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "no-status cycle start");
    runFullCycle(id, sink);
    CHECK(!id.result().statusPollMs.valid, "poll stays invalid without markers");
    CHECK(!id.result().statusReplyMs.valid, "reply stays invalid without markers");
    CHECK(id.result().statusPollMs.reason.find("no internal STATUS") !=
          std::string::npos, "honest reason for absent poll markers");
    CHECK(!id.result().valid, "overall false while STATUS fields uncertified");
}

// ── 15. Нулевой дрейф НЕ выдаётся за сертифицированный регрессией ───────────
void testZeroDriftNotCertified()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.driftBiasYawDegS = 0.0;
    sink.driftBiasPitchDegS = 0.0;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "zero-drift cycle start");
    runFullCycle(id, sink);
    CHECK(!id.result().driftYawDegS.valid,
          "degenerate zero-slope regression stays fitted");
    CHECK(id.result().driftYawDegS.reason.find("Theil-Sen=") != std::string::npos,
          "zero-drift rejection publishes the robust estimator detail");
    CHECK(id.result().driftYawDegS.reason.find("measurement floor") != std::string::npos,
          "zero drift is rejected by the measurement floor, not faked");
}

// ── 15b. Устойчивый тренд: LS РАЗРУШЕН выбросами, median+Theil-Sen — нет ────
void testRobustTrendAgainstLsFailure()
{
    const double quantum = 0.00067;
    const double trueSlope = 0.04;   // deg/s, типичный бортовой дрейф
    std::vector<std::pair<std::int64_t, double>> p;
    for (int k = 0; k < 2000; ++k) {         // 40 с при 20 мс/такт (фильтр дрейфа берёт 10 с)
        const double t = k * 0.020;
        double y = std::round(trueSlope * t / quantum) * quantum;
        y += (k % 2 == 0 ? -0.0005 : 0.0005);  // измеримый шум такта
        if (k > 0 && k % 37 == 0)            // редкие «зависшие» кадры STATUS
            y += ((k / 37) % 2 == 0 ? 5.0 : -5.0);
        p.emplace_back(1000 + static_cast<std::int64_t>(k) * 20, y);
    }
    // Plain LS must fail on exactly this data (the board's R^2=0.039 case).
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (const auto &q : p) {
        const double t = (q.first - 1000) / 1000.0;
        sx += t; sy += q.second; sxx += t * t; sxy += t * q.second; syy += q.second * q.second;
    }
    const double n = static_cast<double>(p.size());
    const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);
    double ssRes = 0, ssTot = 0;
    const double intercept = (sy - slope * sx) / n, meanY = sy / n;
    for (const auto &q : p) {
        const double t = (q.first - 1000) / 1000.0;
        ssRes += std::pow(q.second - (intercept + slope * t), 2);
        ssTot += std::pow(q.second - meanY, 2);
    }
    const double r2 = 1.0 - ssRes / ssTot;
    CHECK(r2 < 0.5, std::string("LS R^2 must be rejected on spiky data, got ") +
          std::to_string(r2));

    const auto e = PlatformIdentifier::estimateRobustTrend(p);
    CHECK(e.ok, std::string("robust trend certifies the same drift: ") + e.detail);
    CHECK(e.windows >= PlatformIdentifier::kDriftMinWindows,
          std::string(">=10 independent windows, got ") + std::to_string(e.windows));
    CHECK(std::fabs(e.slopePerS - trueSlope) < 0.01,
          std::string("Theil-Sen recovers the true drift, got ") +
          std::to_string(e.slopePerS));
    CHECK(e.noisePerS > 0.0, "noise estimated separately from the slope");
    CHECK(e.spread < 0.5 * std::fabs(e.slopePerS), "window spread below 50% of median");

    // The 10 s budget itself: ten independent 1 s windows certify, while
    // nine seconds of samples still has fewer than ten windows and stays
    // uncertified with an explicit, honest reason.
    std::vector<std::pair<std::int64_t, double>> tenSec, nineSec;
    for (const auto &q : p) {
        if (q.first <= 1000 + PlatformIdentifier::kDriftWindowMs) tenSec.push_back(q);
        if (q.first <  1000 + 9 * PlatformIdentifier::kDriftIncrementMs)
            nineSec.push_back(q);
    }
    const auto fullBudget = PlatformIdentifier::estimateRobustTrend(tenSec);
    CHECK(fullBudget.ok && fullBudget.windows >= PlatformIdentifier::kDriftMinWindows,
          std::string("exactly 10 s certifies ten 1 s windows, got ") + fullBudget.detail);
    const auto shortBudget = PlatformIdentifier::estimateRobustTrend(nineSec);
    CHECK(!shortBudget.ok && shortBudget.windows < PlatformIdentifier::kDriftMinWindows,
          "nine seconds cannot certify ten independent windows");
    // With enough SPAN but too few usable frames per window, the estimator
    // publishes the honest "too few windows" reason instead of a fake value.
    std::vector<std::pair<std::int64_t, double>> sparse;
    for (size_t k = 0; k < tenSec.size(); k += 25) sparse.push_back(tenSec[k]);
    const auto sparseBudget = PlatformIdentifier::estimateRobustTrend(sparse);
    CHECK(!sparseBudget.ok, "sparse 1 s windows are not certified");
    CHECK(sparseBudget.detail.find("(too few windows)") != std::string::npos,
          "too-few-windows rejection publishes the honest reason");

    // Contradictory windows and an unsatisfiable window demand must stay UNCERTIFIED.
    std::vector<std::pair<std::int64_t, double>> mixed;
    for (const auto &q : p) {
        const double t = (q.first - 1000) / 1000.0;
        const double y = t < 20.0 ? trueSlope * t : trueSlope * 40.0 - trueSlope * t;
        mixed.emplace_back(q.first, y);
    }
    CHECK(!PlatformIdentifier::estimateRobustTrend(mixed).ok,
          "opposite-sign windows are rejected by the 50% spread gate");
    CHECK(!PlatformIdentifier::estimateRobustTrend(p,
              PlatformIdentifier::kDriftWindowStepMs,
              PlatformIdentifier::kDriftIncrementMs,
              4 * PlatformIdentifier::kDriftMinWindows + 1,
              PlatformIdentifier::kDriftMaxSpreadFraction).ok,
          "more windows than the available samples stay uncertified");
}

// ── 15c. Плата v6: залипшая wire-копия + jitter не уменьшают число фронтов ──
void testStaleWireFrontsStayIndependent()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.angleYaw = -20.0f; sink.anglePitch = 0.0f;   // 340° в знаковом круге = −20°
    sink.telAngleYaw = -20.0f; sink.telAnglePitch = 0.0f;
    sink.staleWireHold = true;
    sink.angleJitter = true;          // >sigThr(0.02°): old wire-quiet check failed
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, -20.0, 0.0), "stale-wire cycle start");
    int guard = 0;
    while (id.isRunning() && guard++ < 8000) stepCycle(id, sink);
    CHECK(!id.isRunning(), "stale-wire cycle completes");

    std::vector<int> frontIds, frontSteps;
    auto uniquePush = [](std::vector<int> &v, int x) {
        if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x);
    };
    for (const std::string &msg : sink.logs) {
        const size_t pos = msg.find("[ID] FRONT id=");
        if (pos == std::string::npos) continue;
        int fid = -1, step = -1;
        if (std::sscanf(msg.c_str() + pos, "[ID] FRONT id=%d step=%d", &fid, &step) == 2) {
            uniquePush(frontIds, fid);
            uniquePush(frontSteps, step);
        }
    }
    CHECK(frontIds.size() >= 3, std::string(">=3 unique issued front ids, got ") +
          std::to_string(frontIds.size()));
    CHECK(frontSteps.size() >= 3, std::string(">=3 unique step ids, got ") +
          std::to_string(frontSteps.size()));
    CHECK(sink.anyLogContains("quietBefore=issued"),
          "front protocol records issued-quiet authority");
    const auto &r = id.result();
    CHECK(r.tauMs.valid, std::string("tau certified despite stale wire copy: ") +
          r.tauMs.reason);
    CHECK(r.tauMs.repeatCount >= 3, "tau from >=3 independent fronts");
    // Tau/drift/bias belong to this agent's scope; dir/vmax have their own
    // gates and may stay uncertified in this deliberately broken-wire stand.
    CHECK(r.driftYawDegS.valid && r.driftPitchDegS.valid,
          "drift still measured with jittered angle frames");
    CHECK(r.biasYaw.valid && r.biasPitch.valid,
          "bias still derived from the measured drift under a stale wire copy");
    CHECK(std::fabs(r.biasYaw.value + r.driftYawDegS.value) < 1e-9 &&
          std::fabs(r.biasPitch.value + r.driftPitchDegS.value) < 1e-9,
          "wire bias = -drift in the stale-wire scenario too");
    std::cout << "  stale wire: unique fronts=" << frontIds.size()
              << " steps=" << frontSteps.size()
              << " tau n=" << r.tauMs.n << "/" << r.tauMs.repeatCount
              << " valid=" << (r.valid ? "true" : "false")
              << " reason=" << r.reason << " issued=" << id.issuedFrontCount()
              << " skipped=" << id.skippedStepCount() << std::endl;
}

// ── 16. Детерминированный стенд tau: синтетический step 200 мс ──────────────
double medianValue(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return (n % 2) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

// Идеальный отклик первого порядка с известным запаздыванием 4 такта (80 мс).
std::vector<double> syntheticStepSpeed(double tauMs, double dtMs, double amp,
                                       int count, int front, int delayTicks)
{
    std::vector<double> v(count, 0.0);
    for (int k = front + delayTicks + 1; k < count; ++k) {
        const double ageMs = static_cast<double>(k - front - delayTicks) * dtMs;
        v[k] = amp * (1.0 - std::exp(-ageMs / tauMs));
    }
    return v;
}

void testSyntheticTau200ms()
{
    const double dtMs = 20.0, tauTrue = 200.0, amp = 10.0;
    const int front = 60, delayTicks = 4;   // delay = 80 ms, как на плате
    const auto speed = syntheticStepSpeed(tauTrue, dtMs, amp, 200, front, delayTicks);

    std::vector<double> taus;
    for (int shift : {0, 2, 4}) {           // тот же multi-window набор, что в identifier
        const auto f = PlatformIdentifier::fitTauWindow(
            speed, front + delayTicks + shift, 12, dtMs, +1.0);
        CHECK(f.ok, std::string("synthetic +step fit ok, shift=") +
                    std::to_string(shift) + " r2=" + std::to_string(f.r2));
        if (f.ok) taus.push_back(f.tauMs);
    }
    CHECK(taus.size() == 3, "multi-window estimator produced 3 fits");
    const double med = medianValue(taus);
    CHECK(std::fabs(med - tauTrue) < 20.0,
          std::string("synthetic tau must be ~200 ms, got ") +
          std::to_string(med) + " ms");
    CHECK(med >= 2.0 * dtMs, "synthetic tau above physical floor");

    // Знак: отрицательная ступенька даёт тот же τ (лог-slope по модулю).
    std::vector<double> neg(speed);
    for (double &x : neg) x = -x;
    const auto fn = PlatformIdentifier::fitTauWindow(
        neg, front + delayTicks, 12, dtMs, -1.0);
    CHECK(fn.ok && std::fabs(fn.tauMs - tauTrue) < 20.0,
          std::string("negative step gives same tau, got ") +
          std::to_string(fn.tauMs) + " ms");

    // Реальный баг: 0.103405 «мс» — это 0.103405 с, т.е. 103 мс без ×1000.
    CHECK(!PlatformIdentifier::tauBelowPhysicalFloor(103.405, 20.0, 80.0),
          "unit bug value converted to ms is physically plausible");
    CHECK(PlatformIdentifier::tauBelowPhysicalFloor(0.103405, 20.0, 80.0),
          "unconverted 0.103405 must be rejected by the physical floor");

    std::cout << "  synthetic step tau=" << med << " ms (true " << tauTrue
              << " ms), windows=" << taus.size() << ":"
              << std::to_string(taus[0]) << "/" << std::to_string(taus[1])
              << "/" << std::to_string(taus[2]) << std::endl;
}

void testTauPhysicalFloorGuard()
{
    CHECK(PlatformIdentifier::tauBelowPhysicalFloor(0.103405, 20.0, 80.0),
          "tau=0.103405 ms with delay=80 ms ⇒ reject");
    CHECK(PlatformIdentifier::tauBelowPhysicalFloor(39.9, 20.0, 50.0),
          "tau just below 2*dt with delay>=50 ⇒ reject");
    CHECK(!PlatformIdentifier::tauBelowPhysicalFloor(40.0, 20.0, 50.0),
          "tau exactly 2*dt is not below the floor");
    CHECK(!PlatformIdentifier::tauBelowPhysicalFloor(200.0, 20.0, 80.0),
          "tau=200 ms with delay=80 ms ⇒ accept");
    CHECK(!PlatformIdentifier::tauBelowPhysicalFloor(30.0, 20.0, 20.0),
          "short delay is not enough evidence for a physical floor");

    // Поведение самого guard: поле становится fitted, warning уходит в лог,
    // служебное значение 225 мс НЕ подставляется.
    StubSink sink;
    PlatformIdentifier::Field f;
    f.set(0.103405, true, 3, "measured log-slope fit");
    CHECK(PlatformIdentifier::applyPhysicalFloorGuard(f, &sink, 0.103405, 20.0, 80.0),
          "guard rejects 0.103405 ms");
    CHECK(!f.valid && !f.measured && f.fitted, "rejected tau is not a measurement");
    CHECK(f.hasValue && std::fabs(f.value - 60.0) < 1e-9,
          "only the honest fitted default remains");
    CHECK(f.reason.find("tau below physical response floor") != std::string::npos,
          std::string("honest floor reason, got: ") + f.reason);
    CHECK(sink.anyLogContains("tau below physical response floor"),
          "warning logged for rejected tau");

    PlatformIdentifier::Field ok;
    ok.set(200.0, true, 3, "measured log-slope fit");
    CHECK(!PlatformIdentifier::applyPhysicalFloorGuard(ok, &sink, 200.0, 20.0, 80.0),
          "guard keeps a physically plausible tau");
    CHECK(ok.valid && ok.measured && std::fabs(ok.value - 200.0) < 1e-9,
          "plausible tau stays certified");
}

void testStatusMotionEstimator()
{
    MotionTraceCfg cfg;
    PlatformMotionEstimator est;
    est.reset();
    double angle = 0.0;
    std::vector<PlatformMotionSample> trace;
    for (int i = 0; i < 5; ++i) {
        const std::int64_t t0 = 1000 + i * 1500 + 100;
        appendMotionFront(cfg, trace, angle, t0, 40.0, 10.0);
        est.addCommand(t0, 10.0, 0.0);
    }
    for (const auto &s : trace) est.addAngle(0, s.tMs, s.deg);
    CHECK(est.sampleCount(0) > 100, "native STATUS ring has real 62 Hz frames");
    CHECK(est.commandCount() == 5, "five independent command fronts recorded");

    const auto e = est.estimate(0);
    std::cout << "  STATUS motion: fronts=" << e.fronts << " samples=" << e.samples
              << " accel=" << e.accelDegS2 << " aReal=" << e.aRealDegS2
              << " slew=" << e.slewDegS << " spread=" << e.spread
              << " R2=" << e.r2 << " valid=" << e.valid << std::endl;
    CHECK(e.valid, std::string("accel/slew/aReal certified from STATUS: ") + e.reason);
    CHECK(e.fronts >= static_cast<int>(PlatformMotionEstimator::kMinFronts),
          "median over >=3 independent fronts");
    CHECK(std::fabs(e.accelDegS2 - 40.0) < 8.0,
          "accel from first linear ramp ~40 deg/s² (not the fitted 200)");
    CHECK(std::fabs(e.aRealDegS2 - 40.0) < 8.0,
          "a_real from low-frequency component ~40 deg/s², no 100 Hz RX");
    CHECK(std::fabs(e.slewDegS - 10.0) < 2.0,
          "slew plateau measured ~10 deg/s (not the fitted 30)");
    CHECK(e.spread <= 0.5 * e.accelDegS2, "front spread <=50 % of median");
    CHECK(e.r2 >= 0.60, "ramp fit R²>=0.60");
    CHECK(e.reason.find("no 100 Hz RX") != std::string::npos,
          "honest method label: low-frequency STATUS estimate");

    // 12.5 Hz suppression on a stationary signal (no linear trend): the
    // >=3-frame STATUS median must attenuate the ripple itself.
    std::vector<double> raw;
    for (int i = 0; i < 100; ++i)
        raw.push_back(std::sin(2.0 * 3.141592653589793 * 12.5 *
                               i * cfg.dtMs / 1000.0));
    const auto sm = PlatformMotionEstimator::medianFilter(raw, 5);
    auto amp = [](const std::vector<double> &v) {
        double d = 0.0;
        for (size_t i = 4; i + 4 < v.size(); ++i) d = std::max(d, std::fabs(v[i]));
        return d;
    };
    const double rawDev = amp(raw), smoothDev = amp(sm);
    std::cout << "  12.5 Hz amplitude: raw=" << rawDev
              << " smoothed=" << smoothDev << std::endl;
    CHECK(smoothDev < 0.6 * rawDev,
          "5-frame STATUS median suppresses the 12.5 Hz component");
}

void testStatusMotionRejects()
{
    {   // Only two fronts: no certification even with a perfect ramp.
        MotionTraceCfg cfg; cfg.ripple = false; cfg.tail = false;
        PlatformMotionEstimator est; est.reset();
        double angle = 0.0;
        for (int i = 0; i < 2; ++i) {
            const std::int64_t t0 = 1000 + i * 1500 + 100;
            std::vector<PlatformMotionSample> trace;
            appendMotionFront(cfg, trace, angle, t0, 40.0, 10.0);
            est.addCommand(t0, 10.0, 0.0);
            for (const auto &s : trace) est.addAngle(0, s.tMs, s.deg);
        }
        const auto e = est.estimate(0);
        CHECK(!e.valid && e.fronts < 3, "two fronts never certify accel/slew");
        CHECK(e.reason.find("usable ramp fronts") != std::string::npos,
              "honest n<3 rejection reason");
    }
    {   // Frozen plant: a significant command with no angle change is NOT a ramp.
        PlatformMotionEstimator est; est.reset();
        for (std::int64_t t = 1000; t <= 4000; t += 16) est.addAngle(0, t, 3.0f);
        est.addCommand(1100, 10.0, 0.0);
        est.addCommand(2600, 10.0, 0.0);
        est.addCommand(4100, 10.0, 0.0);
        const auto e = est.estimate(0);
        CHECK(!e.valid, "frozen angle under command gives no certified accel");
    }
    {   // R² gate is a real rejection gate, not a label.
        std::vector<double> t, v;
        for (int i = 0; i < 8; ++i) {
            t.push_back(i * 0.02);
            v.push_back((i % 2) ? 5.0 : 0.0);
        }
        double a = 0.0, b = 0.0, r2 = 0.0;
        const bool ok = PlatformMotionEstimator::fitLine(t, v, a, b, r2);
        CHECK(ok && r2 < 0.60, "R² gate rejects a non-linear ramp");
    }
}

// ── 18. vmax: ≥5 consecutive held windows, flat attained v, safe corridor ──
void testVmaxPlateauWindows()
{
    {   // 12 increasing setpoints on a 4.6 deg/s plateau.
        std::vector<PlatformVmaxAttempt> a;
        for (int i = 0; i < 12; ++i) {
            PlatformVmaxAttempt x;
            x.cmdDegS = 4.0 + i * 1.0;
            x.attainedDegS = 4.6 + 0.01 * (i % 3);
            x.monotonic = true; x.holdMs = 1200.0; x.corridorDeg = 60.0;
            a.push_back(x);
        }
        const auto r = evaluatePlatformVmax(a, 15.0);
        CHECK(r.valid, std::string("clean plateau certified: ") + r.reason);
        CHECK(r.windows >= 5, ">=5 consecutive increasing setpoints");
        CHECK(std::fabs(r.valueDegS - 4.6) < 0.2, "plateau value is the attained speed");
        CHECK(r.spreadDegS < 0.2, "plateau spread is reported");
    }
    {   // Four windows only ⇒ not certified, lower bound is diagnostic.
        std::vector<PlatformVmaxAttempt> a;
        for (int i = 0; i < 4; ++i) {
            PlatformVmaxAttempt x;
            x.cmdDegS = 4.0 + i; x.attainedDegS = 4.6;
            x.monotonic = true; x.holdMs = 1200.0; x.corridorDeg = 60.0;
            a.push_back(x);
        }
        const auto r = evaluatePlatformVmax(a, 15.0, 3);  // must be clamped to 5
        CHECK(!r.valid, "minWindows=3 cannot relax the >=5 gate");
        CHECK(std::fabs(r.lowerBoundDegS - 4.6) < 1e-9 && r.lowerBoundN == 4,
              "attained speed kept as lower bound, not as vmax");
    }
    {   // Speed keeps rising with the setpoint — no plateau.
        std::vector<PlatformVmaxAttempt> a;
        for (int i = 0; i < 8; ++i) {
            PlatformVmaxAttempt x;
            x.cmdDegS = 4.0 + i; x.attainedDegS = 2.0 + 1.2 * i;
            x.monotonic = true; x.holdMs = 1200.0; x.corridorDeg = 60.0;
            a.push_back(x);
        }
        const auto r = evaluatePlatformVmax(a, 15.0);
        CHECK(!r.valid, "growing attained speed is not a plateau");
    }
    {   // Short hold / narrow corridor / mechanical stop are not plateau windows.
        std::vector<PlatformVmaxAttempt> a;
        for (int i = 0; i < 8; ++i) {
            PlatformVmaxAttempt x;
            x.cmdDegS = 4.0 + i; x.attainedDegS = 4.6;
            x.monotonic = true; x.holdMs = 600.0; x.corridorDeg = 25.0;
            a.push_back(x);
        }
        const auto r = evaluatePlatformVmax(a, 15.0);
        CHECK(!r.valid && r.lowerBoundN == 0, "unsafe windows excluded completely");
    }
    {   // A plateau at/above the safe ceiling is never certified.
        std::vector<PlatformVmaxAttempt> a;
        for (int i = 0; i < 8; ++i) {
            PlatformVmaxAttempt x;
            x.cmdDegS = 10.0 + i; x.attainedDegS = 15.5;
            x.monotonic = true; x.holdMs = 1200.0; x.corridorDeg = 60.0;
            a.push_back(x);
        }
        const auto r = evaluatePlatformVmax(a, 15.0);
        CHECK(!r.valid, "plateau above safe ceiling is not a certification");
    }
}

// ── Vertical (pitch / TPV) stops: real plateau vs. configured limit ─────────
// Synthetic NPV stop at ±58° (inside the ±60° safe envelope, deliberately
// different from the ±90° config):
// the safe sweep must publish the OBSERVED plateau value, never the config.
void testPitchStopsMeasured()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.pitchStopClamp = true;
    sink.pitchStopPosDeg = 58.0f;
    sink.pitchStopNegDeg = -58.0f;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "pitch-stop cycle starts");
    runFullCycle(id, sink);
    CHECK(!id.isRunning(), "pitch-stop cycle completes");
    const auto &r = id.result();
    CHECK(r.pitchStopPosDeg.measured && !r.pitchStopPosDeg.fitted,
          "positive stop plateau measured, not fitted");
    CHECK(r.pitchStopNegDeg.measured && !r.pitchStopNegDeg.fitted,
          "negative stop plateau measured, not fitted");
    CHECK(std::fabs(r.pitchStopPosDeg.value - 58.0) < 1.0,
          std::string("published positive stop is the observed plateau, not ±90: ") +
          std::to_string(r.pitchStopPosDeg.value));
    CHECK(std::fabs(r.pitchStopNegDeg.value + 58.0) < 1.0,
          std::string("published negative stop is the observed plateau, not ±90: ") +
          std::to_string(r.pitchStopNegDeg.value));
    CHECK(r.pitchStopPosDeg.n >= 3 && r.pitchStopNegDeg.n >= 3,
          std::string("plateau sample counts recorded: ") +
          std::to_string(r.pitchStopPosDeg.n) + "/" +
          std::to_string(r.pitchStopNegDeg.n));
    CHECK(std::isfinite(r.pitchStopPosDeg.spread) &&
          std::isfinite(r.pitchStopNegDeg.spread),
          "plateau spread is a finite quality metric");
    CHECK(r.pitchStopPosDeg.reason.find("plateau") != std::string::npos,
          "honest positive-stop reason names the plateau");
    const std::string j = id.json();
    CHECK(j.find("\"pitchStopPosDeg\"") != std::string::npos &&
          j.find("\"pitchStopNegDeg\"") != std::string::npos,
          "both stop fields are published in JSON");
    CHECK(sink.anyLogContains("PITCH_STOP scan"), "safe sweep is logged");
}

// No plateau ⇒ measured=false with an honest reason. A measured stop alone
// must never certify the model: keep the mandatory motion group absent and
// verify the hierarchy still fails overall validity.
void testPitchStopDoesNotCertify()
{
    {   // No stop plateau at all (no clamp): fields stay fitted.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.provideMotion = false;
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0, 0), "no-plateau cycle starts");
        runFullCycle(id, sink);
        const auto &r = id.result();
        CHECK(!r.pitchStopPosDeg.measured && r.pitchStopPosDeg.fitted,
              "no plateau ⇒ positive stop stays fitted");
        CHECK(!r.pitchStopNegDeg.measured && r.pitchStopNegDeg.fitted,
              "no plateau ⇒ negative stop stays fitted");
        CHECK(r.pitchStopPosDeg.reason.find("no angle plateau") != std::string::npos,
              "honest reason when the stop was not measured");
        CHECK(!r.valid, "missing mandatory motion group keeps model invalid");
    }
    {   // Plateau measured, but a mandatory field group is still absent.
        StubSink sink;
        sink.baseline = goodBaseline();
        sink.provideMotion = false;
        sink.pitchStopClamp = true;
        PlatformIdentifier id(&sink, "/tmp");
        CHECK(id.start(sink.baseline, 0, 0), "measured-stop cycle starts");
        runFullCycle(id, sink);
        const auto &r = id.result();
        CHECK(r.pitchStopPosDeg.measured && r.pitchStopNegDeg.measured,
              "stops measured even though the model is not certified");
        CHECK(!r.valid, "measured stop alone must NOT make the model valid");
        CHECK(r.reason.find("some fields could not be measured") != std::string::npos,
              "honest overall reason preserved for the unmeasured mandatory fields");
    }
}

// E2 — a pitch front must never drive the platform onto the ±90° stop.
// The plant here has NO clamp at 60°: only the identifier's safe-amplitude
// gate can stop the sweep. Max |pitch| over the whole cycle must stay inside
// the ±60° envelope (small one-tick overshoot allowed by the 20 ms cadence).
void testPitchSafeAmplitude()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.pitchStopClamp = true;
    sink.pitchStopPosDeg = 90.0f;   // plant would allow the hard stop
    sink.pitchStopNegDeg = -90.0f;
    sink.driftBiasPitchDegS = 0.0;  // isolate COMMAND-driven amplitude
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "safe-amplitude cycle starts");
    runFullCycle(id, sink);
    CHECK(!id.isRunning(), "safe-amplitude cycle completes");
    CHECK(sink.maxAbsPitch <= PlatformIdentifier::kPitchSafeFromCenterDeg + 1.0,
          std::string("pitch stayed inside the safe envelope, got ") +
          std::to_string(sink.maxAbsPitch));
}

// E2 — if the stop is nevertheless reached and SETPOS cannot recover, the
// identifier must report hardware_limit with the observed angle, NOT the
// misleading 30 s motor_zero_timeout, and must never certify the model.
void testVerticalStopReportsHardwareLimit()
{
    StubSink sink;
    sink.baseline = goodBaseline();
    sink.simulateVerticalHardStop = true;
    // Absolute tick numbers moved with the faster P0/P1/P2 cadence and the
    // early sweep exit. Arm the mechanical stop from the identifier's OWN
    // "PITCH_STOP scan" log (i.e. inside P2, before the P3 entry barrier) so
    // the scenario under test is identical, not tied to a stale tick count.
    sink.hardStopAfterTicks = 1000000;
    PlatformIdentifier id(&sink, "/tmp");
    CHECK(id.start(sink.baseline, 0, 0), "hard-stop cycle starts");
    int guard = 0;
    bool stopArmed = false;
    while (id.isRunning() && guard++ < 8000) {
        if (!stopArmed && sink.anyLogContains("PITCH_STOP scan")) {
            sink.hardStopAfterTicks = sink.plantTickCount + 20;
            stopArmed = true;
        }
        stepCycle(id, sink);
    }
    CHECK(stopArmed, "mechanical stop armed inside the bounded P2 sweep");
    CHECK(!id.isRunning(), "hard-stop cycle aborted");
    CHECK(guard < 8000, "hard-stop verdict arrived within the tick budget");
    CHECK(id.result().reason.find("hardware_limit_vertical_stop") != std::string::npos,
          std::string("honest hardware-limit reason, got ") + id.result().reason);
    CHECK(id.result().reason.find("motor_zero_timeout after") == std::string::npos,
          "no misleading motor_zero_timeout verdict for a mechanical stop");
    CHECK(!id.result().valid, "hard-stop abort never certifies the model");
    CHECK(sink.anyLogContains("hardware_limit_vertical_stop"),
          "hard-stop verdict is logged with the observed angle");
    CHECK(sink.restoreCount == 1, "baseline limits restored after the abort");
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const bool onlyGrace = argc > 1 && std::strcmp(argv[1], "freeze_grace") == 0;
    const bool onlyQuality = argc > 1 && std::strcmp(argv[1], "quality") == 0;
    const bool onlyMotion = argc > 1 && std::strcmp(argv[1], "motion") == 0;
    if (onlyMotion) {
        testStatusMotionEstimator();
        testStatusMotionRejects();
        testVmaxPlateauWindows();
        if (g_fail == 0)
            std::cout << "platform STATUS-motion tests: ALL PASS" << std::endl;
        else
            std::cerr << "platform STATUS-motion tests: " << g_fail
                      << " FAILURES" << std::endl;
        return g_fail == 0 ? 0 : 1;
    }
    if (onlyQuality) {
        testSyntheticTau200ms();
        testQualityAndRepeatability();
        testVmaxLowerBound();
        testNoStatusMarkersStaysFitted();
        testZeroDriftNotCertified();
        testRobustTrendAgainstLsFailure();
        if (g_fail == 0)
            std::cout << "platform_identifier quality tests: ALL PASS" << std::endl;
        else
            std::cerr << "platform_identifier quality tests: " << g_fail
                      << " FAILURES" << std::endl;
        return g_fail == 0 ? 0 : 1;
    }
    if (onlyGrace) {
        testSettleHold();
        testExternalCommandDuringSettle();
        testFreezeGrace();
        if (g_fail == 0)
            std::cout << "platform_identifier freeze/settle tests: ALL PASS" << std::endl;
        else
            std::cerr << "platform_identifier freeze/settle tests: " << g_fail
                      << " FAILURES" << std::endl;
        return g_fail == 0 ? 0 : 1;
    }
    testSetLimitsMandatory();
    testHomeZeroBarrierFailures();
    testRepeatedHomeZeroBarrier();
    testNarrowCorridor();
    testCorridorUsesFreshTelemetry();
    testStepDirectionFromTelemetry();
    testFrontsSignFlipOneHzAvailability();
    testNativeAngleStreamShortSteps();
    testPitchNearLimitNoFreeze();
    testFreezeSparseTelemetryMovingAngle();
    testFreezeFastTelemetryTwoSeconds();
    testRestoreOnStopAndException();
    testHardwareLimitSignatures();
    testAngleSourceConfirmation();
    testBusyGate();
    testSettleHold();
    testExternalCommandDuringSettle();
    testFreezeGrace();
    testCleanPlateau();
    testPitchStopsMeasured();
    testPitchStopDoesNotCertify();
    testPitchSafeAmplitude();
    testVerticalStopReportsHardwareLimit();
    testNoNativeMotionStaysFitted();
    testSettingsRoundTrip();
    testSyntheticTau200ms();
    testTauPhysicalFloorGuard();
    testQualityAndRepeatability();
    testVmaxLowerBound();
    testNoStatusMarkersStaysFitted();
    testZeroDriftNotCertified();
    testRobustTrendAgainstLsFailure();
    testStaleWireFrontsStayIndependent();
    testStatusMotionEstimator();
    testStatusMotionRejects();
    testVmaxPlateauWindows();
    if (g_fail == 0)
        std::cout << "platform_identifier tests: ALL PASS" << std::endl;
    else
        std::cerr << "platform_identifier tests: " << g_fail << " FAILURES" << std::endl;
    return g_fail == 0 ? 0 : 1;
}
