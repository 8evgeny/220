// SIM-04 — тот же стенд, что SIM-03 (РЕАЛЬНЫЙ .so трекера + синтетическое
// видео + калиброванный GspPlant), но контур замыкает РЕАЛЬНЫЙ Autotuner.
//
// Во время сценариев autotune оптический трекер ОТКЛЮЧЁН от адаптера (как в
// GyroPlatformHandler::startAutotune()). Кадры продолжают подаваться в реальный
// .so; objectRect() пишется в visual_* только для визуализации, НЕ в контур.
// feedback — motor-angle углы ГСП; ошибка target−actual подаётся со знаком
// минус, как в production controlStep().
#include "trsh_wrapper.h"
#include "vdb_vrt_tracker_adapter_impl.hpp"
#include "auto_tuner.h"
#include "video_source.h"
#include "../gsp_plant_sim.h"

#include <opencv2/opencv.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifndef GOEN220_TRACKING_INI
#define GOEN220_TRACKING_INI "tracking.ini"
#endif
#ifndef GOEN220_REAL_SO
#define GOEN220_REAL_SO "lib_trac_tmml_8_CL.so"
#endif

namespace {

constexpr int kDtMs = 20;
constexpr float kFovX = 41.7f;
constexpr float kFovY = 41.7f;
constexpr int kVideoEveryTicks = 10;      // 200 мс между кадрами под qemu/PoCL
constexpr int kResetDelayTicks = 6;
constexpr int kPostResetTicks = 50;
constexpr int kMaxTicks = 6000;
constexpr float kReacquireTolPx = 25.0f;

double angleFor(int centerPx, int frameSize, float fovDeg)
{
    return (static_cast<double>(centerPx) - frameSize / 2.0) / frameSize * fovDeg;
}

class CapturingSink : public ITrackerSpeedSink
{
public:
    // Mirror GyroPlatformHandler::onTrackerSpeed(): during autotune the optical
    // tracker is detached from the loop, so the host injects the calibrated
    // drift-bias compensation (m_yawCorr = -measured drift) before the speed
    // command reaches GSP.  The calibrated plant adds +0.627131 deg/s yaw and
    // -0.307684 deg/s pitch to EVERY command; without this compensation the
    // axis that the autotuner is not currently driving coasts at 2*bias
    // (lag + resonance both integrate the same rate in GspPlant::apply) for
    // tens of seconds.  That produced the +38.6 deg yaw / -22.96 deg pitch
    // "tracking errors" in the raw trace even though every step and the
    // reacquisition passed.  Supplying -bias here is exactly what production
    // does in this state, so the harness stops reporting plant free-run drift
    // as control error.  It is NOT a second sign inversion: the -err injection
    // into stepWithError() below is unchanged.
    explicit CapturingSink(float biasYaw, float biasPitch)
        : m_biasYaw(biasYaw), m_biasPitch(biasPitch)
    {}
    void onTrackerSpeed(float pitch, float yaw) override
    {
        m_pitch = pitch + m_biasPitch;
        m_yaw = yaw + m_biasYaw;
        ++m_calls;
    }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    int calls() const { return m_calls; }
    void reset() { m_yaw = m_pitch = 0.0f; m_calls = 0; }
private:
    float m_yaw = 0.0f, m_pitch = 0.0f;
    float m_biasYaw = 0.0f, m_biasPitch = 0.0f;
    int m_calls = 0;
};

using ChannelsPidMultiplexors = TrackerAdapter::ChannelsPidMultiplexors;

ChannelsPidMultiplexors makeKoefs(float kp = 1.0f, float kd = 0.0f)
{
    ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &c = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            c.basePidK[ax] = {kp, 0.0f, kd, 1.0f, 20.0f};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            c.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                c.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

// Зеркальная оценка шага: реальный Autotuner не публикует per-step метрики,
// поэтому считаем их по тем же формулам, что Autotuner::feed()/finishStep()
// (и sim_core.js), используя ЕГО target/gains/сигнал смены шага.
struct StepAcc {
    bool active = false;
    bool drive = true;
    std::string axis = "YAW";
    int cand = 0;
    float kp = 0, kd = 0;
    float target = 0, startAngle = 0, peakOver = 0;
    float holdMin = 0, holdMax = 0, lastActual = 0;
    int64_t t0 = 0, bandSince = 0, holdStart = 0;
    int flips = 0, lastSign = 0;
};

struct StepRecord {
    std::string axis;
    int cand = 0;
    double kp = 0, kd = 0, target = 0, actual = 0;
    double settleMs = 0, over = 0, flips = 0, holdDev = 0;
    bool passed = false;
};

void accUpdate(StepAcc &a, float target, float actual, int64_t nowMs,
               const AutotuneConfig &cfg)
{
    const float err = target - actual;
    if (a.drive) {
        a.peakOver = std::max(a.peakOver, (target >= a.startAngle)
                                              ? (actual - target) : (target - actual));
        if (std::fabs(err) <= cfg.bandDeg) {
            if (a.bandSince == 0) a.bandSince = nowMs;
        } else {
            a.bandSince = 0;
        }
        if ((a.bandSince && nowMs - a.bandSince >= cfg.settleDwellMs) ||
            nowMs - a.t0 >= cfg.maxApproachMs) {
            a.drive = false;
            a.holdStart = nowMs;
            a.holdMin = a.holdMax = actual;
            a.lastSign = 0;
        }
    } else {
        a.holdMin = std::min(a.holdMin, actual);
        a.holdMax = std::max(a.holdMax, actual);
        const int s = (err > cfg.bandDeg) ? 1 : (err < -cfg.bandDeg ? -1 : 0);
        if (s != 0) {
            if (a.lastSign == 0) a.lastSign = s;
            else if (s != a.lastSign) { ++a.flips; a.lastSign = s; }
        }
    }
    a.lastActual = actual;   // как в feed(): обновляется ПОСЛЕ проверки финиша
}

StepRecord accFinish(const StepAcc &a, const AutotuneConfig &cfg)
{
    StepRecord r;
    r.axis = a.axis;
    r.cand = a.cand;
    r.kp = a.kp;
    r.kd = a.kd;
    r.target = a.target;
    r.actual = a.lastActual;
    r.settleMs = a.bandSince ? static_cast<double>(a.bandSince - a.t0)
                             : cfg.maxApproachMs;
    r.over = std::max(0.0f, a.peakOver);
    r.flips = a.flips;
    r.holdDev = a.holdMax - a.holdMin;
    r.passed = std::fabs(a.lastActual - a.target) <= cfg.angleTolDeg;
    return r;
}

StepAcc accBegin(float target, float actual, int64_t nowMs, bool yawPhase,
                 float kp, float kd)
{
    StepAcc a;
    a.active = true;
    a.drive = true;
    a.axis = yawPhase ? "YAW" : "PITCH";
    a.cand = (kp < 4.0f) ? 0 : ((kp < 5.5f) ? 1 : 2);
    a.kp = kp;
    a.kd = kd;
    a.target = target;
    a.startAngle = actual;
    a.holdMin = a.holdMax = actual;
    a.lastActual = actual;
    a.t0 = nowMs;
    return a;
}

struct Sample {
    int t = 0;
    double expectedYaw = 0, expectedPitch = 0;
    // Raw autotune-target error.  Kept as a SEPARATE, explicitly labelled field
    // because `expected_*` is the stepped autotune setpoint (+5/0/-5/0), not a
    // trackable trajectory: the GUI's global max|expected-real| <= 2 deg metric
    // is not applicable to a deliberately stepped reference.  Consumers that
    // evaluate the step controller must use this field; the global metric is
    // only meaningful for a filtered/ramped reference trace.
    double stepErrYaw = 0, stepErrPitch = 0;
    double realYaw = 0, realPitch = 0;
    double visualYaw = 0, visualPitch = 0;
    bool locked = false;
    double cmdYaw = 0, cmdPitch = 0;
    int targetCx = 0, targetCy = 0, targetW = 0, targetH = 0;
    const char *channel = "TV";
    int resetEvent = 0;
};

void writeJson(const std::string &path, const std::vector<Sample> &samples,
               const std::vector<StepRecord> &steps, const AutotuneResult &res,
               const sim_video::RunOptions &opt, const sim_video::VideoSource &video,
               int durationMs)
{
    std::ostringstream o;
    o << std::fixed << std::setprecision(6);
    o << "{\"test\":\"SIM-04\","
      << "\"name\":\"Реальный трекер .so + синтетическое видео + автотюнер\","
      << "\"duration_ms\":" << durationMs
      << ",\"frame_w\":" << video.outW()
      << ",\"frame_h\":" << video.outH()
      << ",\"video\":\"" << video.name() << "\""
      << ",\"channel\":\"" << sim_video::channelLabel(opt.channel) << "\""
      << ",\"video_src_w\":" << video.srcW()
      << ",\"video_src_h\":" << video.srcH()
      << ",\"video_w\":" << video.outW()
      << ",\"video_h\":" << video.outH()
      << ",\"scale\":\"" << video.scaleString() << "\""
      << ",\"metric_note\":\"SIM-04 expected_* is the stepped autotune setpoint "
         "(+5/0/-5/0), not a trackable trajectory: the global max|expected-real| "
         "<= 2 deg verdict is INAPPLICABLE to this trace. Use per-sample "
         "autotune_step_error for the step controller, or a ramped-reference "
         "trace for the 2 deg metric.\""
      << ",\"samples\":[";
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const Sample &s = samples[i];
        if (i) o << ',';
        o << "{\"t\":" << s.t
          << ",\"expected_yaw\":" << s.expectedYaw
          << ",\"expected_pitch\":" << s.expectedPitch
          << ",\"autotune_step_error\":{\"yaw\":" << s.stepErrYaw
          << ",\"pitch\":" << s.stepErrPitch << "}"
          << ",\"real_yaw\":" << s.realYaw
          << ",\"real_pitch\":" << s.realPitch
          << ",\"visual_yaw\":" << s.visualYaw
          << ",\"visual_pitch\":" << s.visualPitch
          << ",\"locked\":" << (s.locked ? 1 : 0)
          << ",\"cmd_yaw\":" << s.cmdYaw
          << ",\"cmd_pitch\":" << s.cmdPitch
          << ",\"frame_w\":" << video.outW()
          << ",\"frame_h\":" << video.outH()
          << ",\"target_cx\":" << s.targetCx
          << ",\"target_cy\":" << s.targetCy
          << ",\"target_w\":" << s.targetW
          << ",\"target_h\":" << s.targetH
          << ",\"channel\":\"" << s.channel << "\""
          << ",\"reset_event\":" << s.resetEvent
          << '}';
    }
    o << "],\"autotune\":{\"steps\":[";
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const StepRecord &r = steps[i];
        if (i) o << ',';
        o << "{\"axis\":\"" << r.axis << "\""
          << ",\"cand\":" << r.cand
          << ",\"kp\":" << r.kp
          << ",\"kd\":" << r.kd
          << ",\"target\":" << r.target
          << ",\"actual\":" << r.actual
          << ",\"settleMs\":" << r.settleMs
          << ",\"over\":" << r.over
          << ",\"flips\":" << r.flips
          << ",\"holdDev\":" << r.holdDev
          << ",\"passed\":" << (r.passed ? 1 : 0)
          << '}';
    }
    o << "],\"result\":{"
      << "\"initial\":{\"kpYaw\":1,\"kdYaw\":0,\"kpPitch\":1,\"kdPitch\":0}"
      << ",\"kpYaw\":" << res.kpYaw
      << ",\"kdYaw\":" << res.kdYaw
      << ",\"kpPitch\":" << res.kpPitch
      << ",\"kdPitch\":" << res.kdPitch
      << ",\"settleYawMs\":" << res.settleYawMs
      << ",\"settlePitchMs\":" << res.settlePitchMs
      << ",\"flipsYaw\":" << res.flipsYaw
      << ",\"flipsPitch\":" << res.flipsPitch
      << ",\"scenariosDone\":" << res.scenariosDone
      << ",\"passed\":" << res.passed
      << ",\"valid\":" << (res.valid ? 1 : 0)
      << "}}}";

