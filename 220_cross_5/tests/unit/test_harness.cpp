#include "test_harness.hpp"

namespace htest {

Harness &harness()
{
    static Harness instance;
    return instance;
}

void Harness::add(const char *name, TestFn fn)
{
    m_tests.push_back({name, fn});
}

void Harness::fail(const char *expr, const char *file, int line)
{
    ++m_failedChecks;
    ++m_failedChecksInTest;
    std::fprintf(stderr, "    CHECK failed: %s\n      at %s:%d\n",
                 expr, file, line);
}

void Harness::failNear(const char *actualExpr, const char *expectedExpr,
                       const char *epsExpr, double actual, double expected,
                       double eps, const char *file, int line)
{
    ++m_failedChecks;
    ++m_failedChecksInTest;
    std::fprintf(stderr,
                 "    CHECK_NEAR failed: %s (%.9g) ~= %s (%.9g) +/- %s (%.9g)\n"
                 "      at %s:%d\n",
                 actualExpr, actual, expectedExpr, expected,
                 epsExpr, eps, file, line);
}

int Harness::run()
{
    int failedTests = 0;

    std::printf("Running %zu host tests\n", m_tests.size());
    for (const TestCase &tc : m_tests)
    {
        m_failedChecksInTest = 0;
        std::printf("[ RUN      ] %s\n", tc.name);
        std::fflush(stdout);

        tc.fn();

        if (m_failedChecksInTest != 0)
        {
            ++failedTests;
            std::printf("[  FAILED  ] %s (%d failed check(s))\n",
                        tc.name, m_failedChecksInTest);
        }
        else
        {
            std::printf("[       OK ] %s\n", tc.name);
        }
    }

    std::printf("\n============================================================\n");
    std::printf("Result: %zu test(s), %d failed test(s), %d failed check(s)\n",
                m_tests.size(), failedTests, m_failedChecks);
    std::printf("============================================================\n");

    return failedTests == 0 ? 0 : 1;
}

} // namespace htest
