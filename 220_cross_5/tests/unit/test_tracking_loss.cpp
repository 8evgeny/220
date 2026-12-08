// ════════════════════════════════════════════════════════════════════════════
//  Регрессия «платформа летит по старой скорости после срыва захвата».
//
//  Тест на РЕАЛЬНОМ TrackerAdapter (white_box.hpp поднимает private только
//  для инспекции slew-лимитера; исходники компилируются как есть).
//  Проверяем три вещи:
//   1) в ПЕРВОМ кадре потери на ГСП уходит честный ноль (не bumpless-предыдущее
//      значение и не дрейф-биас), при этом ПИД не разрушен (debounce 3 кадров);
//   2) последующие 2 с таймерных шагов НЕ накапливают команду;
//   3) дрейф-биас не подмешивается, если стабилизация выключена или кадр —
//      срыв захвата; в стабилизации с явным разрешением он сохраняется.
// ════════════════════════════════════════════════════════════════════════════
#include "../test_framework.h"
#include "white_box.hpp"

#include <cmath>

namespace {

TrackerAdapter::ChannelsPidMultiplexors makeMux()
{
    TrackerAdapter::ChannelsPidMultiplexors mux{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &cam = mux.oneChannelK[ch];
        cam.multiAxisK[int(FOVType::tele)].fovVal = 10.0f;
        cam.multiAxisK[int(FOVType::wide)].fovVal = 60.0f;
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
                auto &m = cam.multiAxisK[f].oneAxisPIDFov[ax];
                m.kKp = 1.0f; m.kKi = 1.0f; m.kKd = 1.0f; m.kKiLim = 1.0f;
            }
        }
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
            auto &b = cam.basePidK[ax];
            b.Kp = 2.0f; b.Ki = 0.0f; b.Kd = 0.0f;
            b.iLim = 1.0f; b.outLim = 100.0f;
        }
    }
    return mux;
}

// Приёмник, который РАЗЛИЧает обычную скорость и срыв захвата — ровно так,
// как это делает GyroPlatformHandler::onTrackerSpeed/onTrackerLoss.
struct LossSink : ITrackerSpeedSink
{
    void onTrackerSpeed(float pitch, float yaw) override
    {
        ++speedCalls;
        lastYaw = yaw; lastPitch = pitch;
    }
    void onTrackerLoss() override
    {
        ++lossCalls;
        lastLossYaw = 0.0f;
        lastLossPitch = 0.0f;
        lastYaw = 0.0f; lastPitch = 0.0f;
    }

    int speedCalls = 0;
    int lossCalls = 0;
    float lastYaw = 0.0f, lastPitch = 0.0f;
    float lastLossYaw = 0.0f, lastLossPitch = 0.0f;
};

// Реальные «бортовые» быстрые усилия HOME_ZERO: Kp20/Kd2/outLim40 в ОБЕИХ
// осях канала 0. Канальный multiplexor из makeMux() уже имеет kKp/kKd = 1.
TrackerAdapter::ChannelsPidMultiplexors makeFastMux()
{
    auto mux = makeMux();
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
            auto &b = mux.oneChannelK[ch].basePidK[ax];
            b.Kp = 20.0f; b.Ki = 0.0f; b.Kd = 2.0f;
            b.iLim = 2.0f; b.outLim = 40.0f;
        }
    return mux;
}

// Зеркало правила подмеса биаса из GyroPlatformHandler.
struct BiasSink : ITrackerSpeedSink
{
    void onTrackerSpeed(float pitch, float yaw) override
    {
        const bool apply = trackerDriftBiasAllowed(stabilization, compensated,
                                                   trackingLoss);
        lastYaw   = apply ? yaw   + yawCorr   : yaw;
        lastPitch = apply ? pitch + pitchCorr : pitch;
    }
    void onTrackerLoss() override
    {
        // Хендлер шлёт CONTROL_SPEED(0,0) напрямую, без onTrackerSpeed().
        lastYaw = 0.0f; lastPitch = 0.0f;
    }