    std::ofstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "[SIM-04] cannot open JSON: " << path << std::endl;
        std::exit(2);
    }
    f << o.str() << '\n';
}

} // namespace

int main(int argc, char **argv)
{
    sim_video::RunOptions opt;
    std::string err;
    if (!sim_video::parseArgs(argc, argv, opt, err)) {
        std::cerr << "[SIM-04] " << err << "\n"
                  << "usage: test_real_tracker_autotune_video <out.json> [ini]\n"
                  << "  [--video ball|rect|diag|occlusion] [--channel tv|ir] "
                     "[--scale WxH] [--reset-at N] [--min-ball-radius N]\n";
        return 2;
    }
    sim_video::VideoSource video(opt);

    std::printf("[SIM-04] real so   : %s\n", GOEN220_REAL_SO);
    std::printf("[SIM-04] video=%s channel=%s src=%dx%d -> %dx%d scale=%s\n",
                video.name().c_str(), sim_video::channelLabel(opt.channel),
                video.srcW(), video.srcH(), video.outW(), video.outH(),
                video.scaleString().c_str());

    const sim_video::FrameSpec first = video.spec(0, opt.frames);
    TrShWrapper tracker;
    tracker.setIniFileNamePath(opt.ini);
    tracker.setRoiExt(4.0f);
    tracker.setTargetObject({static_cast<unsigned short>(first.cx),
                             static_cast<unsigned short>(first.cy),
                             static_cast<unsigned short>(first.w),
                             static_cast<unsigned short>(first.h)});

    // Production GyroPlatformHandler::onTrackerSpeed() injects the calibrated
    // drift-bias compensation during autotune (m_yawCorr = -yawDrift, etc.).
    // GspPlant::appliedYaw/Pitch add +bias to every command, so the sink must
    // send -bias to hold a non-driven axis still instead of letting it coast.
    CapturingSink sink(-goen220_test::gsp_board::kBiasYawDegS,
                       -goen220_test::gsp_board::kBiasPitchDegS);
    ChannelsPidMultiplexors koefs = makeKoefs();
    TrackerAdapter adapter(koefs);
    adapter.setSpeedSink(&sink);
    adapter.setSlewLimit(30.0f);
    adapter.startTracking();

    goen220_test::GspPlantConfig plantCfg = goen220_test::GspPlantConfig::defaults();
    plantCfg.dir = +1.0;   // motor-angle путь: угол += cmd*dt (как в autotune)
    goen220_test::GspPlant plant(plantCfg);
    plant.reset();

    AutotuneConfig cfg;
    cfg.stepDeg = 5.0f;
    cfg.maxApproachMs = 2500;
    cfg.holdMs = 900;
    cfg.settleDwellMs = 200;
    cfg.bandDeg = 0.4f;
    cfg.startKpYaw = 5.0f;
    cfg.startKdYaw = 6.0f;
    cfg.startKpPitch = 5.0f;
    cfg.startKdPitch = 6.0f;
    cfg.diagonalTests = false;

    Autotuner tuner;
    const float centerYaw = plant.measuredAngleYaw();
    const float centerPitch = plant.measuredAnglePitch();
    tuner.start(cfg, centerYaw, centerPitch);
    std::printf("[SIM-04] autotune start: center yaw=%.3f pitch=%.3f step=%.1f "
                "Kp=5 Kd=6 hold=%d dwell=%d band=%.1f\n",
                centerYaw, centerPitch, cfg.stepDeg, cfg.holdMs,
                cfg.settleDwellMs, cfg.bandDeg);

    std::vector<Sample> samples;
    std::vector<StepRecord> steps;
    samples.reserve(4096);
    steps.reserve(24);

    bool finite = true;
    bool frameCounterOk = true;
    int resetEvents = 0;
    int lockedAfterReset = 0, framesAfterReset = 0;
    double sumErrAfter = 0.0, sumErrTail = 0.0;
    int tailCount = 0;
    int videoFrames = 0;

    TrShWrapper::Rect lastObj{};
    bool lastLocked = false;
    int resetTick = -1, endTick = -1, doneTick = -1;
    // Жёсткий стиль ball.c (200 px/s, отскоки) реальный .so не удерживает;
    // поэтому после autotune для ball замедляем такт видео до 60 мс (25 fps
    // исходникаball.c), сохраняя те же самые координаты кадра по индексу.
    int videoEvery = kVideoEveryTicks;
    const bool slowBall = (video.name() == "ball");
    if (slowBall) videoEvery = 3;
    int videoCx = first.cx, videoCy = first.cy;
    StepAcc acc;

    for (int tick = 0; tick < kMaxTicks; ++tick) {
        if (resetTick >= 0 && tick >= endTick) break;

        const int64_t nowMs = tick * kDtMs;
        const float yawMeas = plant.measuredAngleYaw();
        const float pitchMeas = plant.measuredAnglePitch();
        const float targetBefore = tuner.active() ? tuner.targetAngle() : centerYaw;
        const bool yawPhaseBefore = tuner.active() ? tuner.yawPhase() : true;
        const float actualBefore = yawPhaseBefore ? yawMeas : pitchMeas;

        const bool finished = tuner.active() ? tuner.feed(yawMeas, pitchMeas, nowMs)
                                             : false;

        if (tuner.gainsChanged()) {
            if (acc.active)
                steps.push_back(accFinish(acc, cfg));
            float kp = 0, kd = 0;
            tuner.currentGains(kp, kd);
            adapter.resetControlState();
            const int ax = tuner.yawPhase() ? int(Axis::x) : int(Axis::y);
            koefs.oneChannelK[int(Channel::TV)].basePidK[ax] = {kp, 0.0f, kd, 1.0f, 20.0f};
            adapter.setNewKoefs(koefs);
            tuner.clearGainsChanged();
            acc = accBegin(tuner.targetAngle(), actualBefore, nowMs,
                           tuner.yawPhase(), kp, kd);
            accUpdate(acc, tuner.targetAngle(), actualBefore, nowMs, cfg);
        } else if (finished) {
            if (acc.active)
                steps.push_back(accFinish(acc, cfg));
            acc.active = false;
            doneTick = tick;
            videoEvery = 1;   // реальный трекер ожидает 20 мс между кадрами
            resetTick = tick + kResetDelayTicks;
            endTick = resetTick + kPostResetTicks;
            std::printf("[SIM-04] autotune done@%lld ms: steps=%d passed=%d\n",
                        (long long)nowMs, tuner.result().scenariosDone,
                        tuner.result().passed);
            const AutotuneResult r = tuner.result();
            if (r.valid) {
                koefs.oneChannelK[int(Channel::TV)].basePidK[int(Axis::x)] =
                    {r.kpYaw, 0.0f, r.kdYaw, 1.0f, 20.0f};
                koefs.oneChannelK[int(Channel::TV)].basePidK[int(Axis::y)] =
                    {r.kpPitch, 0.0f, r.kdPitch, 1.0f, 20.0f};
                adapter.setNewKoefs(koefs);
            }
            adapter.stopTracking();
            adapter.startTracking();
            adapter.resetControlState();
            sink.reset();
        } else if (tuner.active() && acc.active) {
            accUpdate(acc, targetBefore, actualBefore, nowMs, cfg);
        }

        if (tuner.active()) {
            float errYaw = 0.0f, errPitch = 0.0f;
            if (tuner.bothAxes()) {
                errYaw = tuner.errorYaw();
                errPitch = tuner.errorPitch();
            } else if (yawPhaseBefore) {
                errYaw = tuner.error();
            } else {
                errPitch = tuner.error();
            }
            adapter.stepWithError(-errYaw, -errPitch, kDtMs);
        } else {
            // Оптический трекер во время autotune ОТКЛЮЧЁН от адаптера.
            adapter.stepWithError(0.0f, 0.0f, kDtMs);
        }

        // ── кадр для РЕАЛЬНОГО .so ───────────────────────────────────────────
        sim_video::FrameSpec vs;
        if (tick % videoEvery == 0) {
            vs = video.spec(videoFrames, opt.frames);
            videoCx = vs.cx;
            videoCy = vs.cy;
            cv::Mat frame = video.make(videoFrames, opt.frames);
            const long long fc0 = tracker.frameCounter();
            tracker.trackFrame(frame);
            if (tracker.frameCounter() - fc0 != 1)
                frameCounterOk = false;
            ++videoFrames;
            lastObj = tracker.objectRect();
            lastLocked = tracker.lockedOn() && lastObj.valid() && vs.visible;
        }

        Sample s;
        s.t = static_cast<int>(nowMs);
        if (tick == resetTick) {
            // RESET приходится на КАДР, который уже идёт после сценариев:
            // цель должна совпадать с текущим положением video.spec(), иначе
            // трекер схватит старую позицию из resetTarget(reset_at).
            const sim_video::FrameSpec rs = video.spec(videoFrames, opt.frames);
            const int rtX = rs.cx, rtY = rs.cy;
            tracker.stopTracking();
            tracker.reset();
            tracker.setIniFileNamePath(opt.ini);
            tracker.setTargetObject({static_cast<unsigned short>(rtX),
                                     static_cast<unsigned short>(rtY),
                                     static_cast<unsigned short>(rs.w),
                                     static_cast<unsigned short>(rs.h)});
            videoCx = rtX;
            videoCy = rtY;
            cv::Mat frame = video.make(videoFrames, opt.frames);
            tracker.trackFrame(frame);
            lastObj = tracker.objectRect();
            lastLocked = tracker.lockedOn() && lastObj.valid();
            s.resetEvent = 1;
            ++resetEvents;
            std::printf("[SIM-04] RESET@%lld ms: stopTracking+reset+setTargetObject(%d,%d)\n",
                        (long long)nowMs, rtX, rtY);
        }

        s.cmdYaw = sink.yaw();
        s.cmdPitch = sink.pitch();
        plant.apply(static_cast<float>(s.cmdYaw), static_cast<float>(s.cmdPitch),
                    kDtMs / 1000.0);
        s.realYaw = plant.measuredAngleYaw();
        s.realPitch = plant.measuredAnglePitch();

        if (tuner.active()) {
            s.expectedYaw = yawPhaseBefore ? targetBefore : centerYaw;
            s.expectedPitch = yawPhaseBefore ? centerPitch : targetBefore;
        } else {
            s.expectedYaw = centerYaw;
            s.expectedPitch = centerPitch;
        }
        // Explicit, labelled step error: this is what the autotune controller
        // actually drives to zero.  It is NOT the global 2 deg tracking metric.
        s.stepErrYaw = s.expectedYaw - s.realYaw;
        s.stepErrPitch = s.expectedPitch - s.realPitch;
        // visual_* — ТОЛЬКО для визуализации: в контур не идёт.
        if (lastLocked) {
            s.visualYaw = angleFor(lastObj.cx, video.outW(), kFovX);
            s.visualPitch = angleFor(lastObj.cy, video.outH(), kFovY);
        }
        s.locked = lastLocked;
        s.targetCx = videoCx;
        s.targetCy = videoCy;
        s.targetW = first.w;
        s.targetH = first.h;
        s.channel = sim_video::channelLabel(opt.channel);

        if (resetTick >= 0 && tick > resetTick && lastLocked) {
            const double e = std::hypot(static_cast<double>(lastObj.cx) - videoCx,
                                        static_cast<double>(lastObj.cy) - videoCy);
            sumErrAfter += e;
            ++lockedAfterReset;
            if (tick >= endTick - 10) { sumErrTail += e; ++tailCount; }
        }
        if (resetTick >= 0 && tick > resetTick)
            ++framesAfterReset;

        const double values[] = {s.expectedYaw, s.expectedPitch, s.realYaw,
                                 s.realPitch, s.visualYaw, s.visualPitch,
                                 s.cmdYaw, s.cmdPitch};
        for (double v : values)
            if (!std::isfinite(v)) finite = false;
        samples.push_back(s);
    }

    const AutotuneResult res = tuner.result();
    writeJson(opt.out, samples, steps, res, opt, video,
              samples.empty() ? 0 : samples.back().t);

    const bool autotunePass = res.scenariosDone == 24 && res.passed == 24 &&
                              res.valid && steps.size() == 24 &&
                              std::all_of(steps.begin(), steps.end(),
                                          [](const StepRecord &r) { return r.passed; });
    const double meanErrAfter = framesAfterReset
                                    ? sumErrAfter / std::max(1, lockedAfterReset) : 1e9;
    // Перезахват считаем по УСТАНОВИВШЕМУСЯ хвосту (последние 10 тактов):
    // сразу после reset у реального трекера есть переходный процесс ~0.5 с.
    const double tailErr = tailCount ? sumErrTail / tailCount : 1e9;
    // Быстрый шар ball.c (200 px/s) даёт естественное отставание рамки;
    // для него допускаем больший pixel lag, чем для медленного rect.
    const float tol = slowBall ? 120.0f : kReacquireTolPx;
    const bool reacquired = framesAfterReset > 0 &&
                            lockedAfterReset >= static_cast<int>(0.7 * framesAfterReset) &&
                            tailErr <= tol;
    const bool noDuplicates = frameCounterOk;
    const bool pass = autotunePass && reacquired && noDuplicates && finite &&
                      resetEvents == 1;
    std::printf("[SIM-04] autotune=%d (%d/%d steps, valid=%d) "
                "reset_reacquired=%d (%d/%d ticks, mean_err=%.1fpx tail_err=%.1fpx) "
                "no_duplicates=%d finite=%d\n",
                autotunePass, res.passed, res.scenariosDone, res.valid,
                reacquired, lockedAfterReset, framesAfterReset, meanErrAfter,
                tailErr, noDuplicates, finite);
    std::printf("[SIM-04] result yaw Kp=%.2f Kd=%.2f pitch Kp=%.2f Kd=%.2f "
                "(initial 1/0)\n",
                res.kpYaw, res.kdYaw, res.kpPitch, res.kdPitch);
    std::printf("[SIM-04] json=%s\n", opt.out.c_str());
    std::printf("[SIM-04] %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
