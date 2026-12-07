// Минимальный харнесс без QtTest: считает проверки и печатает понятные диагнозы.
// Бинарник кросс-собирается и запускается под qemu-user через qemu/run_user.sh.
#ifndef GOEN220_INTEGRATION_TEST_HARNESS_HPP
#define GOEN220_INTEGRATION_TEST_HARNESS_HPP

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace itest {

struct Counters {
    int checks = 0;
    int failed = 0;
};

Counters &counters();
void beginCase(const char *name);
void endCase();

template <typename T>
void checkValue(bool ok, const std::string &expr, const T &got, const std::string &expected,
                const char *file, int line)
{
    ++counters().checks;
    if (!ok) {
        ++counters().failed;
        std::cerr << "  FAIL " << file << ':' << line << ": " << expr
                  << " -> got [" << got << "], expected [" << expected << "]\n";
    }
}

inline void checkBool(bool ok, const char *expr, const char *file, int line)
{
    ++counters().checks;
    if (!ok) {
        ++counters().failed;
        std::cerr << "  FAIL " << file << ':' << line << ": " << expr << " is false\n";
    }
}

} // namespace itest

#define ICHECK(expr) ::itest::checkBool(static_cast<bool>(expr), #expr, __FILE__, __LINE__)

// ВАЖНО: `got` вычисляется РОВНО ОДИН раз — в выражениях вроде
// ICHECK_EQ(parser.proc_checkCmd(packet), 0) повторный вызов привёл бы к
// двойной отправке сигнала и двойному мутированию состояния.
#define ICHECK_EQ(got, expected) do { \
    const auto g_ = (got); \
    ::itest::checkValue(static_cast<bool>(g_ == (expected)), #got " == " #expected, g_, \
                        [](const auto &v) { return std::to_string(v); }(expected), \
                        __FILE__, __LINE__); \
} while (0)

#define ICHECK_STR(got, expected) do { \
    auto &&g_ = (got); \
    ::itest::checkValue(static_cast<bool>(g_ == (expected)), #got " == " #expected, g_, \
                        std::string(expected), __FILE__, __LINE__); \
} while (0)

#define ICHECK_NEAR(got, expected, eps) do { \
    const auto g_ = (got); \
    ::itest::checkValue(std::abs(double(g_) - double(expected)) <= double(eps), \
                        #got " ~= " #expected, g_, \
                        std::string("~ ") + std::to_string(double(expected)) + \
                            " +/- " + std::to_string(double(eps)), \
                        __FILE__, __LINE__); \
} while (0)

#endif // GOEN220_INTEGRATION_TEST_HARNESS_HPP
