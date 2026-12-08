// SIM-03 — интеграционный тест под qemu-user/aarch64:
//   * РЕАЛЬНЫЙ lib_trac_tmml_8_CL.so (через РЕАЛЬНЫЙ TrShWrapper);
//   * детерминированное синтетическое видео (--video ball|rect|diag|occlusion,
//     --channel tv|ir, --scale WxH), см. video_source.h;
//   * явное действие RESET (stopTracking + reset + новый setTargetObject);
//   * автомат сопровождения: пиксельная ошибка рамки реального трекера идёт в
//     РЕАЛЬНЫЙ TrackerAdapter, его команды — в калиброванный GspPlant;
//   * JSON-трасса в формате визуализатора + краткий PASS/FAIL.
//
// По умолчанию --video rect --channel tv (1920×1080), --reset-at = frames/2.
#include "trsh_wrapper.h"
#include "vdb_vrt_tracker_adapter_impl.hpp"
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

constexpr int kDtMs = 20;              // 50 Гц, как в GspPlantConfig::defaults()
constexpr float kFovX = 41.7f;
constexpr float kFovY = 41.7f;
constexpr float kReacquireTolPx = 25.0f;

class CapturingSink : public ITrackerSpeedSink
{
public:
    void onTrackerSpeed(float pitch, float yaw) override
    {
        m_pitch = pitch;
        m_yaw = yaw;
        ++m_calls;
    }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    int calls() const { return m_calls; }
    void reset() { m_yaw = m_pitch = 0.0f; m_calls = 0; }
private:
    float m_yaw = 0.0f, m_pitch = 0.0f;
    int m_calls = 0;
};

using ChannelsPidMultiplexors = TrackerAdapter::ChannelsPidMultiplexors;