    bool stabilization = false;
    bool compensated = false;
    bool trackingLoss = false;
    float yawCorr = -0.355f, pitchCorr = -0.530f;
    float lastYaw = 0.0f, lastPitch = 0.0f;
};

// Набрать ненулевую команду: Kp=2, err=8° → PID 16 °/с, но slew=10 °/с
// даёт 0.1 °/с за 10-мс такт. 4 такта → |cmd| = 0.4 °/с.
void buildCommand(TrackerAdapter &a, LossSink &sink)
{
    a.setSpeedSink(&sink);
    a.setSlewLimit(10.0f);
    a.startTracking();
    for (int i = 0; i < 4; ++i)
        a.stepWithError(8.0f, 8.0f, 10.0f);
}

void first_loss_frame_is_real_zero_and_silent_afterwards()
{
    LossSink sink;
    TrackerAdapter a(makeMux());
    buildCommand(a, sink);

    CHECK_TRUE(std::fabs(sink.lastYaw) > 0.3);    // команда реально ненулевая
    CHECK_TRUE(std::fabs(sink.lastPitch) > 0.3);
    const int speedBefore = sink.speedCalls;

    // Первый кадр потери: реальный ноль.
    a.onTrackingLossFrame();
    CHECK_EQ(sink.lossCalls, 1);
    CHECK_NEAR(sink.lastLossYaw, 0.0, 1e-9);
    CHECK_NEAR(sink.lastLossPitch, 0.0, 1e-9);
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);          // именно НОЛЬ, не 0.4−slew·dt
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);
    CHECK_EQ(sink.speedCalls, speedBefore);       // не через onTrackerSpeed()

    // Debounce сохранён: состояние лимитера ещё живо, но шагов нет.
    CHECK_TRUE(std::fabs(a.m_slewRateLimitterAlfa->value()) > 0.3);

    // 2 с таймерных тиков (200 × 10 мс) — команда не накапливается.
    const int callsAfterLoss = sink.speedCalls + sink.lossCalls;
    for (int i = 0; i < 200; ++i)
        a.step();
    CHECK_EQ(sink.speedCalls + sink.lossCalls, callsAfterLoss);
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);

    // Живой кадр снимает mute: контур продолжает работать (-no залипания).
    a.startTracking();
    a.setCurTrackerFrameDist(0.6f, 0.6f);
    a.step();
    CHECK_TRUE(sink.speedCalls > speedBefore);
}

void loss_frame_resets_catchup_but_keeps_drift_when_enabled()
{
    LossSink sink;
    TrackerAdapter a(makeMux());
    buildCommand(a, sink);
    const int speedBefore = sink.speedCalls;

    a.setUseLossDrift(true);
    a.setLossDrift(0.7f, -0.2f);
    a.onTrackingLossFrame();

    // Скорость догоняния сброшена, но дрейф-компенсация сохранена.
    CHECK_EQ(sink.lossCalls, 0);
    CHECK_EQ(sink.speedCalls, speedBefore + 1);
    CHECK_NEAR(sink.lastYaw, 0.7, 1e-6);
    CHECK_NEAR(sink.lastPitch, -0.2, 1e-6);

    // Дальше — только дрейф, без накопления старой скорости.
    const int calls = sink.speedCalls;
    for (int i = 0; i < 50; ++i)
        a.step();
    CHECK_EQ(sink.speedCalls, calls);
}

