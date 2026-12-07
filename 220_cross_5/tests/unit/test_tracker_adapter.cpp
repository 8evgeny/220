#include "test_harness.hpp"
#include "white_box.hpp"

#include <cmath>
#include <utility>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
//  TrackerAdapter — white-box tests against the real implementation.
//  white_box.hpp exposes the private members/helpers; the implementation itself
//  is compiled from the original .cpp (see white_box_adapter.cpp).
// ─────────────────────────────────────────────────────────────────────────────

namespace {

struct MuxConfig
{
    float teleFov = 10.0f;
    float wideFov = 60.0f;
    float kpTele = 1.0f, kpWide = 3.0f;
    float kiTele = 1.0f, kiWide = 5.0f;
    float kdTele = 1.0f, kdWide = 4.0f;
    float kilTele = 1.0f, kilWide = 2.0f;
    float baseKp = 1.0f, baseKi = 0.1f, baseKd = 0.2f;
    float baseILim = 10.0f, baseOutLim = 100.0f;
};

TrackerAdapter::ChannelsPidMultiplexors makeMux(const MuxConfig &c = MuxConfig{})
{
    TrackerAdapter::ChannelsPidMultiplexors mux{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
    {
        auto &cam = mux.oneChannelK[ch];
        cam.multiAxisK[int(FOVType::tele)].fovVal = c.teleFov;
        cam.multiAxisK[int(FOVType::wide)].fovVal = c.wideFov;

        for (int f = 0; f < int(FOVType::fovCounter); ++f)
        {
            const bool wide = (f == int(FOVType::wide));
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            {
                auto &m = cam.multiAxisK[f].oneAxisPIDFov[ax];
                m.kKp = wide ? c.kpWide : c.kpTele;
                m.kKi = wide ? c.kiWide : c.kiTele;
                m.kKd = wide ? c.kdWide : c.kdTele;
                m.kKiLim = wide ? c.kilWide : c.kilTele;
            }
        }
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
        {
            auto &b = cam.basePidK[ax];
            b.Kp = c.baseKp;
            b.Ki = c.baseKi;
            b.Kd = c.baseKd;
            b.iLim = c.baseILim;
            b.outLim = c.baseOutLim;
        }
    }
    return mux;
}

class CountingSink : public ITrackerSpeedSink
{
public:
    void onTrackerSpeed(float pitch, float yaw) override
    {
        ++calls;
        lastPitch = pitch;
        lastYaw = yaw;
        history.emplace_back(pitch, yaw);
    }

    int calls = 0;
    float lastPitch = 0.0f;
    float lastYaw = 0.0f;
    std::vector<std::pair<float, float>> history;
};

// Bring the closed loop into a known state without touching the coefficients.
void resetLoopState(TrackerAdapter &a)
{
    a.m_pidAlfa.reset();
    a.m_pidBetta.reset();
    a.m_expFiltAlfa.reset();
    a.m_expFiltBetta.reset();
    a.m_slewRateLimitterAlfa->reset();
    a.m_slewRateLimitterBetta->reset();
}

void adapter_constructor_selects_tele_coefficients()
{
    const auto mux = makeMux();
    TrackerAdapter a(mux);

    // Initial FOV is 10 deg == tele reference point -> t = 0.
    CHECK_NEAR(a.m_FOVCur.x, 10.0, 1e-9);
    CHECK_NEAR(a.m_FOVCur.y, 10.0, 1e-9);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.0, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.1, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_kd, 0.2, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_integ_lim, 10.0, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_output_lim, 100.0, 1e-6);

    CHECK_NEAR(a.m_pidBetta.m_kp, 1.0, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_ki, 0.1, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_kd, 0.2, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_integ_lim, 10.0, 1e-6);
}

void adapter_gain_scheduling_interpolates_per_axis()
{
    TrackerAdapter a(makeMux());

    // tx = (60-10)/(60-10) = 1.0, ty = (30-10)/(60-10) = 0.4
    a.setCurFOV(60.0f, 30.0f);
    CHECK(a.m_FOVCur.newVal);

    // alfa (x): kp = 1*(1+2*1)=3, ki = 0.1*(1+4*1)=0.5,
    //           kd = 0.2*(1+3*1)=0.8, iLim = 10*(1+1*1)=20
    CHECK_NEAR(a.m_pidAlfa.m_kp, 3.0, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.5, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_kd, 0.8, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_integ_lim, 20.0, 1e-5);

    // betta (y): t = 0.4
    CHECK_NEAR(a.m_pidBetta.m_kp, 1.8, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_ki, 0.26, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_kd, 0.44, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_integ_lim, 14.0, 1e-5);

    // Middle of the range: both axes at t = 0.5.
    a.setCurFOV(35.0f, 35.0f);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 2.0, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.3, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_kd, 0.5, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_integ_lim, 15.0, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_kp, 2.0, 1e-5);
}

