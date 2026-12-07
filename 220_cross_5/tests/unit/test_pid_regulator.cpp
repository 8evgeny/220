#include "test_harness.hpp"
#include "white_box.hpp"

// ─────────────────────────────────────────────────────────────────────────────
//  PIDRegulator.  The implementation deliberately has NO dt term:
//      m_integ = err * m_ki + m_integ;
//      d_gain  = (err - err_prev) * m_kd;
//  so the effective Ki and Kd depend on the frequency of calc() calls.
//  Several tests below pin that behaviour down numerically.
// ─────────────────────────────────────────────────────────────────────────────

namespace {

void pid_default_ctor_is_neutral()
{
    PIDRegulator p;
    CHECK_NEAR(p.m_kp, 0.0, 1e-9);
    CHECK_NEAR(p.m_ki, 0.0, 1e-9);
    CHECK_NEAR(p.m_kd, 0.0, 1e-9);
    CHECK_NEAR(p.m_output_lim, 0.02, 1e-9);
    CHECK_NEAR(p.m_integ_lim, 0.01, 1e-9);

    // all gains zero => output zero even for a large error
    CHECK_NEAR(p.calc(100.0f), 0.0, 1e-9);
}

void pid_exact_p_plus_i_plus_d()
{
    PIDRegulator p;
    p.set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
    p.reset();

    // step 1: p=0.2, d=(0.2-0)*0.5=0.1, i=0.2*0.2=0.04
    CHECK_NEAR(p.calc(0.2f), 0.34, 1e-6);
    CHECK_NEAR(p.m_integ, 0.04, 1e-6);
    CHECK_NEAR(p.m_err_prev, 0.2, 1e-6);

    // step 2: p=0.1, d=(0.1-0.2)*0.5=-0.05, i=0.04+0.1*0.2=0.06
    CHECK_NEAR(p.calc(0.1f), 0.11, 1e-6);
    CHECK_NEAR(p.m_integ, 0.06, 1e-6);
}

void pid_output_limit_is_symmetric()
{
    PIDRegulator p;
    p.set_coefs(2.0f, 0.0f, 0.0f, 0.5f, 1.0f);
    p.reset();

    CHECK_NEAR(p.calc(1.0f), 0.5, 1e-9);
    CHECK_NEAR(p.calc(-1.0f), -0.5, 1e-9);
    CHECK_NEAR(p.calc(0.2f), 0.4, 1e-6); // inside the limit: no clipping

    p.set_coefs(2.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    CHECK_NEAR(p.calc(1.0f), 0.0, 1e-9); // zero limit freezes the output
}

void pid_integral_limit_clamps_magnitude_and_keeps_sign()
{
    PIDRegulator p;
    p.set_coefs(0.0f, 1.0f, 0.0f, 10.0f, 0.05f);
    p.reset();

    CHECK_NEAR(p.calc(1.0f), 0.05, 1e-6);
    CHECK_NEAR(p.m_integ, 0.05, 1e-6);

    // raw integral would be 0.05 - 1.0 = -0.95; clamped back to -0.05
    CHECK_NEAR(p.calc(-1.0f), -0.05, 1e-6);
    CHECK_NEAR(p.m_integ, -0.05, 1e-6);

    // zero integral limit disables the integrator completely
    p.set_coefs(0.0f, 1.0f, 0.0f, 10.0f, 0.0f);
    p.reset();
    CHECK_NEAR(p.calc(1.0f), 0.0, 1e-9);
    CHECK_NEAR(p.m_integ, 0.0, 1e-9);
}

void pid_four_arg_ctor_sets_integral_limit_from_output_lim()
{
    // The 4-argument ctor has no integral-limit parameter: it uses |output_lim|
    // as a sane, non-negative default instead of leaving the 0.01 default.
    PIDRegulator p(1.0f, 0.5f, 0.25f, 0.3f);
    CHECK_NEAR(p.m_integ_lim, 0.3, 1e-6);

    p.reset();
    // p=0.1, d=0.1*0.25=0.025, i=0.1*0.5=0.05 (inside 0.3) -> 0.175
    CHECK_NEAR(p.m_integ, 0.0, 1e-9);
    CHECK_NEAR(p.calc(0.1f), 0.175, 1e-6);
    CHECK_NEAR(p.m_integ, 0.05, 1e-9);
}

void pid_negative_integral_limit_keeps_integral_sign()
{
    PIDRegulator p;
    p.set_coefs(0.0f, 1.0f, 0.0f, 10.0f, -0.05f);
    p.reset();
    // A limit is a magnitude: the sign of the integral must not be inverted.
    CHECK_NEAR(p.m_integ_lim, 0.05, 1e-9);
    CHECK_NEAR(p.calc(1.0f), 0.05, 1e-6);
    CHECK_NEAR(p.m_integ, 0.05, 1e-6);
    CHECK_NEAR(p.calc(-1.0f), -0.05, 1e-6);
    CHECK_NEAR(p.m_integ, -0.05, 1e-6);

    // Even a directly assigned negative limit (white box) is handled by calc().
    p.m_integ_lim = -0.02f;
    p.reset();
    CHECK_NEAR(p.calc(1.0f), 0.02, 1e-6);
    CHECK_NEAR(p.m_integ, 0.02, 1e-6);
}

void pid_negative_output_limit_keeps_command_sign()
{
    // A limit is a magnitude. With a negative OutLim the old calc() had
    // fabs(output) > (-lim) always true and returned -lim for a positive
    // error — positive feedback in the tracking loop.
    PIDRegulator p;
    p.set_coefs(2.0f, 0.0f, 0.0f, -0.5f, -1.0f);
    p.reset();
    CHECK_NEAR(p.m_output_lim, 0.5, 1e-9);
    CHECK_NEAR(p.m_integ_lim, 1.0, 1e-9);
    CHECK_NEAR(p.calc(1.0f), 0.5, 1e-9);
    CHECK_NEAR(p.calc(-1.0f), -0.5, 1e-9);

    // 4-arg ctor must normalize the limit too.
    PIDRegulator q(2.0f, 0.0f, 0.0f, -0.5f);
    CHECK_NEAR(q.m_output_lim, 0.5, 1e-9);
    CHECK_NEAR(q.m_integ_lim, 0.5, 1e-9);
    q.reset();
    CHECK_NEAR(q.calc(1.0f), 0.5, 1e-9);

    // Direct (white-box) assignment is handled by calc() as well.
    q.m_output_lim = -0.25f;
    CHECK_NEAR(q.calc(-1.0f), -0.25, 1e-9);
}

void pid_non_finite_error_keeps_state()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    PIDRegulator p;
    p.set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
    p.reset();
    CHECK_NEAR(p.calc(0.2f), 0.34, 1e-6);

    CHECK_NEAR(p.calc(nan), 0.0, 1e-9);
    CHECK_NEAR(p.m_integ, 0.04, 1e-6);   // unchanged
    CHECK_NEAR(p.m_err_prev, 0.2, 1e-6); // unchanged
    CHECK_NEAR(p.calc(0.2f), 0.28, 1e-6); // loop continues normally
}

void pid_integral_has_no_dt()
{
    PIDRegulator p;
    p.set_coefs(0.0f, 0.1f, 0.0f, 10.0f, 10.0f);
    p.reset();

    for (int i = 1; i <= 5; ++i)
        CHECK_NEAR(p.calc(0.1f), 0.01 * i, 1e-6); // 0.01, 0.02, ... 0.05

    // reset() really clears the accumulator and the previous error
    p.reset();
    CHECK_NEAR(p.m_integ, 0.0, 1e-9);
    CHECK_NEAR(p.calc(0.1f), 0.01, 1e-6);
}

void pid_step_frequency_changes_effective_ki()
{
    // Same 0.1 s of simulated time: 5 calls (50 Hz, Step_MS=20) vs 10 calls
    // (100 Hz).  A dt-aware integrator would give 0.01 in BOTH cases; here
    // the 100 Hz regulator integrates twice as fast.
    PIDRegulator at50hz, at100hz;
    at50hz.set_coefs(0.0f, 0.1f, 0.0f, 10.0f, 10.0f);
    at100hz.set_coefs(0.0f, 0.1f, 0.0f, 10.0f, 10.0f);
    at50hz.reset();
    at100hz.reset();

    for (int i = 0; i < 5; ++i)
        at50hz.calc(0.1f);
    for (int i = 0; i < 10; ++i)
        at100hz.calc(0.1f);

    CHECK_NEAR(at50hz.m_integ, 0.05, 1e-6);
    CHECK_NEAR(at100hz.m_integ, 0.10, 1e-6);
    CHECK_NEAR(at100hz.m_integ, 2.0 * at50hz.m_integ, 1e-6);
}

void pid_step_frequency_changes_effective_kd()
{
    PIDRegulator one_step, ten_steps;
    one_step.set_coefs(0.0f, 0.0f, 0.5f, 10.0f, 10.0f);
    ten_steps.set_coefs(0.0f, 0.0f, 0.5f, 10.0f, 10.0f);
    one_step.reset();
    ten_steps.reset();

    // One 0.1 jump: d = 0.1 * 0.5 = 0.05.
    CHECK_NEAR(one_step.calc(0.1f), 0.05, 1e-6);

    // Ten 0.01 jumps ending at the same error: last d = 0.01 * 0.5 = 0.005.
    float last = 0.0f;
    for (int i = 1; i <= 10; ++i)
        last = ten_steps.calc(0.01f * i);
    CHECK_NEAR(ten_steps.m_err_prev, 0.1, 1e-6);
    CHECK_NEAR(last, 0.005, 1e-6);
    CHECK_NEAR(one_step.m_integ, ten_steps.m_integ, 1e-9); // both zero
}

void pid_reset_kills_derivative_kick()
{
    PIDRegulator p;
    p.set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
    p.reset();

    CHECK_NEAR(p.calc(0.2f), 0.34, 1e-6);
    // Without reset the next identical error gives d=0 -> 0.2+0.08=0.28.
    CHECK_NEAR(p.calc(0.2f), 0.28, 1e-6);

    p.reset();
    CHECK_NEAR(p.m_integ, 0.0, 1e-9);
    CHECK_NEAR(p.m_err_prev, 0.0, 1e-9);
    // State is back to the initial one: p=0.2, d=(0.2-0)*0.5=0.1,
    // i=0.2*0.2=0.04 -> same 0.34 as the very first call.
    CHECK_NEAR(p.calc(0.2f), 0.34, 1e-6);
}

} // namespace

