#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

// Микро-фреймворк юнит-тестов (без внешних зависимостей, C++17).
// Использование:
//   #include "test_framework.h"
//   ... CHECK_NEAR(a, b, eps); CHECK_TRUE(x); CHECK_EQ_INT(a, b);
//   int main() { RUN(test_foo); REPORT_AND_RETURN(); }

#include <cmath>
#include <cstdio>

namespace tf {

inline int g_pass = 0;
inline int g_fail = 0;

inline void checkNear(double a, double b, double eps, const char *what, int line)
{
    if (std::fabs(a - b) <= eps) {
        ++g_pass;
    } else {
        ++g_fail;
        std::printf("  FAIL (line %d): %s\n    got %.9g, want %.9g (eps %.3g)\n",
                    line, what, a, b, eps);
    }
}

inline void checkTrue(bool x, const char *what, int line)
{
    if (x) { ++g_pass; }
    else   { ++g_fail; std::printf("  FAIL (line %d): %s\n", line, what); }
}

inline void checkEqLong(long long a, long long b, const char *what, int line)
{
    if (a == b) { ++g_pass; }
    else {
        ++g_fail;
        std::printf("  FAIL (line %d): %s\n    got %lld, want %lld\n",
                    line, what, a, b);
    }
}

} // namespace tf

#define CHECK_NEAR(a, b, eps)   tf::checkNear((a), (b), (eps), #a " ~= " #b, __LINE__)
#define CHECK_TRUE(x)           tf::checkTrue(!!(x), #x, __LINE__)
#define CHECK_EQ(a, b)          tf::checkEqLong((long long)(a), (long long)(b), #a " == " #b, __LINE__)

#define RUN(fn)  do { std::puts("[" #fn "]"); fn(); } while (0)

#define REPORT_AND_RETURN()                                            \
    do {                                                               \
        std::printf("═══ %d passed, %d failed ═══\n",                  \
                    tf::g_pass, tf::g_fail);                           \
        return (tf::g_fail == 0) ? 0 : 1;                              \
    } while (0)

#endif // TEST_FRAMEWORK_H