void adapter_fov_is_clamped_to_reference_range()
{
    TrackerAdapter a(makeMux());

    a.setCurFOV(5.0f, 100.0f); // below tele / above wide
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.0, 1e-6); // tele multipliers
    CHECK_NEAR(a.m_pidBetta.m_kp, 3.0, 1e-6); // wide multipliers
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.1, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_ki, 0.5, 1e-6);

    a.setCurFOV(-20.0f, -20.0f);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.0, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_kp, 1.0, 1e-6);
}

void adapter_equal_fov_references_are_safe()
{
    MuxConfig cfg;
    cfg.teleFov = 20.0f;
    cfg.wideFov = 20.0f; // degenerate config: division by zero in the original
    TrackerAdapter a(makeMux(cfg));

    CHECK(std::isfinite(a.m_pidAlfa.m_kp));
    CHECK(std::isfinite(a.m_pidAlfa.m_ki));
    CHECK(std::isfinite(a.m_pidBetta.m_kp));
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.0, 1e-4); // current FOV 10 < 20 => tele

    a.setCurFOV(20.0f, 20.0f);
    CHECK(std::isfinite(a.m_pidAlfa.m_kp));
    CHECK_NEAR(a.m_pidAlfa.m_kp, 3.0, 1e-4); // at/above 20 => wide
}

void adapter_recalculates_gains_only_on_fov_change()
{
    TrackerAdapter a(makeMux());
    a.setCurFOV(35.0f, 35.0f);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 2.0, 1e-5);

    a.m_pidAlfa.m_kp = 123.0f;
    a.m_pidBetta.m_kp = 123.0f;
    a.setCurFOV(35.0f, 35.0f); // identical input: no recalculation
    CHECK_NEAR(a.m_pidAlfa.m_kp, 123.0, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_kp, 123.0, 1e-6);

    a.setCurFOV(36.0f, 35.0f); // t = 26/50 = 0.52
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.0 + 2.0 * 0.52, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_kp, 2.0, 1e-5);
}

void adapter_calc_angles_and_exponential_filter()
{
    TrackerAdapter a(makeMux());
    a.setCurFOV(20.0f, 10.0f);
    a.setCurTrackerFrameSize(0.2f, 0.4f);
    a.setCurTrackerFrameDist(0.5f, 0.5f);
    CHECK_NEAR(a.m_trackerFrameCur.distX, 0.1, 1e-6);
    CHECK_NEAR(a.m_trackerFrameCur.distY, 0.2, 1e-6);

    a.calcAngles();
    CHECK_NEAR(a.m_angErrors.alfa, 2.0, 1e-5);  // 0.1 * 20 deg
    CHECK_NEAR(a.m_angErrors.betta, 2.0, 1e-5); // 0.2 * 10 deg

    // New raw frame: centre offsets 0.2 and 0.1 -> raw angles 4 and 1;
    // filter alpha is 0.95 (см. конструктор адаптера): 0.95*new + 0.05*old.
    a.setCurTrackerFrameDist(0.6f, 0.4f);
    a.calcAngles();
    CHECK_NEAR(a.m_angErrors.alfa, 3.9, 1e-5);  // 0.95*4 + 0.05*2
    CHECK_NEAR(a.m_angErrors.betta, 1.05, 1e-5); // 0.95*1 + 0.05*2
}

