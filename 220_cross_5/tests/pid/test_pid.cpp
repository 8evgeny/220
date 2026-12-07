// ═══════════════════════════════════════════════════════════════════════════
//  Тесты модуля gpf/Pid (старый трекерный ПИД-регулятор).
//
//  Покрываемое:
//   1. P-составляющая и дефолтные коэффициенты конструктора
//   2. I-составляющая: накопление ошибки за шаг (без dt)
//   3. Анти-windup интеграла: clamp ±50 (внутренний предел)
//   4. Ограничение выхода: дефолт ±10 °/с, setOutputLimit
//   5. D-составляющая: производная ошибки, первый шаг от 0
//   6. Комбинированный P+I+D
//   7. Знаки: отрицательная ошибка
//   8. setKp/setKi/setKd в рантайме
//
//  Нюанс реализации (фиксируется тестами): интеграл — сумма ошибок без
//  нормировки на dt; windup-предел интеграла (±50) отделён от limits выхода.
// ═══════════════════════════════════════════════════════════════════════════

#include "Pid.h"
#include "../test_framework.h"

// ─── 1. P-составляющая, дефолты ─────────────────────────────────────────────
static void test_p_only()
{
    Pid p(2.0f, 0.0f, 0.0f);
    CHECK_NEAR(p.getPidOutput(1.0f),   2.0, 1e-6);
    CHECK_NEAR(p.getPidOutput(3.0f),   6.0, 1e-6);
    CHECK_NEAR(p.getPidOutput(-1.5f), -3.0, 1e-6);

    // Дефолтный конструктор: Kp=0.01
    Pid d;
    CHECK_NEAR(d.getPidOutput(100.0f), 1.0, 1e-6);
}

// ─── 2. Интеграл: накопление без dt ─────────────────────────────────────────
static void test_integral_accumulation()
{
    Pid p(0.0f, 1.0f, 0.0f);
    CHECK_NEAR(p.getPidOutput(1.0f), 1.0, 1e-6);   // integ=1
    CHECK_NEAR(p.getPidOutput(1.0f), 2.0, 1e-6);   // integ=2
    CHECK_NEAR(p.getPidOutput(1.0f), 3.0, 1e-6);   // integ=3
    CHECK_NEAR(p.getPidOutput(-3.0f), 0.0, 1e-6);  // integ=0
}

// ─── 3. Анти-windup интеграла ±50 ──────────────────────────────────────────
static void test_integral_windup()
{
    // limit завышен, чтобы увидеть именно предел интеграла, а не выхода
    Pid p(0.0f, 1.0f, 0.0f);
    p.setOutputLimit(1000.0f);
    for (int i = 0; i < 100; ++i)
        p.getPidOutput(1.0f);                      // интеграл упирается в 50
    CHECK_NEAR(p.getPidOutput(0.0f), 50.0, 1e-4);  // не растёт дальше 50

    for (int i = 0; i < 100; ++i)
        p.getPidOutput(-1.0f);
    CHECK_NEAR(p.getPidOutput(0.0f), -50.0, 1e-4); // и в −50
}

// ─── 4. Ограничение выхода ──────────────────────────────────────────────────
static void test_output_limit()
{
    Pid def(100.0f, 0.0f, 0.0f);                   // дефолт m_limit = 10
    CHECK_NEAR(def.getPidOutput(1.0f),   10.0, 1e-6);
    CHECK_NEAR(def.getPidOutput(-1.0f), -10.0, 1e-6);

    Pid lim(2.0f, 0.0f, 0.0f);
    lim.setOutputLimit(5.0f);
    CHECK_NEAR(lim.getPidOutput(100.0f),  5.0, 1e-6);
    CHECK_NEAR(lim.getPidOutput(-100.0f), -5.0, 1e-6);
    CHECK_NEAR(lim.getPidOutput(1.0f),    2.0, 1e-6);   // в пределах — без clamp
}

// ─── 5. D-составляющая ──────────────────────────────────────────────────────
static void test_derivative()
{
    Pid p(0.0f, 0.0f, 1.0f);
    CHECK_NEAR(p.getPidOutput(5.0f),  5.0, 1e-6);   // prev=0 → d=5
    CHECK_NEAR(p.getPidOutput(2.0f), -3.0, 1e-6);   // 2−5
    CHECK_NEAR(p.getPidOutput(2.0f),  0.0, 1e-6);   // константа → d=0
    CHECK_NEAR(p.getPidOutput(6.0f),  4.0, 1e-6);
}

// ─── 6. Комбинированный P+I+D ───────────────────────────────────────────────
static void test_combined()
{
    Pid p(1.0f, 1.0f, 1.0f);
    p.setOutputLimit(1000.0f);
    // шаг 1: P=1*2=2, integ=2 → I=2, D=1*(2−0)=2 → 6
    CHECK_NEAR(p.getPidOutput(2.0f), 6.0, 1e-6);
    // шаг 2: err=2 → P=2, integ=4 → I=4, D=0 → 6
    CHECK_NEAR(p.getPidOutput(2.0f), 6.0, 1e-6);
    // шаг 3: err=1 → P=1, integ=5 → I=5, D=1*(1−2)=−1 → 5
    CHECK_NEAR(p.getPidOutput(1.0f), 5.0, 1e-6);
}

// ─── 7. Симметрия знака ─────────────────────────────────────────────────────
static void test_sign_symmetry()
{
    // Поведение на +e и −e зеркально при идентичной истории
    Pid a(1.0f, 0.5f, 0.25f), b(1.0f, 0.5f, 0.25f);
    a.setOutputLimit(1000.0f);
    b.setOutputLimit(1000.0f);
    CHECK_NEAR(a.getPidOutput(3.0f), -b.getPidOutput(-3.0f), 1e-6);
    CHECK_NEAR(a.getPidOutput(1.0f), -b.getPidOutput(-1.0f), 1e-6);
}

// ─── 8. Смена коэффициентов в рантайме ──────────────────────────────────────
static void test_runtime_koefs()
{
    Pid p(1.0f, 0.0f, 0.0f);
    CHECK_NEAR(p.getPidOutput(2.0f), 2.0, 1e-6);
    p.setKp(3.0f);
    CHECK_NEAR(p.getPidOutput(2.0f), 6.0, 1e-6);
    p.setKi(1.0f);                                 // интеграл уже накоплен (err 2+2=4)
    p.setOutputLimit(1000.0f);
    CHECK_NEAR(p.getPidOutput(0.0f), 4.0, 1e-6);   // P=0, I=1*4, D=0
}

int main()
{
    std::puts("═══ Pid: unit tests ═══");
    RUN(test_p_only);
    RUN(test_integral_accumulation);
    RUN(test_integral_windup);
    RUN(test_output_limit);
    RUN(test_derivative);
    RUN(test_combined);
    RUN(test_sign_symmetry);
    RUN(test_runtime_koefs);
    REPORT_AND_RETURN();
}
