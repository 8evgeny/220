#ifndef GOEN220_TESTS_UNIT_TEST_HARNESS_HPP
#define GOEN220_TESTS_UNIT_TEST_HARNESS_HPP

// Minimal self-contained test harness (no gtest / catch2 available on host).

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace htest {

using TestFn = void (*)();

struct TestCase
{
    const char *name;
    TestFn fn;
};

class Harness
{
public:
    void add(const char *name, TestFn fn);
    int run();

    // Called by CHECK / CHECK_NEAR only.
    void fail(const char *expr, const char *file, int line);
    void failNear(const char *actualExpr, const char *expectedExpr,
                  const char *epsExpr, double actual, double expected,
                  double eps, const char *file, int line);

private:
    std::vector<TestCase> m_tests;
    int m_failedChecks = 0;
    int m_failedChecksInTest = 0;
};

Harness &harness();

} // namespace htest

#define CHECK(expr)                                                            \
    do {                                                                       \
        if (!(expr))                                                           \
            htest::harness().fail(#expr, __FILE__, __LINE__);                  \
    } while (false)

// Absolute-error comparison; also rejects NaN / inf in either operand.
#define CHECK_NEAR(actual, expected, eps)                                      \
    do {                                                                       \
        const double ht_actual_ = static_cast<double>(actual);                \
        const double ht_expected_ = static_cast<double>(expected);            \
        const double ht_eps_ = static_cast<double>(eps);                      \
        if (!(std::isfinite(ht_actual_) && std::isfinite(ht_expected_) &&     \
              std::fabs(ht_actual_ - ht_expected_) <= ht_eps_))               \
            htest::harness().failNear(#actual, #expected, #eps,               \
                                      ht_actual_, ht_expected_, ht_eps_,      \
                                      __FILE__, __LINE__);                    \
    } while (false)

#define ADD_TEST(name, fn) htest::harness().add((name), &(fn))

#endif // GOEN220_TESTS_UNIT_TEST_HARNESS_HPP