void adapter_frame_dist_reacts_only_to_raw_changes()
{
    TrackerAdapter a(makeMux());
    a.setCurTrackerFrameSize(0.2f, 0.2f);
    a.setCurTrackerFrameDist(0.3f, 0.7f);

    CHECK(a.m_trackerFrameCur.newValDist);
    CHECK_NEAR(a.m_trackerFrameCur.rawDistX, 0.3, 1e-6);
    CHECK_NEAR(a.m_trackerFrameCur.distX, -0.1, 1e-6); // 0.1 + 0.3 - 0.5
    CHECK_NEAR(a.m_trackerFrameCur.distY, 0.3, 1e-6);  // 0.1 + 0.7 - 0.5
    CHECK_NEAR(a.m_trackerFrameCur.distTotal, std::sqrt(0.1f), 1e-6);

    a.m_trackerFrameCur.newValDist = false;
    a.setCurTrackerFrameDist(0.3f, 0.7f); // identical raw input
    CHECK(!a.m_trackerFrameCur.newValDist);
    CHECK_NEAR(a.m_trackerFrameCur.distX, -0.1, 1e-6);

    a.setCurTrackerFrameDist(0.31f, 0.7f);
    CHECK(a.m_trackerFrameCur.newValDist);
    CHECK_NEAR(a.m_trackerFrameCur.distX, -0.09, 1e-6);

    // Box size changes are tracked separately.
    a.m_trackerFrameCur.newValSize = false;
    a.setCurTrackerFrameSize(0.3f, 0.2f);
    CHECK(a.m_trackerFrameCur.newValSize);
    CHECK_NEAR(a.m_trackerFrameCur.area, 0.06, 1e-6);
    a.m_trackerFrameCur.newValSize = false;
    a.setCurTrackerFrameSize(0.3f, 0.2f);
    CHECK(!a.m_trackerFrameCur.newValSize);
}

void adapter_step_sends_only_on_new_data_and_only_while_tracking()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);

    a.step(); // not tracking yet
    CHECK(sink.calls == 0);

    a.startTracking();
    a.step(); // initial FOV.newVal == true
    CHECK(sink.calls == 1);
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);

    a.step();
    a.step(); // no new input
    CHECK(sink.calls == 1);

    a.setCurFOV(20.0f, 10.0f);
    a.step();
    CHECK(sink.calls == 2);
    a.step();
    CHECK(sink.calls == 2);

    a.setCurTrackerFrameDist(0.6f, 0.6f); // size=0 => centre offset 0.1
    a.step();
    CHECK(sink.calls == 3);
    CHECK(sink.history[2].second < 0.0f); // positive alfa -> negative yaw
    CHECK(sink.history[2].first < 0.0f);  // positive betta -> negative pitch
    a.step();
    CHECK(sink.calls == 3);

    a.setCurTrackerFrameSize(0.5f, 0.5f);
    a.step();
    CHECK(sink.calls == 4);
    a.step();
    CHECK(sink.calls == 4);
}

void adapter_step_publishes_exact_signed_speed()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);

    a.setCurFOV(20.0f, 10.0f); // tx=0.2, ty=0
    resetLoopState(a);
    a.setCurTrackerFrameDist(0.6f, 0.6f); // distX = distY = 0.1

    a.startTracking();
    a.step();

    // alfa = 0.1*20 = 2.  nx=1 → Kd = 0.32 + (1−0.5)·0.45 = 0.545
    // Kp=1.4, Ki=0.18, outLim=100, iLim=12
    // p=2.8, d=1.09, i=0.36 -> PID 4.25, но дефолтный лимитер 10 °/с
    // даёт максимум 0.2° за 20-мс такт — команда ограничена им.
    CHECK_NEAR(a.m_pidAlfa.m_integ, 0.36, 1e-5);
    CHECK_NEAR(sink.lastYaw, -0.2, 1e-4);

    // betta = 0.1*10 = 1.  Kp=1, Ki=0.1, Kd=0.2+0.225=0.425
    // p=1, d=0.425, i=0.1 -> PID 1.525, снова упирается в 0.2°/такт.
    CHECK_NEAR(a.m_pidBetta.m_integ, 0.1, 1e-5);
    CHECK_NEAR(sink.lastPitch, -0.2, 1e-4);
}

