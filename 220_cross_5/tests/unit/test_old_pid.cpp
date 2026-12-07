#include "test_harness.hpp"
#include "Pid.h"

// ─────────────────────────────────────────────────────────────────────────────
//  Old (pre-adapter) PID contour.  It is still used when
//  TrackerControl.UseAdapter == false, so its output limit must obey the same
//  "limit is a magnitude" rule as PIDRegulator.
// ─────────────────────────────────────────────────────────────────────────────

namespace {

void old_pid_negative_output_limit_keeps_sign()
{
    Pid p(1.0f, 0.0f, 0.0f);
    p.setOutputLimit(-2.0f);

    // std::clamp(v, -lim, lim) with a negative lim has low > high: the old
    // code returned +2 for any input, inverting negative commands.
    // Kp=1, Ki=Kd=0: raw output is +/-1 (inside the +/-2 limit), while with
    // the old negative limit std::clamp returned +2 for BOTH signs.
    CHECK_NEAR(p.getPidOutput(1.0f), 1.0, 1e-9);
    CHECK_NEAR(p.getPidOutput(-1.0f), -1.0, 1e-9);
    CHECK_NEAR(p.getPidOutput(0.25f), 0.25, 1e-9);

    p.setOutputLimit(0.0f);
    CHECK_NEAR(p.getPidOutput(1.0f), 0.0, 1e-9);
}

void old_pid_integral_and_derivative_are_symmetric()
{
    Pid p(0.5f, 0.2f, 0.1f);
    p.setOutputLimit(100.0f);

    // First step: P=0.1, I=0.2*0.2=0.04, D=0.1*0.2=0.02 -> 0.16.
    CHECK_NEAR(p.getPidOutput(0.2f), 0.16, 1e-6);
    // Second identical step: P=0.1, I=0.2*0.4=0.08, D=0 -> 0.18.
    CHECK_NEAR(p.getPidOutput(0.2f), 0.18, 1e-6);
    // P=-0.1, I=0.2*0.2=0.04, D=0.1*(-0.2-0.2)=-0.04 -> -0.1.
    CHECK_NEAR(p.getPidOutput(-0.2f), -0.1, 1e-6);
}

} // namespace

void register_old_pid_tests()
{
    ADD_TEST("Old Pid: negative output limit keeps command sign",
             old_pid_negative_output_limit_keeps_sign);
    ADD_TEST("Old Pid: integral and derivative are symmetric",
             old_pid_integral_and_derivative_are_symmetric);
}