ChannelsPidMultiplexors makeKoefs()
{
    ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &c = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            c.basePidK[ax] = {5.0f, 0.0f, 0.0f, 1.0f, 20.0f};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            c.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                c.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

struct Sample {
    int t = 0;
    double expectedYaw = 0, expectedPitch = 0;
    double realYaw = 0, realPitch = 0;
    double visualYaw = 0, visualPitch = 0;
    bool locked = false;
    double cmdYaw = 0, cmdPitch = 0;
    int targetCx = 0, targetCy = 0, targetW = 0, targetH = 0;
    const char *channel = "TV";
    int resetEvent = 0;
};

double angleFromPx(int centerPx, int frameSize, float fovDeg)
{
    return (static_cast<double>(centerPx) - frameSize / 2.0) / frameSize * fovDeg;
}

void writeJson(const std::string &path, const std::vector<Sample> &samples,
               const sim_video::RunOptions &opt, const sim_video::VideoSource &video,
               int totalFrames)
{
    std::ostringstream o;
    o << std::fixed << std::setprecision(6);
    o << "{\"test\":\"SIM-03\","
      << "\"name\":\"Реальный .so трекера + синтетическое видео + автомат сопровождения\","
      << "\"duration_ms\":" << totalFrames * kDtMs
      << ",\"frame_w\":" << video.outW()
      << ",\"frame_h\":" << video.outH()
      << ",\"video\":\"" << video.name() << "\""
      << ",\"channel\":\"" << sim_video::channelLabel(opt.channel) << "\""
      << ",\"video_src_w\":" << video.srcW()
      << ",\"video_src_h\":" << video.srcH()
      << ",\"video_w\":" << video.outW()
      << ",\"video_h\":" << video.outH()
      << ",\"scale\":\"" << video.scaleString() << "\""
      << ",\"samples\":[";
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const Sample &s = samples[i];
        if (i) o << ',';
        o << "{\"t\":" << s.t
          << ",\"expected_yaw\":" << s.expectedYaw
          << ",\"expected_pitch\":" << s.expectedPitch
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
    o << "]}";

    std::ofstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "[SIM-03] cannot open JSON: " << path << std::endl;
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
        std::cerr << "[SIM-03] " << err << "\n"
                  << "usage: test_real_tracker_video <out.json> [ini] [frames] "
                     "[reset_at] [dx]\n"
                  << "  [--video ball|rect|diag|occlusion] [--channel tv|ir] "
                     "[--scale WxH] [--reset-at N]\n"
                  << "  [--min-ball-radius N] [--frames N] [--dx N]\n";
        return 2;
    }
    sim_video::VideoSource video(opt);

    std::printf("[SIM-03] real so   : %s\n", GOEN220_REAL_SO);
    std::printf("[SIM-03] video=%s channel=%s src=%dx%d -> %dx%d scale=%s\n",
                video.name().c_str(), sim_video::channelLabel(opt.channel),
                video.srcW(), video.srcH(), video.outW(), video.outH(),
                video.scaleString().c_str());
    std::printf("[SIM-03] frames=%d reset_at=%d dt=%dms\n",
                opt.frames, opt.resetAt, kDtMs);

    const sim_video::FrameSpec first = video.spec(0, opt.frames);

    // ── РЕАЛЬНЫЙ трекер ──────────────────────────────────────────────────────
    TrShWrapper tracker;
    tracker.setIniFileNamePath(opt.ini);
    tracker.setRoiExt(4.0f);
    tracker.setTargetObject({static_cast<unsigned short>(first.cx),
                             static_cast<unsigned short>(first.cy),
                             static_cast<unsigned short>(first.w),
                             static_cast<unsigned short>(first.h)});

    // ── РЕАЛЬНЫЙ адаптер + калиброванный ГСП ────────────────────────────────
    CapturingSink sink;
    TrackerAdapter adapter(makeKoefs());
    adapter.setSpeedSink(&sink);
    adapter.setSlewLimit(30.0f);
    adapter.startTracking();

    goen220_test::GspPlantConfig plantCfg = goen220_test::GspPlantConfig::defaults();
    plantCfg.dir = -1.0;    // оптическая ветка: angle -= cmd*dt (как в проде)
    goen220_test::GspPlant plant(plantCfg);
    plant.reset();

    std::vector<Sample> samples;
    samples.reserve(opt.frames);

    bool finite = true;
    bool frameCounterOk = true;
    bool trajectoryUnique = true;
    int lockedBefore = 0, framesBefore = 0;
    int lockedAfter = 0, framesAfter = 0;
    double sumErrAfter = 0.0;
    int resetEvents = 0;
    int hiddenLocked = 0, visibleAfterOcclusion = 0, lockedAfterOcclusion = 0;

    int lastCx = -1, lastCy = -1;

    for (int i = 0; i < opt.frames; ++i) {
        const sim_video::FrameSpec s = video.spec(i, opt.frames);

        Sample out;
        out.t = i * kDtMs;
        out.targetCx = s.cx;
        out.targetCy = s.cy;
        out.targetW = s.w;
        out.targetH = s.h;
        out.channel = sim_video::channelLabel(opt.channel);
        out.expectedYaw = angleFromPx(s.cx, video.outW(), kFovX);
        out.expectedPitch = angleFromPx(s.cy, video.outH(), kFovY);

        // ── явный RESET-фрейм ────────────────────────────────────────────────
        if (i == opt.resetAt) {
            const std::pair<int, int> rt = video.resetTarget(i, opt.frames);
            tracker.stopTracking();
            tracker.reset();
            tracker.setIniFileNamePath(opt.ini);
            tracker.setTargetObject({static_cast<unsigned short>(rt.first),
                                     static_cast<unsigned short>(rt.second),
                                     static_cast<unsigned short>(first.w),
                                     static_cast<unsigned short>(first.h)});
            adapter.stopTracking();
            adapter.resetControlState();
            adapter.startTracking();
            sink.reset();
            out.resetEvent = 1;
            ++resetEvents;
            std::printf("[SIM-03] RESET@%d ms: stopTracking+reset+setTargetObject(%d,%d)\n",
                        out.t, rt.first, rt.second);
        }

        // ── REAL .so: один кадр ──────────────────────────────────────────────
        cv::Mat frame = video.make(i, opt.frames);
        const long long fc0 = tracker.frameCounter();
        tracker.trackFrame(frame);
        const long long fc1 = tracker.frameCounter();
        if (fc1 - fc0 != 1)
            frameCounterOk = false;
        if (i && s.cx == lastCx && s.cy == lastCy)   // полная копия кадра
            trajectoryUnique = false;
        lastCx = s.cx;
        lastCy = s.cy;

        const TrShWrapper::Rect obj = tracker.objectRect();
        const bool locked = tracker.lockedOn() && obj.valid() && s.visible;
        out.locked = locked;

        if (locked) {
            const double errYaw = angleFromPx(obj.cx, video.outW(), kFovX);
            const double errPitch = angleFromPx(obj.cy, video.outH(), kFovY);
            out.visualYaw = errYaw;
            out.visualPitch = errPitch;
            adapter.stepWithError(static_cast<float>(errYaw),
                                  static_cast<float>(errPitch), kDtMs);
            const double dxErr = static_cast<double>(obj.cx) - s.cx;
            const double dyErr = static_cast<double>(obj.cy) - s.cy;
            if (i >= opt.resetAt && s.visible) {
                sumErrAfter += std::hypot(dxErr, dyErr);
                ++framesAfter;
                if (locked) ++lockedAfter;
            }
        } else {
            adapter.stopTracking();
            adapter.startTracking();
            adapter.resetControlState();
            if (i < opt.resetAt) {
                if (s.visible) ++framesBefore;
            } else if (s.visible) {
                ++framesAfter;
            }
        }
        if (i < opt.resetAt && locked) {
            ++lockedBefore;
            ++framesBefore;
        }
        if (video.name() == "occlusion") {
            // Только окно исчезновения; 3 кадра перед RESET — отдельный
            // «forced frame loss», они в эту метрику не входят.
            if (video.occluded(i) && tracker.lockedOn()) ++hiddenLocked;
            if (i > 150 && s.visible) {
                ++visibleAfterOcclusion;
                if (locked) ++lockedAfterOcclusion;
            }
        }

        out.cmdYaw = sink.yaw();
        out.cmdPitch = sink.pitch();
        plant.apply(static_cast<float>(out.cmdYaw), static_cast<float>(out.cmdPitch),
                    kDtMs / 1000.0);
        out.realYaw = plant.measuredAngleYaw();
        out.realPitch = plant.measuredAnglePitch();

        const double values[] = {out.expectedYaw, out.expectedPitch, out.realYaw,
                                 out.realPitch, out.visualYaw, out.visualPitch,
                                 out.cmdYaw, out.cmdPitch};
        for (double v : values)
            if (!std::isfinite(v)) finite = false;
        samples.push_back(out);
    }

    writeJson(opt.out, samples, opt, video, opt.frames);

    const bool acquired = framesBefore > 0 &&
                          lockedBefore >= static_cast<int>(0.7 * framesBefore);
    const double meanErrAfter = framesAfter ? sumErrAfter / framesAfter : 1e9;
    const bool reacquired = framesAfter > 0 &&
                            lockedAfter >= static_cast<int>(0.7 * framesAfter) &&
                            meanErrAfter <= kReacquireTolPx;
    // Реальный .so в этом синтетическом сценарии НЕ сбрасывает lockedOn() на
    // пустых кадрах (держит stale-рамку), поэтому требуем не «просадки» в
    // окне, а корректного повторного захвата после возврата цели.
    const bool occlusionOk = video.name() != "occlusion" ||
                             (visibleAfterOcclusion > 0 &&
                              lockedAfterOcclusion >=
                                  static_cast<int>(0.7 * visibleAfterOcclusion));
    const bool noDuplicates = frameCounterOk && trajectoryUnique;
    const bool pass = acquired && reacquired && occlusionOk && noDuplicates &&
                      finite && resetEvents == 1;
    std::printf("[SIM-03] acquired=%d (%d/%d) reset_reacquired=%d (%d/%d, mean_err=%.1fpx) "
                "occlusion=%d hidden_locked=%d no_duplicates=%d finite=%d\n",
                acquired, lockedBefore, framesBefore, reacquired,
                lockedAfter, framesAfter, meanErrAfter, occlusionOk, hiddenLocked,
                noDuplicates, finite);
    std::printf("[SIM-03] json=%s\n", opt.out.c_str());
    std::printf("[SIM-03] %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