void adapter_stop_tracking_zeroes_speed_and_state()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);

    a.setCurFOV(20.0f, 10.0f);
    resetLoopState(a);
    a.setCurTrackerFrameDist(0.6f, 0.6f);
    a.startTracking();
    a.step();
    CHECK(sink.lastYaw < 0.0f);
    const int callsBeforeStop = sink.calls;

    a.stopTracking();
    CHECK(sink.calls == callsBeforeStop + 1);
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);

    CHECK(!a.tracking);
    CHECK_NEAR(a.m_pidAlfa.m_integ, 0.0, 1e-9);
    CHECK_NEAR(a.m_pidAlfa.m_err_prev, 0.0, 1e-9);
    CHECK_NEAR(a.m_pidBetta.m_integ, 0.0, 1e-9);
    CHECK(!a.m_expFiltAlfa.isInitialized());
    CHECK(!a.m_expFiltBetta.isInitialized());
    CHECK_NEAR(a.m_slewRateLimitterAlfa->m_prev, 0.0, 1e-9);
    CHECK_NEAR(a.m_slewRateLimitterBetta->m_prev, 0.0, 1e-9);

    a.step();
    CHECK(sink.calls == callsBeforeStop + 1); // no sending while stopped

    // stopTracking() is safe and still publishes zero even if never started.
    CountingSink sink2;
    TrackerAdapter b(makeMux());
    b.setSpeedSink(&sink2);
    b.stopTracking();
    CHECK(sink2.calls == 1);
    CHECK_NEAR(sink2.lastPitch, 0.0, 1e-9);
    CHECK_NEAR(sink2.lastYaw, 0.0, 1e-9);
}

void adapter_prepare_score_slowdown_scales_coefs_and_speed()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);

    TrackerAdapter::PldTrackerStatus st{};
    st.fov = 20.0f;
    st.fovY = 10.0f;
    // PldTrackerStatus defaults: sizeX=sizeY=0.1 -> centre offset
    // 0.05 + 0.6 - 0.5 = 0.15; angles: 0.15*20 = 3 and 0.15*10 = 1.5.
    st.distX = 0.6f;
    st.distY = 0.6f;
    st.trackerPrepareScoreNorm = 0.5f;
    st.enableSlowdownByPrepareScore = 1;
    a.setTrackerStatusUpdate(st);

    resetLoopState(a);
    a.startTracking();
    a.step();

    // squarekoef = 0.25. Slowdown scales the FOV-INTERPOLATED coefficients,
    // not the raw basePidK: tx=(20-10)/50=0.2, ty=0.
    // X: Kp=1.4*0.25=0.35, Ki=0.18*0.0625=0.01125,
    //    Kd=(0.32+0.225)*0.25=0.13625, iLim=0.75, outLim=25.
    CHECK_NEAR(a.m_pidAlfa.m_kp, 0.35, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.01125, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_kd, 0.13625, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_integ_lim, 0.75, 1e-6);
    CHECK_NEAR(a.m_pidAlfa.m_output_lim, 25.0, 1e-6);

    // Y (t=0): Kp=1*0.25=0.25, Ki=0.1*0.0625, Kd=(0.2+0.225)*0.25=0.10625.
    CHECK_NEAR(a.m_pidBetta.m_kp, 0.25, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_ki, 0.00625, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_kd, 0.10625, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_integ_lim, 0.625, 1e-6);

    // PID: err=3 -> 1.4925, err=1.5 -> 0.54375; slowdown ×0.25 даёт
    // 0.373125 / 0.1359375, но лимитер 10 °/с = 0.2°/такт restricting
    // оба канала: финальная команда 0.2 × 0.25 = 0.05.
    CHECK_NEAR(sink.lastYaw, -0.05, 1e-5);
    CHECK_NEAR(sink.lastPitch, -0.05, 1e-5);
}

void adapter_non_finite_inputs_are_rejected()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    TrackerAdapter a(makeMux());

    a.setCurFOV(20.0f, 10.0f);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.4, 1e-5);
    a.setCurFOV(nan, 30.0f);
    a.setCurFOV(inf, inf);
    CHECK_NEAR(a.m_FOVCur.x, 20.0, 1e-9);
    CHECK_NEAR(a.m_FOVCur.y, 10.0, 1e-9);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.4, 1e-5);

    a.setCurTrackerFrameSize(0.2f, 0.2f);
    a.setCurTrackerFrameDist(0.6f, 0.6f);
    const float dist = a.m_trackerFrameCur.distX;
    a.m_trackerFrameCur.newValDist = false;
    a.m_trackerFrameCur.newValSize = false;
    a.setCurTrackerFrameDist(nan, 0.6f);
    a.setCurTrackerFrameSize(inf, 0.2f);
    CHECK_NEAR(a.m_trackerFrameCur.distX, dist, 1e-9);
    CHECK(std::isfinite(a.m_trackerFrameCur.distTotal));
    CHECK(!a.m_trackerFrameCur.newValDist);
    CHECK(!a.m_trackerFrameCur.newValSize);
}

