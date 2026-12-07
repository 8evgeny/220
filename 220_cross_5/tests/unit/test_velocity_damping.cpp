// ═══════════════════════════════════════════════════════════════════════════
//  Режим демпфирования по скорости факта: часть результата AUTOTUNE,
//  перенос в SETPOS и неизменяемость при пересоздании адаптера.
//
//  Проверки (без Qt, без платы, без подмены порогов):
//   1. AutotuneResult::useVelocityDamping выставляется циклом AUTOTUNE.
//   2. ErrorStepGains с флагом доезжает до адаптера и переживает
//      resetControlState() / пересоздание адаптера (applyGains-путь).
//   3. При Ki=0 у центра используется полный Kp (nearCenter не режет
//      усиление, из-за чего ошибка «висела» на границе полосы 0.4°).
// ═══════════════════════════════════════════════════════════════════════════
#include "test_harness.hpp"
#include "auto_tuner.h"
#include "vdb_vrt_tracker_adapter_impl.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

struct Sink : ITrackerSpeedSink
{
    float yaw = 0.0f, pitch = 0.0f;
    int calls = 0;
    void onTrackerSpeed(float p, float y) override
    {
        pitch = p; yaw = y; ++calls;
    }
};

TrackerAdapter::ChannelsPidMultiplexors configGains()
{
    TrackerAdapter::ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &one = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            one.basePidK[ax] = {5.0f, 0.0f, 0.5f, 1.0f, 20.0f};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            one.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                one.multiAxisK[f].oneAxisPIDFov[ax] = {1, 1, 1, 1};
        }
    }
    return k;
}

TrackerAdapter::ErrorStepGains tunedGains(bool damping)
{
    TrackerAdapter::ErrorStepGains g;
    g.kpX = g.kpY = 2.0f;
    g.kdX = g.kdY = 6.0f;      // «чистая» пара автотюнера
    g.integralBandDeg = 0.4f;
    g.useVelocityDamping = damping;
    g.valid = true;
    return g;
}

// Два шага с меняющейся ошибкой: на втором шаге оценка скорости факта
// отлична от нуля, поэтому режим демпфирования observable в команде.
float stepTwice(TrackerAdapter *a, Sink &s, const TrackerAdapter::ErrorStepGains &g)
{
    a->setSpeedSink(&s);
    a->setSlewLimit(30.0f);
    a->startTracking();
    a->stepWithError(-3.0f, 0.0f, 20.0f, true, 0.0f, 0.0f, &g);
    a->stepWithError(-2.0f, 0.0f, 20.0f, true, 0.0f, 0.0f, &g);
    // До slew-лимитера: серво-команда контура, в ней виден Kv·v_факта.
    return a->diag().pidYaw;
}

void autotune_result_keeps_damping_mode()
{
    AutotuneConfig cfg{};
    cfg.maxApproachMs = 2500;
    cfg.holdMs = 500;
    cfg.useVelocityDamping = false;   // явный выбор режима, отличный от дефолта

    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    CHECK(!t.result().valid);

    float yaw = 0.0f, pitch = 0.0f;
    int64_t now = 0;
    while (t.active() && now < 200000) {
        float kp = 5.0f, kd = 0.0f;
        t.currentGains(kp, kd);
        const float cmd = std::clamp(-kp * t.error(), -30.0f, 30.0f);
        if (t.yawPhase()) yaw -= std::clamp(cmd, -30.0f, 30.0f) * 0.02f;
        else              pitch -= std::clamp(cmd, -30.0f, 30.0f) * 0.02f;
        now += 20;
        t.feed(yaw, pitch, now);
    }
    const AutotuneResult r = t.result();
    std::printf("  autotune: valid=%d steps=%d damping=%d\n",
                int(r.valid), r.scenariosDone, int(r.useVelocityDamping));
    CHECK(r.valid);
    CHECK(r.scenariosDone > 0);
    // Режим, выбранный на старте, доезжает до результата и дальше — в SETPOS.
    CHECK(r.useVelocityDamping == false);

    // Значение по умолчанию — рабочий режим (включён), без новых ручных порогов.
    CHECK(AutotuneConfig{}.useVelocityDamping);
    CHECK(AutotuneResult{}.useVelocityDamping);
    CHECK(TrackerAdapter::ErrorStepGains{}.useVelocityDamping);
}

void setpos_gains_survive_adapter_rebuild()
{
    const auto off = tunedGains(false);
    Sink s1;
    TrackerAdapter a1(configGains());
    const float first = stepTwice(&a1, s1, off);

    a1.resetControlState();
    Sink s2;
    const float afterReset = stepTwice(&a1, s2, off);
    CHECK_NEAR(afterReset, first, 1e-5);

    // «applyGains» = пересоздание адаптера с тем же результатом автотюнера.
    Sink s3;
    TrackerAdapter a2(configGains());
    const float afterRebuild = stepTwice(&a2, s3, off);
    CHECK_NEAR(afterRebuild, first, 1e-5);

    Sink s4;
    TrackerAdapter a3(configGains());
    const float withDamping = stepTwice(&a3, s4, tunedGains(true));
    std::printf("  SETPOS cmd: damping off=%+7.4f on=%+7.4f\n", first, withDamping);
    CHECK(std::fabs(withDamping - first) > 0.01f);
}

void no_integral_uses_full_kp_near_center()
{
    Sink s;
    TrackerAdapter a(configGains());
    a.setSpeedSink(&s);
    a.setSlewLimit(30.0f);
    a.startTracking();
    const auto g = tunedGains(true);
    // Постоянная ошибка 0.3°: производная факта равна нулю, демпфирование
    // вклада не даёт — остаётся чистый P с полным Kp=2 из AUTOTUNE.
    for (int i = 0; i < 6; ++i)
        a.stepWithError(-0.3f, 0.0f, 20.0f, true, 0.0f, 0.0f, &g);
    const float u = a.diag().pidYaw;
    std::printf("  near-center u(Kp=2, err=0.3)=%+7.4f\n", u);
    CHECK_NEAR(std::fabs(u), 0.6f, 0.02f);
}

} // namespace

int main()
{
    ADD_TEST("AUTOTUNE result carries velocity-damping mode",
             autotune_result_keeps_damping_mode);
    ADD_TEST("SETPOS gains survive adapter rebuild, mode observable",
             setpos_gains_survive_adapter_rebuild);
    ADD_TEST("No integral: full Kp at 0.3 deg (no nearCenter collapse)",
             no_integral_uses_full_kp_near_center);
    return htest::harness().run();
}