void register_pid_tests()
{
    ADD_TEST("PID: default constructor is neutral", pid_default_ctor_is_neutral);
    ADD_TEST("PID: exact P + I + D arithmetic", pid_exact_p_plus_i_plus_d);
    ADD_TEST("PID: symmetric output limit", pid_output_limit_is_symmetric);
    ADD_TEST("PID: integral limit keeps magnitude and sign",
             pid_integral_limit_clamps_magnitude_and_keeps_sign);
    ADD_TEST("PID: 4-arg ctor sets integral limit from output limit",
             pid_four_arg_ctor_sets_integral_limit_from_output_lim);
    ADD_TEST("PID: negative integral limit keeps integral sign",
             pid_negative_integral_limit_keeps_integral_sign);
    ADD_TEST("PID: negative output limit keeps command sign",
             pid_negative_output_limit_keeps_command_sign);
    ADD_TEST("PID: NaN error keeps regulator state",
             pid_non_finite_error_keeps_state);
    ADD_TEST("PID: integral accumulates without dt", pid_integral_has_no_dt);
    ADD_TEST("PID: step frequency changes effective Ki",
             pid_step_frequency_changes_effective_ki);
    ADD_TEST("PID: step frequency changes effective Kd",
             pid_step_frequency_changes_effective_kd);
    ADD_TEST("PID: reset restores initial regulator response",
             pid_reset_kills_derivative_kick);
}