void adapter_disengaging_slowdown_restores_interpolated_gains()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);

    TrackerAdapter::PldTrackerStatus st{};
    st.fov = 20.0f;
    st.fovY = 10.0f;
    st.distX = 0.6f;
    st.distY = 0.6f;
    st.trackerPrepareScoreNorm = 0.5f;
    st.enableSlowdownByPrepareScore = 1;
    a.setTrackerStatusUpdate(st);
    resetLoopState(a);
    a.startTracking();
    a.step();

    // squarekoef = 0.25: gains are the FOV-interpolated ones scaled down.
    CHECK_NEAR(a.m_pidAlfa.m_kp, 0.35, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_kp, 0.25, 1e-6);
    const float slowedYaw = sink.lastYaw;

    // The operator disengages slowdown while the frame is unchanged.
    // No newVal* flag is raised, so step() must not produce a command here.
    st.enableSlowdownByPrepareScore = 0;
    a.setTrackerStatusUpdate(st);
    CHECK(!a.m_trackerFrameCur.newValDist);
    a.step();
    CHECK(sink.calls == 1);

    // The next real frame must use the FULL interpolated gains, not the
    // coefficients left over from the last slowdown step.
    a.setCurTrackerFrameDist(0.61f, 0.61f);
    a.step();
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.4, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_ki, 0.18, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_kd, 0.545, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_integ_lim, 12.0, 1e-5);
    CHECK_NEAR(a.m_pidAlfa.m_output_lim, 100.0, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_kp, 1.0, 1e-5);
    CHECK(sink.lastYaw < slowedYaw * 2.0f); // full-scale command restored

    // A stop/start cycle after slowdown must not resurrect stale gains either.
    st.enableSlowdownByPrepareScore = 1;
    st.trackerPrepareScoreNorm = 0.0f;      // squarekoef = 0
    a.setTrackerStatusUpdate(st);
    a.setCurTrackerFrameDist(0.62f, 0.62f);
    a.step();
    CHECK_NEAR(a.m_pidAlfa.m_kp, 0.0, 1e-9);
    a.stopTracking();
    st.enableSlowdownByPrepareScore = 0;
    st.trackerPrepareScoreNorm = 1.0f;
    a.setTrackerStatusUpdate(st);
    a.startTracking();
    a.setCurTrackerFrameDist(0.63f, 0.63f);
    a.step();
    CHECK_NEAR(a.m_pidAlfa.m_kp, 1.4, 1e-5);
    CHECK_NEAR(a.m_pidBetta.m_kp, 1.0, 1e-5);
}

void adapter_channel_switch_resets_pid_and_uses_channel_gains()
{
    auto mux = makeMux();
    // Give the TPV channel different scheduling multipliers.
    auto &tpv = mux.oneChannelK[int(Channel::TPV)];
    tpv.multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::x)].kKp = 2.0f;
    tpv.multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::x)].kKp = 7.0f;

    TrackerAdapter a(mux);
    a.setCurFOV(60.0f, 60.0f);
    CHECK_NEAR(a.m_pidAlfa.m_kp, 3.0, 1e-5); // TV channel

    a.m_pidAlfa.m_integ = 0.5f;
    a.m_pidBetta.m_integ = 0.5f;

    TrackerAdapter::PldTrackerStatus st{};
    st.curChannel = Channel::TPV;
    // FOV is intentionally UNCHANGED (60 deg): the channel switch alone must
    // still rebuild the coefficient table for the new channel.
    st.fov = 60.0f;
    st.fovY = 60.0f;
    a.setTrackerStatusUpdate(st);

    CHECK(a.m_curChannel == Channel::TPV);
    CHECK_NEAR(a.m_pidAlfa.m_integ, 0.0, 1e-9); // PID reset on channel switch
    CHECK_NEAR(a.m_pidBetta.m_integ, 0.0, 1e-9);
    // TPV: t = (60-10)/50 = 1 -> kp = 2 + (7-2)*1 = 7
    CHECK_NEAR(a.m_pidAlfa.m_kp, 7.0, 1e-5);
    // Y multipliers unchanged, t=1 -> 1 + 2*1 = 3
    CHECK_NEAR(a.m_pidBetta.m_kp, 3.0, 1e-5);
}

