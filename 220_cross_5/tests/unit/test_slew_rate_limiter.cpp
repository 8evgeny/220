#include "test_harness.hpp"
#include "white_box.hpp"

namespace {

// Конструктор задаёт СКОРОСТЬ в °/с. За один 20-мс такт выход меняется
// не более чем на value * 0.02: 5 °/с → 0.1°/такт, 12.5 °/с → 0.25°/такт.
void slew_clamps_delta_per_tick()
{
    SlewRateLimiter lim(5.0f);   // 5 °/с = 0.1° за 20 мс
    CHECK_NEAR(lim.m_prev, 0.0, 1e-9);

    CHECK_NEAR(lim.limit(1.0f), 0.1, 1e-6);
    CHECK_NEAR(lim.limit(1.0f), 0.2, 1e-6);
    CHECK_NEAR(lim.limit(-1.0f), 0.1, 1e-6);
    CHECK_NEAR(lim.limit(0.0f), 0.0, 1e-6);
    CHECK_NEAR(lim.limit(0.0f), 0.0, 1e-6);
    CHECK_NEAR(lim.limit(0.05f), 0.05, 1e-6);
    CHECK_NEAR(lim.m_prev, 0.05, 1e-6);
}

void slew_reset_sets_reference_point()
{
    SlewRateLimiter lim(5.0f);   // 0.1°/такт
    lim.limit(1.0f); // m_prev == 0.1

    lim.reset(5.0f);
    CHECK_NEAR(lim.m_prev, 5.0, 1e-9);
    CHECK_NEAR(lim.limit(5.05f), 5.05, 1e-6);
    CHECK_NEAR(lim.limit(4.0f), 4.95, 1e-6);

    lim.reset();
    CHECK_NEAR(lim.m_prev, 0.0, 1e-9);
    CHECK_NEAR(lim.limit(1.0f), 0.1, 1e-6);
}

void slew_zero_delta_freezes_output()
{
    SlewRateLimiter lim(0.0f);
    CHECK_NEAR(lim.limit(100.0f), 0.0, 1e-9);
    CHECK_NEAR(lim.limit(-100.0f), 0.0, 1e-9);
    lim.reset(7.0f);
    CHECK_NEAR(lim.limit(-3.0f), 7.0, 1e-9);
}

void slew_non_finite_input_does_not_poison_state()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    SlewRateLimiter lim(5.0f);   // 0.1°/такт
    CHECK_NEAR(lim.limit(0.5f), 0.1, 1e-6);
    CHECK_NEAR(lim.limit(nan), 0.1, 1e-6); // hold last valid value
    CHECK_NEAR(lim.limit(inf), 0.1, 1e-6);
    CHECK_NEAR(lim.m_prev, 0.1, 1e-6);
    CHECK_NEAR(lim.limit(1.0f), 0.2, 1e-6); // still works afterwards

    lim.reset(nan);
    CHECK_NEAR(lim.m_prev, 0.0, 1e-9);
    lim.reset(inf);
    CHECK_NEAR(lim.m_prev, 0.0, 1e-9);

    SlewRateLimiter badDelta(nan);
    CHECK_NEAR(badDelta.limit(100.0f), 0.0, 1e-9); // degenerate limiter freezes
}

void slew_converges_with_bounded_steps()
{
    SlewRateLimiter lim(12.5f);  // 12.5 °/с = 0.25° за 20 мс
    float prev = 0.0f;
    for (int i = 1; i <= 4; ++i) // 0.25, 0.5, 0.75, 1.0 -> target reached
    {
        const float out = lim.limit(1.0f);
        const float delta = out - prev;
        CHECK(delta <= 0.25f + 1e-6f);
        CHECK(delta >= -0.25f - 1e-6f);
        CHECK_NEAR(out, 0.25f * i, 1e-6);
        prev = out;
    }
    CHECK_NEAR(lim.limit(1.0f), 1.0, 1e-6); // no overshoot past the target

    // Symmetric behaviour in the negative direction.
    CHECK_NEAR(lim.limit(-1.0f), 0.75, 1e-6);
    CHECK_NEAR(lim.limit(-1.0f), 0.5, 1e-6);
    CHECK_NEAR(lim.limit(-1.0f), 0.25, 1e-6);
}

// Аппаратный предел ГСП — 30 °/с. За 20-мс кадр это максимум 0.6°;
// «30° за кадр» (= 1500 °/с) физически невозможно.
void slew_30_deg_s_hardware_cap()
{
    SlewRateLimiter lim(30.0f);
    const float dt = SlewRateLimiter::kDefaultDtS;
    CHECK_NEAR(lim.limit(18.0f, dt), 0.6, 1e-6);
    CHECK_NEAR(lim.limit(18.0f, dt), 1.2, 1e-6);
    CHECK(std::fabs(lim.value() - 1.2f) <= 2.0f * 0.6f + 1e-6f);
    CHECK(lim.value() < 18.0f);   // 18° за один кадр недостижимо
    // При dt=10 мс предел вдвое меньше: 0.3°/такт.
    SlewRateLimiter fast(30.0f);
    CHECK_NEAR(fast.limit(18.0f, 0.01f), 0.3, 1e-6);
}

} // namespace

void register_slew_rate_limiter_tests()
{
    ADD_TEST("SlewRateLimiter: clamps delta per 20 ms tick (input in deg/s)",
             slew_clamps_delta_per_tick);
    ADD_TEST("SlewRateLimiter: reset sets reference point",
             slew_reset_sets_reference_point);
    ADD_TEST("SlewRateLimiter: zero delta freezes output",
             slew_zero_delta_freezes_output);
    ADD_TEST("SlewRateLimiter: NaN/Inf input is ignored",
             slew_non_finite_input_does_not_poison_state);
    ADD_TEST("SlewRateLimiter: monotonic convergence with bounded steps",
             slew_converges_with_bounded_steps);
    ADD_TEST("SlewRateLimiter: 30 deg/s cap = 0.6 deg per 20 ms tick",
             slew_30_deg_s_hardware_cap);
}