void hard_stop_zeroes_slew_and_never_reissues_old_speed()
{
    LossSink sink;
    TrackerAdapter a(makeMux());
    buildCommand(a, sink);
    CHECK_NEAR(std::fabs(a.m_slewRateLimitterAlfa->value()), 0.4, 1e-6);

    // 3-й кадр потери в хендлере вызывает stopTracking().
    a.onTrackingLossFrame();
    a.stopTracking();
    CHECK_EQ(sink.lossCalls, 2);
    CHECK_NEAR(sink.lastLossYaw, 0.0, 1e-9);
    CHECK_NEAR(sink.lastLossPitch, 0.0, 1e-9);
    // Жёсткий ноль: не «bumpless prev − slew·dt», а reset() в ноль.
    CHECK_NEAR(a.m_slewRateLimitterAlfa->value(), 0.0, 1e-9);
    CHECK_NEAR(a.m_slewRateLimitterBetta->value(), 0.0, 1e-9);

    const int total = sink.speedCalls + sink.lossCalls;
    for (int i = 0; i < 200; ++i)
        a.step();
    CHECK_EQ(sink.speedCalls + sink.lossCalls, total);
    CHECK_TRUE(!a.tracking);
    CHECK_TRUE(a.m_lossMuted);
}

void drift_bias_is_gated_by_stabilization_and_loss()
{
    CHECK_TRUE(trackerDriftBiasAllowed(true, true, false));
    CHECK_TRUE(!trackerDriftBiasAllowed(false, true, false)); // stab OFF
    CHECK_TRUE(!trackerDriftBiasAllowed(true, false, false)); // не разрешён
    CHECK_TRUE(!trackerDriftBiasAllowed(true, true, true));   // кадр потери

    BiasSink sink;
    sink.stabilization = false;      // как на скрытом/ручном TRACKING DIS
    sink.compensated = true;
    sink.trackingLoss = true;
    sink.onTrackerSpeed(0.0f, 0.0f);
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);
    sink.onTrackerLoss();
    CHECK_NEAR(sink.lastYaw, 0.0, 1e-9);   // ноль не превратился в -0.355
    CHECK_NEAR(sink.lastPitch, 0.0, 1e-9);

    // Включённая стабилизация + явное разрешение — компенсация жива.
    sink.stabilization = true;
    sink.trackingLoss = false;
    sink.onTrackerSpeed(/*pitch=*/4.0f, /*yaw=*/3.0f);
    CHECK_NEAR(sink.lastYaw, 3.0 + sink.yawCorr, 1e-6);   // float-квант
    CHECK_NEAR(sink.lastPitch, 4.0 + sink.pitchCorr, 1e-6);
}

// ═══ HOME_ZERO: виртуальный SETPOS-шаг обязан игнорировать stale-slowdown ═══
// При снятом трекере адаптер хранит ПОСЛЕДНИЕ флаги из старого кадра.
// enableSlowdownByPrepareScore=1 + prepareScore≈0.07 давали squarekoef≈0.005
// и speedScale≈0.005: Kp20×13.86° превращалось в ~0.1 °/с (только дрейф-биас).
void setpos_step_ignores_stale_tracker_slowdown()
{
    LossSink sink;
    TrackerAdapter a(makeFastMux());
    a.setSpeedSink(&sink);
    a.setSlewLimit(30.0f);
    // «Хвост» от последнего кадра сопровождения, трекера уже нет.
    a.m_enableSlowdownByPrepareScore = true;
    a.m_trackerPrepareScoreNorm = 0.07f;
    a.setFastZeroReturn(true);   // служебный возврат в ноль
    a.startTracking();

    TrackerAdapter::ErrorStepGains g{};
    g.valid = true;
    g.kpX = g.kpY = 20.0f; g.kdX = g.kdY = 2.0f;
    g.useVelocityDamping = false;

    for (int i = 0; i < 100; ++i)
        a.stepWithError(13.86f, 13.86f, 10.0f, true, 0.0f, 0.0f, &g);

    // Без исправления: squarekoef=0.0049 → команда ≈0.006 °/с, лимитер
    // почти нулевой. С исправлением: оба канала симметрично выходят в outLim.
    CHECK_TRUE(std::fabs(sink.lastYaw) > 15.0f);
    CHECK_TRUE(std::fabs(sink.lastPitch) > 15.0f);
    CHECK_NEAR(std::fabs(sink.lastYaw) - std::fabs(sink.lastPitch), 0.0, 1e-3);
    CHECK_TRUE(std::fabs(a.m_slewRateLimitterBetta->value()) > 15.0f);
}