void adapter_without_sink_is_safe()
{
    TrackerAdapter a(makeMux());
    a.startTracking();
    a.setCurFOV(20.0f, 20.0f);
    a.step(); // no sink installed: send is a no-op
    a.stopTracking();
    CHECK(!a.tracking);
}

void adapter_frame_size_change_recomputes_offset()
{
    TrackerAdapter a(makeMux());
    // Raw (left-top) position fixed at the frame centre, size 0.2.
    a.setCurTrackerFrameDist(0.5f, 0.5f);
    a.setCurTrackerFrameSize(0.2f, 0.2f);
    // size was 0 when dist was set, then the size change to 0.2 refreshed it.
    CHECK_NEAR(a.m_trackerFrameCur.distX, 0.1, 1e-6); // 0.2/2 + 0.5 - 0.5
    CHECK_NEAR(a.m_trackerFrameCur.distY, 0.1, 1e-6);

    // Only the box size changes: distX/distY depend on sizeX/2, sizeY/2 and
    // must be refreshed even though the raw dist input is identical.
    a.m_trackerFrameCur.newValDist = false;
    a.setCurTrackerFrameSize(0.4f, 0.6f);
    CHECK_NEAR(a.m_trackerFrameCur.distX, 0.2, 1e-6); // 0.2 + 0.5 - 0.5
    CHECK_NEAR(a.m_trackerFrameCur.distY, 0.3, 1e-6); // 0.3 + 0.5 - 0.5
    CHECK_NEAR(a.m_trackerFrameCur.distTotal, std::sqrt(0.04f + 0.09f), 1e-6);
    CHECK(a.m_trackerFrameCur.newValSize);
    CHECK(!a.m_trackerFrameCur.newValDist); // raw dist did not change

    // calcAngles() consumes the refreshed offsets, not the stale ones.
    a.setCurFOV(10.0f, 10.0f);
    a.calcAngles();
    CHECK_NEAR(a.m_angErrors.alfa, 2.0, 1e-5); // 0.2 * 10 deg
    CHECK_NEAR(a.m_angErrors.betta, 3.0, 1e-5); // 0.3 * 10 deg
}

void adapter_is_move_only_and_releases_owned_limiters()
{
    static_assert(!std::is_copy_constructible<TrackerAdapter>::value,
                  "TrackerAdapter owns slew limiters: copying is forbidden");
    static_assert(!std::is_copy_assignable<TrackerAdapter>::value,
                  "TrackerAdapter owns slew limiters: copy assignment is forbidden");
    static_assert(std::is_move_constructible<TrackerAdapter>::value,
                  "TrackerAdapter must remain movable");

    CountingSink sink;
    {
        TrackerAdapter a(makeMux());
        a.setSpeedSink(&sink);
        a.setCurFOV(20.0f, 20.0f);
        a.startTracking();
        a.step();
        CHECK(sink.calls == 1);
    } // destructor destroys both owned SlewRateLimiter objects
    CHECK(sink.calls == 1);
}

// ── dt-зависимый slew и преемственность команды на границе шага ──────────────
// Аргумент конструктора — °/с. При 10 °/с шаг равен 0.1° за 10 мс и
// 0.2° за 20 мс (раньше ошибочно считалось «10° за кадр» = 500 °/с).
void slew_dt_aware_and_preserved_state_reaches_target_in_one_tick()
{
    SlewRateLimiter lim(10.0f);              // 10 °/с = 0.1° за 10 мс
    CHECK_NEAR(lim.limit(0.25f, 0.01f), 0.1, 1e-6);
    CHECK_NEAR(lim.limit(0.25f, 0.01f), 0.2, 1e-6);
    CHECK_NEAR(lim.limit(0.25f, 0.01f), 0.25, 1e-6);  // 3 такта с нуля
    CHECK_NEAR(lim.value(), 0.25, 1e-6);

    // Сохранение уже выданной скорости (resetControlState): цель 0.30
    // достигается за ОДИН такт, т.к. оставшиеся 0.05° < шага 0.1°.
    lim.reset(lim.value());
    CHECK_NEAR(lim.limit(0.30f, 0.01f), 0.30, 1e-6);
    CHECK_NEAR(lim.value(), 0.30, 1e-6);

    // Вызов без dt использует базовый шаг 20 мс → 0.2°/такт (3 такта до 0.5).
    SlewRateLimiter legacy(10.0f);
    CHECK_NEAR(legacy.limit(0.5f), 0.2, 1e-6);
    CHECK_NEAR(legacy.limit(0.5f), 0.4, 1e-6);
    CHECK_NEAR(legacy.limit(0.5f), 0.5, 1e-6);
}

