#include "test_harness.hpp"
#include "white_box.hpp"

namespace {

void filter_defaults_and_first_sample_passthrough()
{
    SimpleExponentialFilter f;
    CHECK_NEAR(f.getAlpha(), 0.1, 1e-6);
    CHECK(!f.isInitialized());
    CHECK_NEAR(f.getValue(), 0.0, 1e-9);

    CHECK_NEAR(f.update(10.0f), 10.0, 1e-9); // first sample is not smoothed
    CHECK(f.isInitialized());
    CHECK_NEAR(f.getValue(), 10.0, 1e-9);
}

void filter_exact_recurrence()
{
    SimpleExponentialFilter f(0.1f);
    CHECK_NEAR(f.update(10.0f), 10.0, 1e-6);
    // 0.1*20 + 0.9*10 = 11
    CHECK_NEAR(f.update(20.0f), 11.0, 1e-6);
    // 0.1*20 + 0.9*11 = 11.9
    CHECK_NEAR(f.update(20.0f), 11.9, 1e-6);
    // 0.1*0 + 0.9*11.9 = 10.71
    CHECK_NEAR(f.update(0.0f), 10.71, 1e-5);
    CHECK_NEAR(f.getValue(), 10.71, 1e-5);
}

void filter_reset_clears_state()
{
    SimpleExponentialFilter f(0.5f);
    f.update(100.0f);
    CHECK(f.isInitialized());

    f.reset();
    CHECK(!f.isInitialized());
    CHECK_NEAR(f.getValue(), 0.0, 1e-9);

    CHECK_NEAR(f.update(5.0f), 5.0, 1e-9); // passthrough again
    CHECK_NEAR(f.update(15.0f), 10.0, 1e-6);
}

void filter_alpha_validation()
{
    SimpleExponentialFilter f(0.1f);
    f.setAlpha(0.5f);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);

    f.setAlpha(0.0f);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9); // invalid values ignored
    f.setAlpha(1.5f);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);
    f.setAlpha(-0.2f);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);

    // NaN and infinities must be rejected too (NaN used to slip through both
    // the constructor and setAlpha because !(alpha <= 0 || alpha > 1) is true).
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    f.setAlpha(nan);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);
    f.setAlpha(inf);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);
    f.setAlpha(-inf);
    CHECK_NEAR(f.getAlpha(), 0.5, 1e-9);

    // Invalid constructor alpha falls back to 0.1.
    SimpleExponentialFilter f0(0.0f), fneg(-1.0f), fbig(1.01f);
    CHECK_NEAR(f0.getAlpha(), 0.1, 1e-6);
    CHECK_NEAR(fneg.getAlpha(), 0.1, 1e-6);
    CHECK_NEAR(fbig.getAlpha(), 0.1, 1e-6);

    SimpleExponentialFilter fnan(nan), finf(inf), fninf(-inf);
    CHECK_NEAR(fnan.getAlpha(), 0.1, 1e-6);
    CHECK_NEAR(finf.getAlpha(), 0.1, 1e-6);
    CHECK_NEAR(fninf.getAlpha(), 0.1, 1e-6);
}

void filter_non_finite_measurement_is_ignored()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    SimpleExponentialFilter f(0.5f);
    f.update(10.0f);
    CHECK_NEAR(f.update(nan), 10.0, 1e-9);
    CHECK_NEAR(f.update(inf), 10.0, 1e-9);
    CHECK_NEAR(f.getValue(), 10.0, 1e-9);
    CHECK_NEAR(f.update(20.0f), 15.0, 1e-6); // recurrence survives

    SimpleExponentialFilter fresh;
    CHECK_NEAR(fresh.update(nan), 0.0, 1e-9);
    CHECK(!fresh.isInitialized());
    CHECK_NEAR(fresh.update(5.0f), 5.0, 1e-9);
}

void filter_alpha_one_is_passthrough()
{
    SimpleExponentialFilter f(1.0f);
    CHECK_NEAR(f.update(1.0f), 1.0, 1e-9);
    CHECK_NEAR(f.update(2.0f), 2.0, 1e-9);
    CHECK_NEAR(f.update(-3.0f), -3.0, 1e-9);
}

void filter_small_alpha_converges_monotonically()
{
    SimpleExponentialFilter f(0.1f);
    f.update(0.0f);
    float prev = 0.0f;
    for (int i = 0; i < 50; ++i)
    {
        const float v = f.update(100.0f);
        CHECK(v >= prev - 1e-6f); // monotone approach to the constant input
        prev = v;
    }
    // 1 - 0.9^50 = 0.99485 -> 99.485
    CHECK_NEAR(prev, 99.485, 0.01);
    CHECK(prev < 100.0f); // exponential filter never reaches it exactly
}

} // namespace

void register_exponential_filter_tests()
{
    ADD_TEST("ExpFilter: defaults and first-sample passthrough",
             filter_defaults_and_first_sample_passthrough);
    ADD_TEST("ExpFilter: exact recurrence", filter_exact_recurrence);
    ADD_TEST("ExpFilter: reset clears state", filter_reset_clears_state);
    ADD_TEST("ExpFilter: alpha validation", filter_alpha_validation);
    ADD_TEST("ExpFilter: NaN/Inf measurement is ignored",
             filter_non_finite_measurement_is_ignored);
    ADD_TEST("ExpFilter: alpha=1 is a passthrough",
             filter_alpha_one_is_passthrough);
    ADD_TEST("ExpFilter: slow filter converges monotonically",
             filter_small_alpha_converges_monotonically);
}
