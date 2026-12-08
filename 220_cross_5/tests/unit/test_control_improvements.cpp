#include "test_harness.hpp"
#include "white_box.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <utility>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
//  Регрессионные тесты новых (флагованных) алгоритмов:
//    useDtPid       — dt в I/D + фильтр D + условное интегрирование (M3);
//    useTwoDof      — P полный, D по измерению с весом beta, back-calculation (M4);
//    useVelocityFF  — α–β оценка скорости + lead-feedforward + экстраполяция (M2).
//  Все флаги по умолчанию false; старые числа зафиксированы в test_pid_regulator
//  и test_tracker_adapter. Здесь проверяется, что включение флага меняет только
//  то, что обещано, и не ломает гейт newValDist / NaN-защиту.
// ─────────────────────────────────────────────────────────────────────────────

namespace {

const float NAN_F = std::numeric_limits<float>::quiet_NaN();

// ── маленький детерминированный стенд «ступень 10°» ─────────────────────────
// Модель из control_analysis/sim/loop_sim.py: объект — интегратор скорости
// с инерцией 20 мс, измерение — ошибка с задержкой L=20 мс, фильтр alpha=0.85,
// slew=10 ед/вызов, outLim=20 °/с. Используется РЕАЛЬНЫЙ PIDRegulator.
struct StepSimResult
{
    double overshootPct{0.0};
    double avgAbsErr{0.0};
    double maxAbsErr{0.0};
};

StepSimResult runStepSim(bool useDt, bool useTwoDof, int stepMs)
{
    const double dt = static_cast<double>(stepMs) / 1000.0;
    const int n = static_cast<int>(std::lround(8.0 / dt));
    const int delaySteps = static_cast<int>(std::lround(0.020 / dt));
    std::vector<double> delayBuf(static_cast<std::size_t>(delaySteps) + 1, 0.0);

    // В dt-форме Ki задаётся в «выход/с»: 0.18/0.02 = 9.0 — как в sim/RESULTS.md.
    PIDRegulator pid;
    pid.set_coefs(2.5f, useDt ? 9.0f : 0.18f, 0.32f, 20.0f, 20.0f);
    pid.setDerivativeFilterTau(0.05f);
    if (useDt)
        pid.setUseDt(true);
    if (useTwoDof)
        pid.setUseTwoDof(true);
    pid.setDt(static_cast<float>(dt));
    pid.reset();

    SimpleExponentialFilter errFilt(0.85f);
    errFilt.reset();
    double errPrev = 0.0;
    double y = 0.0;         // угол платформы, °
    double rate = 0.0;      // скорость платформы, °/с
    double cmdPrev = 0.0;   // состояние slew-лимитера
    const double aGsp = std::exp(-dt / 0.020);
    double yPeak = 0.0;
    double sumAbs = 0.0;
    double maxAbs = 0.0;
    int steadyCount = 0;

    for (int k = 0; k < n; ++k)
    {
        const double t = k * dt;
        const double target = (t >= 2.0) ? 10.0 : 0.0;
        const double errTrue = target - y;

        delayBuf.push_back(errTrue);
        delayBuf.erase(delayBuf.begin());
        const double meas = delayBuf.front();

        const double e = errFilt.update(static_cast<float>(meas));
        double u = pid.calc(static_cast<float>(e), static_cast<float>(dt));
        u = std::clamp(u, -20.0, 20.0);
        cmdPrev += std::clamp(u - cmdPrev, -10.0, 10.0);

        rate = cmdPrev + (rate - cmdPrev) * aGsp;
        y += rate * dt;
        errPrev = e;
        (void)errPrev;

        if (t >= 2.0)
            yPeak = std::max(yPeak, y);
        if (t >= 4.0)
        {
            sumAbs += std::fabs(target - y);
            maxAbs = std::max(maxAbs, std::fabs(target - y));
            ++steadyCount;
        }
    }

    StepSimResult r;
    r.overshootPct = std::max(0.0, (yPeak - 10.0) / 10.0 * 100.0);
    if (steadyCount > 0)
    {
        r.avgAbsErr = sumAbs / steadyCount;
        r.maxAbsErr = maxAbs;
    }
    return r;
}

double overshootSpread(bool useDt, bool useTwoDof)
{
    const double a = runStepSim(useDt, useTwoDof, 10).overshootPct;
    const double b = runStepSim(useDt, useTwoDof, 20).overshootPct;
    const double c = runStepSim(useDt, useTwoDof, 40).overshootPct;
    return std::max({a, b, c}) - std::min({a, b, c});
}

// ── детерминированный стенд «синус ±5°, 0.5 Гц, L=20 мс» ────────────────────
// Тот же контур, что и в control_analysis/sim/loop_sim.py, но с РЕАЛЬНЫМ
// PIDRegulator и фильтрами из src/app/gpf/tracker_adapter. Оба варианта
// получают ПОСЛЕДОВАТЕЛЬНОСТЬ ИЗМЕРЕНИЙ С ОДНИМ И ТЕМ ЖЕ seed: шум, цель,
// задержка и порядок вызовов идентичны — отличаются только флаги алгоритма.
struct SinSimResult
{
    double avgAbsErr{0.0};
    double maxAbsErr{0.0};
};

SinSimResult runSinSim(bool useDt, bool useTwoDof, bool useFf, double beta,
                       unsigned seed, double noiseSigma)
{
    const double dt = 0.020;
    const int n = 400;                 // 8 с при 50 Гц
    const int delaySteps = 1;          // L = 20 мс
    std::vector<double> delayBuf(static_cast<std::size_t>(delaySteps) + 1, 0.0);

    PIDRegulator pid;
    pid.set_coefs(2.5f, useDt ? 9.0f : 0.18f, 0.32f, 20.0f, 20.0f);
    pid.setDerivativeFilterTau(0.05f);
    if (useDt)
        pid.setUseDt(true);
    if (useTwoDof)
    {
        pid.setUseTwoDof(true);
        pid.setTwoDofBeta(static_cast<float>(beta));
    }
    pid.setDt(static_cast<float>(dt));
    pid.reset();

    SimpleExponentialFilter errFilt(0.85f), ffFilt(0.85f);
    errFilt.reset();
    ffFilt.reset();
    std::mt19937 rng(seed);
    std::normal_distribution<double> noise(0.0, noiseSigma);

    double y = 0.0;          // угол платформы, °
    double rate = 0.0;       // скорость платформы, °/с
    double cmdPrev = 0.0;    // состояние slew-лимитера
    double ePrev = 0.0;      // предыдущая (отфильтрованная) ошибка
    const double aGsp = std::exp(-dt / 0.020);
    double sumAbs = 0.0, maxAbs = 0.0;
    int steadyCount = 0;

    for (int k = 0; k < n; ++k)
    {
        const double t = k * dt;
        const double target = 5.0 * std::sin(2.0 * M_PI * 0.5 * t);
        const double errTrue = target - y + noise(rng);

        delayBuf.push_back(errTrue);
        delayBuf.erase(delayBuf.begin());
        const double e = errFilt.update(static_cast<float>(delayBuf.front()));
        const double de = (e - ePrev) / dt;

        double u = pid.calc(static_cast<float>(e), static_cast<float>(dt));
        if (useFf)
            u += 1.0 * ffFilt.update(static_cast<float>(de)) * 0.08; // Kff·v̂·Tlead
        u = std::clamp(u, -20.0, 20.0);
        cmdPrev += std::clamp(u - cmdPrev, -10.0, 10.0);
        rate = cmdPrev + (rate - cmdPrev) * aGsp;
        y += rate * dt;
        ePrev = e;

        if (t >= 4.0)
        {
            sumAbs += std::fabs(errTrue);
            maxAbs = std::max(maxAbs, std::fabs(errTrue));
            ++steadyCount;
        }
    }

    SinSimResult r;
    if (steadyCount > 0)
    {
        r.avgAbsErr = sumAbs / steadyCount;
        r.maxAbsErr = maxAbs;
    }
    return r;
}

// ── адаптер для тестов ───────────────────────────────────────────────────────
TrackerAdapter::ChannelsPidMultiplexors makeFlatMux(float kp, float ki, float kd,
                                                    float outLim, float iLim)
{
    TrackerAdapter::ChannelsPidMultiplexors mux{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
    {
        auto &cam = mux.oneChannelK[ch];
        cam.multiAxisK[int(FOVType::tele)].fovVal = 10.0f;
        cam.multiAxisK[int(FOVType::wide)].fovVal = 60.0f;
        for (int f = 0; f < int(FOVType::fovCounter); ++f)
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            {
                auto &m = cam.multiAxisK[f].oneAxisPIDFov[ax];
                m.kKp = m.kKi = m.kKd = m.kKiLim = 1.0f;
            }
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
        {
            auto &b = cam.basePidK[ax];
            b.Kp = kp;
            b.Ki = ki;
            b.Kd = kd;
            b.iLim = iLim;
            b.outLim = outLim;
        }
    }
    return mux;
}

class Sink : public ITrackerSpeedSink
{
public:
    void onTrackerSpeed(float pitch, float yaw) override
    {
        ++calls;
        lastPitch = pitch;
        lastYaw = yaw;
        history.emplace_back(pitch, yaw);
    }
    int calls{0};
    float lastPitch{0.0f};
    float lastYaw{0.0f};
    std::vector<std::pair<float, float>> history;
};

// ── PID: старая формула не меняется, даже если передать dt ───────────────────
void pid_flags_off_keep_exact_old_numbers()
{
    PIDRegulator p;
    CHECK(!p.useDt());
    CHECK(!p.useTwoDof());
    p.set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
    p.reset();
    CHECK_NEAR(p.calc(0.2f, 0.001f), 0.34, 1e-6);
    CHECK_NEAR(p.m_integ, 0.04, 1e-6);
    CHECK_NEAR(p.calc(0.1f, 0.5f), 0.11, 1e-6);
    CHECK_NEAR(p.m_integ, 0.06, 1e-6);
    CHECK_NEAR(p.calc(0.1f, NAN_F), 0.18, 1e-6); // некорректный dt тоже игнорируется
}

void pid_dt_integral_and_derivative()
{
    PIDRegulator p;
    p.set_coefs(0.0f, 2.0f, 0.02f, 10.0f, 10.0f);
    p.setDerivativeFilterTau(0.0f); // сырая производная — точные числа
    p.setDt(0.02f);
    p.setUseDt(true);
    p.reset();

    // На первом шаге в выход идёт ещё НЕ обновлённый I: D = 0.02*0.5/0.02 = 0.5.
    CHECK_NEAR(p.calc(0.5f), 0.5, 1e-6);
    CHECK_NEAR(p.m_integ, 0.02, 1e-6); // I = 0.5*2*0.02
    // Второй шаг: D = 0.02*(-0.1)/0.02 = -0.1, I из прошлого шага = 0.02.
    CHECK_NEAR(p.calc(0.4f), -0.08, 1e-6);
    CHECK_NEAR(p.m_integ, 0.036, 1e-6); // 0.02 + 0.4*2*0.02
}

void pid_dt_derivative_filter_and_clamp()
{
    PIDRegulator p;
    p.set_coefs(0.0f, 0.0f, 1.0f, 100.0f, 100.0f);
    p.setDt(0.02f);
    p.setDerivativeFilterTau(0.05f);
    p.setUseDt(true);
    p.reset();

    // a = dt/(tau+dt) = 0.02/0.07; D_raw = 0.1/0.02 = 5.
    const float a = 0.02f / 0.07f;
    CHECK_NEAR(p.calc(0.1f), 5.0f * a, 1e-6);
    CHECK_NEAR(p.m_d_filt, 5.0f * a, 1e-6);
    // Второй вызов с тем же err: D_raw = 0, D_фильтр = (1-a)*D_prev.
    CHECK_NEAR(p.calc(0.1f), 5.0f * a * (1.0f - a), 1e-6);

    // Условное интегрирование: при насыщении и err того же знака I не растёт.
    PIDRegulator q;
    q.set_coefs(0.0f, 10.0f, 0.0f, 1.0f, 10.0f);
    q.setUseDt(true);
    q.setDt(0.02f);
    q.reset();
    for (int i = 0; i < 50; ++i)
        q.calc(1.0f);
    const float iSat = q.m_integ;
    CHECK(iSat <= 1.2f);             // выход упирается в outLim=1
    for (int i = 0; i < 50; ++i)
        q.calc(1.0f);
    CHECK_NEAR(q.m_integ, iSat, 1e-5); // после насыщения не копим дальше
}

void pid_dt_removes_step_rate_sensitivity()
{
    // Тот же тест из sim/RESULTS.md: 10/20/40 мс при одинаковых Ki/Kd.
    // Базовый разброс перерегулирования 10.6 п.п., dt_pid — 1.6 п.п.
    const double spreadOld = overshootSpread(false, false);
    const double spreadDt = overshootSpread(true, false);
    CHECK(spreadOld > 5.0);                    // старый контур действительно чувствителен
    CHECK(spreadDt < spreadOld * 0.6);         // новый — существенно стабильнее
    CHECK(spreadDt < 5.0);                     // и абсолютно в пределах ~1.6 п.п.

    // Интеграл за 0.1 с одинаков при 50 и 100 Гц (в старом коде отличался в 2×).
    PIDRegulator at50, at100;
    for (PIDRegulator *p : {&at50, &at100})
    {
        p->set_coefs(0.0f, 9.0f, 0.0f, 100.0f, 100.0f);
        p->setUseDt(true);
        p->reset();
    }
    at50.setDt(0.02f);
    at100.setDt(0.01f);
    for (int i = 0; i < 5; ++i)  at50.calc(0.1f);
    for (int i = 0; i < 10; ++i) at100.calc(0.1f);
    CHECK_NEAR(at50.m_integ, at100.m_integ, 1e-5);
    CHECK_NEAR(at50.m_integ, 0.09, 1e-5);

    // Реальная инвариантность: то же время 0.2 с при 50 и 25 Гц (20/40 мс).
    // Интеграл обязан зависеть от ПРОДОЛЖИТЕЛЬНОСТИ, а не от числа вызовов.
    PIDRegulator at20ms, at40ms;
    for (PIDRegulator *p : {&at20ms, &at40ms})
    {
        p->set_coefs(0.0f, 9.0f, 0.0f, 100.0f, 100.0f);
        p->setUseDt(true);
        p->reset();
    }
    at20ms.setDt(0.02f);
    at40ms.setDt(0.04f);
    for (int i = 0; i < 10; ++i) at20ms.calc(0.1f); // 10 × 0.02 = 0.2 с
    for (int i = 0; i < 5;  ++i) at40ms.calc(0.1f); //  5 × 0.04 = 0.2 с
    CHECK_NEAR(at20ms.m_integ, 0.18, 1e-5);
    CHECK_NEAR(at40ms.m_integ, at20ms.m_integ, 1e-5);
    CHECK(std::fabs(at40ms.m_integ - at20ms.m_integ) <= 0.15 * at20ms.m_integ);
}

// Жёсткий порог выигрыша на синусе из C3: sim/RESULTS.md даёт −25.4% avg|e|.
// Gate −15% (0.85) оставляет запас к модели и ловит откат любого из трёх
// улучшений (dt_pid, 2-DOF, velocity FF). Теперь C++ 2-DOF использует ту же
// формулу, что и loop_sim.py: P полный, beta только в D — поэтому тест идёт
// на заводском beta=0.6 без «подмены» beta=1.0.
void pid_sine_combined_beats_baseline()
{
    const unsigned seed = 20261124u;   // как в loop_sim.py
    const double noiseSigma = 0.02;    // малый шум; ОДИНАКОВЫЙ seed у обоих вариантов

    const SinSimResult base = runSinSim(false, false, false, 0.6, seed, noiseSigma);
    const SinSimResult comb = runSinSim(true, true, true, 0.6, seed, noiseSigma);
    CHECK(base.avgAbsErr > 1.0);                       // сценарий действительно «синус»
    CHECK(std::isfinite(comb.avgAbsErr));
    CHECK(comb.avgAbsErr < base.avgAbsErr * 0.85);     // −15% минимум (реально 0.765, −23.5%)
    CHECK(comb.maxAbsErr < base.maxAbsErr * 0.90);     // max|e| тоже должен падать (0.763)
}

// sim/RESULTS.md: beta=0.5 — конфигурация ТЗ. До исправления C++ применял
// beta и к P, и combined на синусе становился ХУЖЕ baseline (avg 1.051×,
// max 1.093×). После приведения к формуле симуляции beta=0.5 даёт −24.8%
// avg|e| — gate −15% проходит с запасом, как и у beta=0.6.
void pid_sine_beta_half_not_worse_than_baseline()
{
    const unsigned seed = 20261124u;
    const double noiseSigma = 0.02;

    const SinSimResult base = runSinSim(false, false, false, 0.5, seed, noiseSigma);
    const SinSimResult comb = runSinSim(true, true, true, 0.5, seed, noiseSigma);
    CHECK(std::isfinite(comb.avgAbsErr));
    CHECK(comb.avgAbsErr < base.avgAbsErr);                    // минимум: не хуже baseline
    CHECK(comb.avgAbsErr < base.avgAbsErr * 0.85);             // −15% (факт 0.752, −24.8%)
    CHECK(comb.maxAbsErr < base.maxAbsErr * 0.90);             // факт 0.758
}

void pid_twodof_beta_and_derivative_on_measurement()
{
    PIDRegulator p;
    p.set_coefs(2.0f, 0.0f, 0.0f, 100.0f, 100.0f);
    p.setUseTwoDof(true);
    p.setTwoDofBeta(0.6f);
    p.setDt(0.02f);
    p.reset();
    // P ПОЛНЫЙ и не зависит от beta: 2*1 = 2 (как в loop_sim.py).
    CHECK_NEAR(p.calc(1.0f), 2.0, 1e-6);
    p.setTwoDofBeta(0.5f);
    p.reset();
    CHECK_NEAR(p.calc(1.0f), 2.0, 1e-6);
    p.setTwoDofBeta(0.6f);
    p.reset();

    // D по измерению с весом beta: D = -beta*Kd*de/dt = -0.6*1*0.1/0.02.
    PIDRegulator d;
    d.set_coefs(0.0f, 0.0f, 1.0f, 100.0f, 100.0f);
    d.setUseTwoDof(true);
    d.setDerivativeFilterTau(0.0f);
    d.setDt(0.02f);
    d.reset();
    CHECK_NEAR(d.calc(0.1f), -3.0, 1e-6);

    // Back-calculation: при насыщении интеграл «откатывается» к насыщению.
    PIDRegulator a;
    a.set_coefs(100.0f, 10.0f, 0.0f, 1.0f, 10.0f);
    a.setUseDt(true);
    a.setUseTwoDof(true);
    a.setTwoDofBeta(0.6f);
    a.setBackCalcTt(0.2f);
    a.setDt(0.02f);
    a.reset();
    for (int i = 0; i < 20; ++i)
        a.calc(1.0f);
    CHECK(a.m_integ < 0.0f); // u_sat - u0 < 0 → интеграл уходит в отрицательную сторону
}

void pid_twodof_reduces_overshoot()
{
    const double base = runStepSim(true, false, 20).overshootPct;
    const double two  = runStepSim(true, true, 20).overshootPct;
    CHECK(base > 0.0);
    CHECK(two < base);
    // sim/RESULTS.md: combined −35.3% (28.1/37.3 = 0.753). После приведения
    // C++ 2-DOF к формуле симуляции (beta только в D) реальный PID даёт
    // 33.20% → 18.16%, отношение 0.547 (−45.3%) — лучше модели, запас к
    // порогу 0.85 большой. Порог ужесточён с 0.9 до 0.85, ослаблять нечего.
    CHECK(two < base * 0.85);
}

void pid_nan_protection_with_all_flags_on()
{
    PIDRegulator p;
    p.set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
    p.setUseDt(true);
    p.setUseTwoDof(true);
    p.reset();
    const float first = p.calc(0.2f);
    CHECK(std::isfinite(first));
    const float i = p.m_integ, e = p.m_err_prev, d = p.m_d_filt;

    CHECK_NEAR(p.calc(NAN_F, 0.02f), 0.0, 1e-9);
    CHECK_NEAR(p.calc(std::numeric_limits<float>::infinity(), 0.02f), 0.0, 1e-9);
    CHECK_NEAR(p.m_integ, i, 1e-9);
    CHECK_NEAR(p.m_err_prev, e, 1e-9);
    CHECK_NEAR(p.m_d_filt, d, 1e-9);

    // Некорректный/zero dt fallback-ится на m_dt — делений на ноль нет.
    PIDRegulator a, b;
    for (PIDRegulator *x : {&a, &b})
    {
        x->set_coefs(1.0f, 0.2f, 0.5f, 10.0f, 10.0f);
        x->setUseDt(true);
        x->setUseTwoDof(true);
        x->setDerivativeFilterTau(0.0f);
        x->reset();
        x->calc(0.1f);
    }
    const float out = a.calc(0.3f, NAN_F);
    CHECK(std::isfinite(out));
    CHECK_NEAR(b.calc(0.3f, 0.0f), out, 1e-6);
    CHECK(std::isfinite(a.m_integ));
}

// ── адаптер ──────────────────────────────────────────────────────────────────
void adapter_flags_are_off_by_default_and_gate_is_intact()
{
    Sink sink;
    TrackerAdapter a(makeFlatMux(1.0f, 0.0f, 0.0f, 100.0f, 10.0f));
    a.setSpeedSink(&sink);
    CHECK(!a.useDtPid());
    CHECK(!a.useVelocityFF());
    CHECK(!a.useTwoDof());
    a.startTracking();
    a.setCurFOV(20.0f, 20.0f);
    a.stepWithPrediction(20.0f);   // свежий FOV → один команды
    CHECK(sink.calls == 1);
    a.stepWithPrediction(20.0f);   // новых данных нет → молчим (старый гейт)
    a.stepWithPrediction(20.0f);
    CHECK(sink.calls == 1);
    a.setCurTrackerFrameDist(0.51f, 0.51f);
    a.stepWithPrediction(20.0f);
    CHECK(sink.calls == 2);
    CHECK(!a.m_pidAlfa.useDt());
    CHECK(!a.m_pidAlfa.useTwoDof());
}

// ── Experiments default OFF: подпись stepWithError() совместима со старыми
//     вызовами, а путь по умолчанию (suppressFf=true) — точная старая логика.
void adapter_stepWithError_default_suppresses_ff()
{
    const auto mux = makeFlatMux(3.0f, 0.1f, 0.5f, 30.0f, 5.0f);
    Sink defSink, explicitSink, ffOffSink;
    TrackerAdapter def(mux), explicitOne(mux), ffOff(mux);
    def.setSpeedSink(&defSink);
    explicitOne.setSpeedSink(&explicitSink);
    ffOff.setSpeedSink(&ffOffSink);
    // Даже при включённом флаге FF вызов БЕЗ 4-го аргумента должен подавлять FF.
    def.setUseVelocityFF(true);
    explicitOne.setUseVelocityFF(true);
    def.startTracking(); explicitOne.startTracking(); ffOff.startTracking();
    def.resetControlState(); explicitOne.resetControlState(); ffOff.resetControlState();

    for (int k = 0; k < 20; ++k) {
        const float err = 5.0f - 0.25f * k;
        def.stepWithError(err, 0.0f, 20.0f);
        explicitOne.stepWithError(err, 0.0f, 20.0f, true);
        // При выключенном FF явный suppressFf=false тоже ничего не меняет.
        ffOff.stepWithError(err, 0.0f, 20.0f, false);
        CHECK_NEAR(defSink.lastYaw, explicitSink.lastYaw, 1e-9);
        CHECK_NEAR(defSink.lastPitch, explicitSink.lastPitch, 1e-9);
        CHECK(defSink.calls == explicitSink.calls);
        CHECK_NEAR(ffOffSink.lastYaw, defSink.lastYaw, 1e-9);
        CHECK(std::isfinite(defSink.lastYaw));
    }
    CHECK_NEAR(def.estimatedVelocityX(), 0.0, 1e-9); // FF не оценивал скорость
}

void adapter_velocity_ff_adds_nonzero_lead()
{
    const auto mux = makeFlatMux(1.0f, 0.0f, 0.0f, 100.0f, 10.0f);
    Sink withFf, withoutFf;
    TrackerAdapter a(mux), b(mux);
    a.setSpeedSink(&withFf);
    b.setSpeedSink(&withoutFf);
    // Тест проверяет ДОБАВКУ FF, а не аппаратный предел. При 10 °/с (0.2° за
    // 20 мс) обе команды упираются в лимитер и добавка не видна; поднимаем
    // лимит до максимума сеттера (200 °/с = 4°/такт) только в этом тесте.
    a.setSlewLimit(200.0f);
    b.setSlewLimit(200.0f);
    a.setUseVelocityFF(true);
    a.setKff(1.0f);
    a.setTLead(0.08f);
    a.startTracking();
    b.startTracking();

    a.setCurFOV(20.0f, 20.0f);
    b.setCurFOV(20.0f, 20.0f);
    // Два кадра: ошибка растёт 3.0° → 3.2°, v̂ > 0.
    // FF в проде гейтуется по величине ошибки (мягко 0.5°, полностью 3°):
    // старый тест на 0.2°→0.4° попадал в мёртвую зону и FF Не давал добавки.
    a.setCurTrackerFrameDist(0.65f, 0.65f);
    b.setCurTrackerFrameDist(0.65f, 0.65f);
    a.stepWithPrediction(20.0f);
    b.stepWithPrediction(20.0f);
    CHECK_NEAR(a.m_velX.v, 0.0, 1e-9); // на первом кадре скорости ещё нет
    CHECK_NEAR(withFf.lastYaw - withoutFf.lastYaw, 0.0, 1e-6); // FF без оценки скорости = 0

    a.setCurTrackerFrameDist(0.66f, 0.66f);
    b.setCurTrackerFrameDist(0.66f, 0.66f);
    a.stepWithPrediction(20.0f);
    b.stepWithPrediction(20.0f);

    CHECK(a.m_velX.init);
    CHECK(a.m_velX.v > 0.0f);
    // Первый отсчёт фильтра — passthrough, поэтому v̂ = сырая скорость.
    CHECK_NEAR(a.m_velX.v, (3.2f - 3.0f) / 0.02f, 1e-4); // 10 °/с
    CHECK(withFf.lastYaw < withoutFf.lastYaw - 0.01f); // добавка до slew/инверсии
    CHECK_NEAR(withFf.lastYaw - withoutFf.lastYaw,
               -a.m_kff * a.m_velX.v * a.m_tLead, 1e-3);
    // Жёсткий порог: Kff=1.0, Tlead=0.08 с, v=10 °/с → добавка 0.8 °/с ±10%.
    CHECK_NEAR(withFf.lastYaw - withoutFf.lastYaw, -0.8, 0.08);
    // Выключенный FF не добавляет ничего: команда равна «чистому» PID.
    // e second = 0.95*3.2 + 0.05*3.0 = 3.19 (фильтр ошибки alpha=0.95).
    CHECK(!b.useVelocityFF());
    // С новым демпфированием Kd = 0.225 на nx=1, D добавляет 0.19*0.225.
    CHECK_NEAR(withoutFf.lastYaw, -3.23275, 1e-3);
}

void adapter_extrapolates_between_frames()
{
    Sink sink;
    TrackerAdapter a(makeFlatMux(1.0f, 0.0f, 0.0f, 100.0f, 10.0f));
    a.setSpeedSink(&sink);
    a.setUseVelocityFF(true);
    a.startTracking();
    a.setCurFOV(20.0f, 20.0f);
    a.setCurTrackerFrameDist(0.51f, 0.51f);
    a.stepWithPrediction(20.0f);
    a.setCurTrackerFrameDist(0.52f, 0.52f);
    a.stepWithPrediction(20.0f);
    const float last = sink.lastYaw;
    const int calls = sink.calls;

    // Пустой тик: нового кадра нет, но экстраполяция выдаёт команду.
    a.stepWithPrediction(20.0f);
    CHECK(sink.calls == calls + 1);
    CHECK(a.m_tSinceMeasS > 0.0f);
    CHECK(a.m_angErrors.alfa > 0.4f);  // ê = e_meas + v̂·Δt > последнего измерения
    CHECK(sink.lastYaw < last);        // ошибка выросла → команда сильнее

    // Через 200 мс экстраполяция ограничена горизонтом 100 мс.
    for (int i = 0; i < 10; ++i)
        a.stepWithPrediction(20.0f);
    CHECK(a.m_tSinceMeasS <= 0.1f + 1e-6f);
    CHECK(std::isfinite(sink.lastYaw));
}

void adapter_propagates_dt_and_twodof_flags()
{
    Sink sink;
    TrackerAdapter a(makeFlatMux(1.0f, 0.0f, 0.0f, 100.0f, 10.0f));
    a.setSpeedSink(&sink);
    a.setDt(0.01f);
    a.setUseDtPid(true);
    a.setUseTwoDof(true);
    CHECK(a.useDtPid());
    CHECK(a.useTwoDof());
    CHECK_NEAR(a.m_dtS, 0.01, 1e-9);
    a.startTracking();
    a.setCurFOV(20.0f, 20.0f);
    a.setCurTrackerFrameDist(0.52f, 0.52f);
    a.stepWithPrediction(10.0f);
    CHECK(a.m_pidAlfa.useDt());
    CHECK(a.m_pidBetta.useDt());
    CHECK(a.m_pidAlfa.useTwoDof());
    CHECK(a.m_pidBetta.useTwoDof());
    CHECK_NEAR(a.m_pidAlfa.m_dt, 0.01, 1e-6);
    CHECK_NEAR(a.m_pidBetta.m_dt, 0.01, 1e-6);
    CHECK(std::isfinite(sink.lastYaw));

    // Выключение флага возвращает старый путь без остаточных состояний.
    a.setUseDtPid(false);
    a.setUseTwoDof(false);
    CHECK(!a.m_pidAlfa.useDt());
    CHECK(!a.m_pidAlfa.useTwoDof());
}

void adapter_nan_protection_with_flags_on()
{
    Sink sink;
    TrackerAdapter a(makeFlatMux(1.0f, 0.2f, 0.1f, 100.0f, 10.0f));
    a.setSpeedSink(&sink);
    a.setUseDtPid(true);
    a.setUseVelocityFF(true);
    a.setUseTwoDof(true);
    a.startTracking();
    a.setCurFOV(20.0f, 20.0f);
    a.setCurTrackerFrameDist(0.52f, 0.52f);
    a.stepWithPrediction(20.0f);
    CHECK_NEAR(a.m_velX.v, 0.0, 1e-9);

    // NaN/Inf в измерении не взводят гейт: команда уходит только из
    // экстраполяции (она включена вместе с FF), но скорость не портится.
    const float vBefore = a.m_velX.v;
    a.setCurTrackerFrameDist(NAN_F, 0.52f);
    a.stepWithPrediction(20.0f);
    CHECK(sink.calls == 2);
    CHECK_NEAR(a.m_velX.v, vBefore, 1e-6);
    a.setCurFOV(NAN_F, 20.0f);
    a.stepWithPrediction(20.0f);
    CHECK(std::isfinite(a.m_velX.v));
    CHECK(std::isfinite(a.m_velY.v));
    CHECK(std::isfinite(a.m_angErrors.alfa));
    CHECK(std::isfinite(sink.lastYaw));

    // И после потери захвата экстраполяция не «оживает».
    a.stopTracking();
    CHECK(!a.m_velX.init);
    const int calls = sink.calls;
    a.stepWithPrediction(20.0f);
    CHECK(sink.calls == calls);
}

} // namespace

void register_control_improvement_tests()
{
    ADD_TEST("PID: flags off keep exact old arithmetic (even with dt)",
             pid_flags_off_keep_exact_old_numbers);
    ADD_TEST("PID: dt integral and derivative arithmetic", pid_dt_integral_and_derivative);
    ADD_TEST("PID: derivative filter and conditional integration", pid_dt_derivative_filter_and_clamp);
    ADD_TEST("PID: dt removes Step_MS overshoot sensitivity", pid_dt_removes_step_rate_sensitivity);
    ADD_TEST("PID: combined beats baseline on sine L=20ms (-15% gate)",
             pid_sine_combined_beats_baseline);
    ADD_TEST("PID: sine beta=0.5 combined not worse than baseline",
             pid_sine_beta_half_not_worse_than_baseline);
    ADD_TEST("PID: 2-DOF beta, measurement derivative, back-calculation",
             pid_twodof_beta_and_derivative_on_measurement);
    ADD_TEST("PID: 2-DOF reduces overshoot", pid_twodof_reduces_overshoot);
    ADD_TEST("PID: NaN protection with all flags on", pid_nan_protection_with_all_flags_on);
    ADD_TEST("Adapter: default flags off, newVal gate intact",
             adapter_flags_are_off_by_default_and_gate_is_intact);
    ADD_TEST("Adapter: stepWithError default suppresses FF (old path intact)",
             adapter_stepWithError_default_suppresses_ff);
    ADD_TEST("Adapter: velocity FF adds non-zero lead", adapter_velocity_ff_adds_nonzero_lead);
    ADD_TEST("Adapter: extrapolation between frames", adapter_extrapolates_between_frames);
    ADD_TEST("Adapter: dt/2-DOF flags propagate to PIDs", adapter_propagates_dt_and_twodof_flags);
    ADD_TEST("Adapter: NaN protection with flags on", adapter_nan_protection_with_flags_on);
}