// Аппаратный предел 30 °/с: setSlewLimit(30) даёт не более 0.6° за 20 мс.
// «30° за кадр» (18° между командами, т.е. 900 °/с) невозможно.
void adapter_slew_limit_30_deg_s_is_hardware_bound()
{
    CountingSink sink;
    TrackerAdapter a(makeMux());
    a.setSpeedSink(&sink);
    a.setSlewLimit(30.0f);
    a.startTracking();
    a.resetControlState();

    // Большая ошибка (18°) заставляет PID требовать >> 0.6 °/с, но каждая
    // команда сдвигается ровно на 0.6° за такт.
    for (int i = 1; i <= 4; ++i)
    {
        a.stepWithError(18.0f, 18.0f, 20.0f);
        CHECK_NEAR(sink.lastYaw, -0.6 * i, 1e-5);
        CHECK_NEAR(sink.lastPitch, -0.6 * i, 1e-5);
        CHECK(std::fabs(sink.lastYaw) < 18.0f);   // 18° за кадр недостижимо
    }
    CHECK_NEAR(a.m_slewRateLimitterAlfa->value(), 2.4, 1e-5);

    // При 10 мс тот же предел даёт 0.3°/такт.
    CountingSink fastSink;
    TrackerAdapter fast(makeMux());
    fast.setSpeedSink(&fastSink);
    fast.setSlewLimit(30.0f);
    fast.startTracking();
    fast.resetControlState();
    fast.stepWithError(18.0f, 0.0f, 10.0f);
    CHECK_NEAR(fastSink.lastYaw, -0.3, 1e-5);
}

void adapter_reset_control_state_preserves_issued_speed()
{
    MuxConfig cfg;
    cfg.baseKi = 0.0f;
    cfg.baseKd = 0.0f;
    cfg.baseOutLim = 100.0f;
    const auto mux = makeMux(cfg);

    CountingSink keptSink, droppedSink;
    TrackerAdapter kept(mux), dropped(mux);
    kept.setSpeedSink(&keptSink);
    dropped.setSpeedSink(&droppedSink);
    kept.startTracking();
    dropped.startTracking();
    kept.setCurFOV(10.0f, 10.0f);   // t=0 → Kp=1, Ki=Kd=0
    dropped.setCurFOV(10.0f, 10.0f);

    // dt=10 мс и лимитер 10 °/с → 0.1° за такт. err=8° даёт PID 9.8,
    // но команда за два такта доходит только до 0.2 °/с.
    kept.stepWithError(8.0f, 0.0f, 10.0f);
    kept.stepWithError(8.0f, 0.0f, 10.0f);
    dropped.stepWithError(8.0f, 0.0f, 10.0f);
    dropped.stepWithError(8.0f, 0.0f, 10.0f);
    CHECK_NEAR(keptSink.lastYaw, -0.2, 1e-5);
    CHECK_NEAR(droppedSink.lastYaw, -0.2, 1e-5);
    CHECK_NEAR(kept.m_slewRateLimitterAlfa->value(), 0.2, 1e-5);

    // Граница шага автотюнера: новый сброс сохраняет выданную скорость,
    // старый stop/start обнуляет лимитер и заставляет контур разгоняться.
    const int callsBefore = keptSink.calls;
    kept.resetControlState();
    dropped.stopTracking();
    dropped.startTracking();
    CHECK(keptSink.calls == callsBefore);           // сброс ничего не отправляет
    CHECK_NEAR(kept.m_slewRateLimitterAlfa->value(), 0.2, 1e-5);
    CHECK_NEAR(dropped.m_slewRateLimitterAlfa->value(), 0.0, 1e-9);

    kept.stepWithError(8.0f, 0.0f, 10.0f);
    dropped.stepWithError(8.0f, 0.0f, 10.0f);
    CHECK_NEAR(keptSink.lastYaw, -0.3, 1e-5);       // сохранённая 0.2 + 0.1
    CHECK_NEAR(droppedSink.lastYaw, -0.1, 1e-5);    // было: 0 → 0.1 → 0.2
    dropped.stepWithError(8.0f, 0.0f, 10.0f);
    CHECK_NEAR(droppedSink.lastYaw, -0.2, 1e-5);

    // После сброса команда не «обрывается» в ноль: 0.3 → 0.2 (Δ=0.1 за такт).
    kept.stepWithError(0.0f, 0.0f, 10.0f);
    CHECK_NEAR(keptSink.lastYaw, -0.2, 1e-5);
    // stopTracking() по-прежнему обнуляет лимитер (команда ГСП = 0).
    kept.stopTracking();
    CHECK_NEAR(kept.m_slewRateLimitterAlfa->value(), 0.0, 1e-9);
}