// ═══ HOME_ZERO: мигание vp профиля не должно «залипать» тангаж ═══════════════
// Старый код на каждом нулевом vp делал slew->reset() и обнулял ФНЧ FF:
// команда тангажа падала до slew·dt = 0.1 °/с (10 мс, Slew_Limit=10) и
// не росла, пока курс (vy без миганий) спокойно уходил к outLim.
void pitch_command_survives_profile_feed_flicker()
{
    LossSink sink;
    TrackerAdapter a(makeFastMux());
    a.setSpeedSink(&sink);
    a.setSlewLimit(10.0f);
    a.setFastZeroReturn(true);   // только HOME_ZERO
    a.startTracking();

    for (int i = 0; i < 200; ++i) {
        const float vy = -5.0f;                       // курс: ровный feed
        const float vp = (i % 2 == 0) ? -5.0f : 0.0f; // тангаж: feed мигает
        a.stepWithError(142.0f, 13.86f, 10.0f, true, vy, vp, nullptr);
    }
    CHECK_TRUE(std::fabs(sink.lastYaw) > 10.0f);
    CHECK_TRUE(std::fabs(sink.lastPitch) > 10.0f);
    // Раньше RelationPitch/Yaw ≈ 0.1/35 ≈ 0.003; теперь обе оси одной скорости.
    CHECK_TRUE(std::fabs(sink.lastPitch) / std::fabs(sink.lastYaw) > 0.5);
    CHECK_TRUE(std::fabs(a.m_slewRateLimitterBetta->value()) > 10.0f);
}

// Обычный SETPOS (без флага HOME_ZERO) остаётся байт-в-байт прежним:
// slowdown из prepareScore и bumpless reset FF работают как раньше.
void normal_setpos_keeps_slowdown_and_ff_bumpless()
{
    LossSink sink;
    TrackerAdapter a(makeFastMux());
    a.setSpeedSink(&sink);
    a.setSlewLimit(10.0f);
    a.m_enableSlowdownByPrepareScore = true;
    a.m_trackerPrepareScoreNorm = 0.07f;
    a.startTracking();

    TrackerAdapter::ErrorStepGains g{};
    g.valid = true;
    g.kpX = g.kpY = 20.0f; g.kdX = g.kdY = 2.0f;
    g.useVelocityDamping = false;
    for (int i = 0; i < 100; ++i)
        a.stepWithError(13.86f, 13.86f, 10.0f, true, 0.0f, 0.0f, &g);
    CHECK_TRUE(std::fabs(sink.lastPitch) < 1.0f);   // score²≈0.005 гасит команду
    CHECK_TRUE(std::fabs(a.m_slewRateLimitterBetta->value()) < 1.0f);

    // И bumpless-ветка FF без флага: мигание vp по-прежнему сбрасывает limiter.
    LossSink sink2;
    TrackerAdapter a2(makeFastMux());
    a2.setSpeedSink(&sink2);
    a2.setSlewLimit(10.0f);
    a2.startTracking();
    for (int i = 0; i < 100; ++i) {
        const float vp = (i % 2 == 0) ? -5.0f : 0.0f;
        a2.stepWithError(13.86f, 13.86f, 10.0f, true, 0.0f, vp, nullptr);
    }
    CHECK_TRUE(std::fabs(sink2.lastPitch) <= 0.11f);  // slew·dt = 0.1 °/с
}

} // namespace

int main()
{
    RUN(first_loss_frame_is_real_zero_and_silent_afterwards);
    RUN(loss_frame_resets_catchup_but_keeps_drift_when_enabled);
    RUN(hard_stop_zeroes_slew_and_never_reissues_old_speed);
    RUN(drift_bias_is_gated_by_stabilization_and_loss);
    RUN(setpos_step_ignores_stale_tracker_slowdown);
    RUN(pitch_command_survives_profile_feed_flicker);
    RUN(normal_setpos_keeps_slowdown_and_ff_bumpless);
    REPORT_AND_RETURN();
}