void slew_limit_without_dt_keeps_legacy_behaviour()
{
    SlewRateLimiter explicitDefault(0.1f), implicitDefault(0.1f);
    for (float target : {1.0f, -1.0f, 0.25f, 0.0f})
    {
        CHECK_NEAR(explicitDefault.limit(target, SlewRateLimiter::kDefaultDtS),
                   implicitDefault.limit(target), 1e-6);
    }
    // Некорректный dt не «отпускает» лимитер: шаг остаётся базовым (20 мс).
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK_NEAR(explicitDefault.limit(1.0f, nan), implicitDefault.limit(1.0f), 1e-6);
}

} // namespace

void register_tracker_adapter_tests()
{
    ADD_TEST("Adapter: constructor selects tele coefficients",
             adapter_constructor_selects_tele_coefficients);
    ADD_TEST("Adapter: gain scheduling interpolates per axis",
             adapter_gain_scheduling_interpolates_per_axis);
    ADD_TEST("Adapter: FOV is clamped to reference range",
             adapter_fov_is_clamped_to_reference_range);
    ADD_TEST("Adapter: equal wide/tele FOV references are safe",
             adapter_equal_fov_references_are_safe);
    ADD_TEST("Adapter: recalculates gains only on FOV change",
             adapter_recalculates_gains_only_on_fov_change);
    ADD_TEST("Adapter: calcAngles and exponential filter",
             adapter_calc_angles_and_exponential_filter);
    ADD_TEST("Adapter: frame dist reacts only to raw changes",
             adapter_frame_dist_reacts_only_to_raw_changes);
    ADD_TEST("Adapter: step() gating (tracking + new data)",
             adapter_step_sends_only_on_new_data_and_only_while_tracking);
    ADD_TEST("Adapter: step() publishes exact signed speed",
             adapter_step_publishes_exact_signed_speed);
    ADD_TEST("Adapter: stopTracking() zeroes speed and state",
             adapter_stop_tracking_zeroes_speed_and_state);
    ADD_TEST("Adapter: prepare-score slowdown scales gains and speed",
             adapter_prepare_score_slowdown_scales_coefs_and_speed);
    ADD_TEST("Adapter: non-finite inputs are rejected",
             adapter_non_finite_inputs_are_rejected);
    ADD_TEST("Adapter: disengaging slowdown restores full gains",
             adapter_disengaging_slowdown_restores_interpolated_gains);
    ADD_TEST("Adapter: channel switch resets PID and uses channel gains",
             adapter_channel_switch_resets_pid_and_uses_channel_gains);
    ADD_TEST("Adapter: no sink installed is safe",
             adapter_without_sink_is_safe);
    ADD_TEST("Adapter: box size change recomputes frame offset",
             adapter_frame_size_change_recomputes_offset);
    ADD_TEST("Adapter: move-only ownership of slew limiters",
             adapter_is_move_only_and_releases_owned_limiters);
    ADD_TEST("Slew: dt-aware limit and one-tick step after state preservation",
             slew_dt_aware_and_preserved_state_reaches_target_in_one_tick);
    ADD_TEST("Adapter: setSlewLimit(30) is 30 deg/s, max 0.6 deg per 20 ms tick",
             adapter_slew_limit_30_deg_s_is_hardware_bound);
    ADD_TEST("Adapter: resetControlState keeps issued speed",
             adapter_reset_control_state_preserves_issued_speed);
    ADD_TEST("Slew: limit() without dt stays backward-compatible",
             slew_limit_without_dt_keeps_legacy_behaviour);
}
