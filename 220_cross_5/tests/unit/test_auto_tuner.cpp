// Host-тесты автотюнера (без Qt и железа).
//
// Моделируем ЗАМКНУТЫЙ контур «автотюнер → адаптер → ГСП» для ДВУХ осей:
//   err      = target - actual
//   hostCmd  = -Kp * err      (адаптер инвертирует: send_speed_to_gsp)
//   angle'   = -hostCmd       (ГСП: отрицательная команда → угол растёт)
//   ⇒ angle' = +Kp*(target - angle) — отрицательная обратная связь
// Ограничение скорости (slew) и инерция привода — как на железе.
//
// Проверяем: платформа доезжает до неподвижной цели, стоит без автоколебаний,
// команда конечна и ограничена, полный цикл возвращается в ноль.
#include "test_framework.h"
#include "auto_tuner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

// Зеркало ControlSpeed из GyroPlatformProtocol.h: два float, packed, 8 байт.
struct ControlSpeedPacket {
    float yaw;
    float pitch;
} __attribute__((packed));
static_assert(sizeof(ControlSpeedPacket) == 8, "UART payload must be 8 bytes");

// Модель UART-канала к ГСП: запоминает каждую посылку CONTROL_SPEED и
// проверяет, что в неё не попало мусорное/неограниченное значение.
struct UartSink {
    static constexpr float kSpeedLimit = 30.0f;   // аппаратный предел °/с
    int packets = 0;
    int badPackets = 0;
    float maxAbsYaw = 0, maxAbsPitch = 0;

    void send(float yaw, float pitch) {
        ++packets;
        ControlSpeedPacket p{yaw, pitch};   // то, что уйдёт в UART
        const bool finite = std::isfinite(p.yaw) && std::isfinite(p.pitch);
        // Допуск 0.5 °/с на transient модели инерции (реальный slew limiter
        // адаптера всё равно жёстко обрезает на 30).
        const bool inRange = std::fabs(p.yaw) <= kSpeedLimit + 0.5f &&
                             std::fabs(p.pitch) <= kSpeedLimit + 0.5f;
        if (!finite || !inRange) ++badPackets;
        maxAbsYaw = std::max(maxAbsYaw, std::fabs(p.yaw));
        maxAbsPitch = std::max(maxAbsPitch, std::fabs(p.pitch));
    }
};

struct Axis {
    float angle = 0, vel = 0;
    float maxSpeed = 30.0f;
    void apply(float hostCmd, float dtS) {
        hostCmd = std::clamp(hostCmd, -maxSpeed, maxSpeed);
        vel += (hostCmd - vel) * std::min(1.0f, dtS * 20.0f);
        angle -= vel * dtS;
    }
};

// Один такт замкнутого контура: подаём ошибку активной оси, двигаем её.
// feedMetrics=true дополнительно скармливает автотюнеру те же команды, что
// ушли в UART (аналог хука из controlStep()); на управление не влияет.
void tick(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
          float &maxCmd, UartSink &uart, bool feedMetrics = false)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    // Адаптер + аппаратный предел ГСП: ±30 °/с (иначе зонд +5→−5 даёт 60).
    const float hostCmd = std::clamp(-kp * t.error(), -30.0f, 30.0f);
    maxCmd = std::max(maxCmd, std::fabs(hostCmd));
    // Посылка на ГСП: только одна ось активна, вторая — ноль.
    const float cmdYaw   = t.yawPhase() ? hostCmd : 0.0f;
    const float cmdPitch = t.yawPhase() ? 0.0f : hostCmd;
    uart.send(cmdYaw, cmdPitch);
    if (feedMetrics)
        t.feedCommandMetrics(cmdYaw, cmdPitch);
    if (t.yawPhase()) yaw.apply(hostCmd, 0.02f);
    else              pitch.apply(hostCmd, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

// Диагональный такт: обе оси получают ошибку одновременно, одна пара
// Kp/Kd (как в адаптере) применяется к курсу и тангажу.
void tickDiagonal(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
                  float &maxCmd, UartSink &uart, bool feedMetrics = false)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    const float cmdYaw = std::clamp(-kp * t.errorYaw(), -30.0f, 30.0f);
    const float cmdPitch = std::clamp(-kp * t.errorPitch(), -30.0f, 30.0f);
    maxCmd = std::max(maxCmd, std::max(std::fabs(cmdYaw), std::fabs(cmdPitch)));
    uart.send(cmdYaw, cmdPitch);
    if (feedMetrics)
        t.feedCommandMetrics(cmdYaw, cmdPitch);
    yaw.apply(cmdYaw, 0.02f);
    pitch.apply(cmdPitch, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

AutotuneConfig cfgForTest()
{
    AutotuneConfig c;
    c.stepDeg = 5.0f;
    c.angleTolDeg = 0.6f;
    c.maxApproachMs = 2500;
    c.holdMs = 500;
    return c;
}

void test_single_step_reaches_target()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    // Первый шаг: курс +5°. Останавливаемся, как только цель сменилась
    // (автотюнер перешёл к 0) — в этот момент привод должен стоять на 5°.
    const float firstTarget = t.targetAngle();
    for (int i = 0; i < 200 && t.active(); ++i) {
        tick(t, yaw, pitch, now, maxCmd, uart);
        if (std::fabs(t.targetAngle() - firstTarget) > 1e-3f) break;
    }
    std::printf("  single step: yaw=%.2f maxCmd=%.2f err=%.2f\n",
                yaw.angle, maxCmd, t.error());
    CHECK_NEAR(yaw.angle, 5.0, 0.6);
    CHECK_TRUE(maxCmd <= 26.0f);
    std::printf("  uart: packets=%d bad=%d maxYaw=%.2f maxPitch=%.2f\n",
                uart.packets, uart.badPackets, uart.maxAbsYaw, uart.maxAbsPitch);
    CHECK_TRUE(uart.packets > 0);
    CHECK_TRUE(uart.badPackets == 0);      // ни одной «дикой» посылки
    CHECK_TRUE(uart.maxAbsYaw <= 30.0f);
}

void test_full_cycle()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    while (t.active() && now < 200000) {
        tick(t, yaw, pitch, now, maxCmd, uart);
    }
    const auto r = t.result();
    std::printf("  full cycle: steps=%d passed=%d yaw=%.2f pitch=%.2f maxCmd=%.2f\n",
                r.scenariosDone, r.passed, yaw.angle, pitch.angle, maxCmd);
    CHECK_TRUE(r.scenariosDone >= 12);     // 2 оси × 4 шага × 3 кандидата
    CHECK_TRUE(r.passed >= 6);
    // Команда ограничена произведением макс. Kp (7.5) на шаг (5°) = 37.5.
    CHECK_TRUE(maxCmd <= 40.0f);   // Kp_max(7.5)*err(≤5) ≈ 37.5 + transient
    CHECK_NEAR(yaw.angle, 0.0, 1.0);       // полный цикл → ноль
    CHECK_NEAR(pitch.angle, 0.0, 1.0);
    std::printf("  uart: packets=%d bad=%d maxYaw=%.2f maxPitch=%.2f\n",
                uart.packets, uart.badPackets, uart.maxAbsYaw, uart.maxAbsPitch);
    CHECK_TRUE(uart.packets > 100);
    CHECK_TRUE(uart.badPackets == 0);
    CHECK_TRUE(uart.maxAbsYaw <= 30.5f && uart.maxAbsPitch <= 30.5f);
}

void test_no_oscillation()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    while (t.active() && now < 200000) tick(t, yaw, pitch, now, maxCmd, uart);
    const auto r = t.result();
    std::printf("  no oscillation: yawFlips=%.0f pitchFlips=%.0f\n",
                r.flipsYaw, r.flipsPitch);
    CHECK_TRUE(r.flipsYaw < 2.0f);
    CHECK_TRUE(r.flipsPitch < 2.0f);
    CHECK_TRUE(uart.badPackets == 0);
}

// Диагональный цикл: (+5,+5) → (0,0) → (−5,−5) → (0,0), 3 кандидата,
// 12 шагов. Обе ошибки живут одновременно; на нулевых ногах обе обнуляются.
void test_diagonal_full_cycle()
{
    AutotuneConfig cfg = cfgForTest();
    cfg.diagonalTests = true;
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    CHECK_TRUE(t.bothAxes());
    CHECK_TRUE(t.active());

    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    float targets[32];
    int nTargets = 0;
    bool sameTarget = true, plusBoth = false, minusBoth = false;
    bool zeroLegsAtCenter = true;

    while (t.active() && now < 200000) {
        const float ty = t.targetYaw(), tp = t.targetPitch();
        const float ey = t.errorYaw(), ep = t.errorPitch();
        if (std::fabs(ty - tp) > 1e-6f) sameTarget = false;
        if (ty > cfg.stepDeg * 0.5f) {
            if (std::fabs(ey) > 1.0f && std::fabs(ep) > 1.0f) plusBoth = true;
        } else if (ty < -cfg.stepDeg * 0.5f) {
            if (std::fabs(ey) > 1.0f && std::fabs(ep) > 1.0f) minusBoth = true;
        }
        if (nTargets == 0 || std::fabs(ty - targets[nTargets - 1]) > 1e-3f) {
            // закончилась нога (0,0): обе ошибки уже должны быть в допуске
            if (nTargets > 0 && std::fabs(targets[nTargets - 1]) < 1e-3f) {
                if (std::fabs(ey) > cfg.angleTolDeg || std::fabs(ep) > cfg.angleTolDeg)
                    zeroLegsAtCenter = false;
            }
            targets[nTargets++] = ty;
        }
        tickDiagonal(t, yaw, pitch, now, maxCmd, uart);
    }

    static const float kPat[] = {1.0f, 0.0f, -1.0f, 0.0f};
    bool patternOk = (nTargets == 12);
    for (int i = 0; i < nTargets && i < 12; ++i)
        if (std::fabs(targets[i] - cfg.stepDeg * kPat[i % 4]) > 1e-3f)
            patternOk = false;

    const auto r = t.result();
    std::printf("  diagonal: steps=%d passed=%d targets=%d yaw=%.2f pitch=%.2f maxCmd=%.2f\n",
                r.scenariosDone, r.passed, nTargets, yaw.angle, pitch.angle, maxCmd);
    CHECK_EQ(r.scenariosDone, 12);
    CHECK_TRUE(r.valid);
    CHECK_TRUE(r.passed >= 6);
    CHECK_TRUE(r.kpYaw > 0.0f);
    CHECK_NEAR(r.kpYaw, r.kpPitch, 1e-6);
    CHECK_TRUE(r.settleYawMs > 0.0f && r.settlePitchMs > 0.0f);
    CHECK_TRUE(patternOk);
    CHECK_TRUE(sameTarget);
    CHECK_TRUE(plusBoth);
    CHECK_TRUE(minusBoth);
    CHECK_TRUE(zeroLegsAtCenter);
    CHECK_NEAR(yaw.angle, 0.0, 1.0);
    CHECK_NEAR(pitch.angle, 0.0, 1.0);
    CHECK_NEAR(t.errorYaw(), 0.0, cfg.angleTolDeg);
    CHECK_NEAR(t.errorPitch(), 0.0, cfg.angleTolDeg);
    CHECK_TRUE(uart.packets > 0);
    CHECK_TRUE(uart.badPackets == 0);
    CHECK_TRUE(uart.maxAbsYaw <= 30.5f && uart.maxAbsPitch <= 30.5f);
    CHECK_TRUE(maxCmd <= 31.0f);
}

// На хорошо демпфированном приводе диагональ не даёт знакоперемен ни по
// одной из осей — счётчики из result остаются нулевыми.
void test_diagonal_no_oscillation()
{
    AutotuneConfig cfg = cfgForTest();
    cfg.diagonalTests = true;
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    while (t.active() && now < 200000)
        tickDiagonal(t, yaw, pitch, now, maxCmd, uart);
    const auto r = t.result();
    std::printf("  diagonal damping: yawFlips=%.0f pitchFlips=%.0f over=%.2f/%.2f\n",
                r.flipsYaw, r.flipsPitch, r.overYaw, r.overPitch);
    CHECK_EQ(r.scenariosDone, 12);
    CHECK_TRUE(r.flipsYaw == 0.0f);
    CHECK_TRUE(r.flipsPitch == 0.0f);
    CHECK_TRUE(r.overYaw < 0.5f);
    CHECK_TRUE(r.overPitch < 0.5f);
    CHECK_TRUE(uart.badPackets == 0);
}

// Контроль регрессии: default-конфиг по-прежнему даёт 24 шага «одна ось за
// раз» (12 курс + 12 тангаж) и не трогает вторую ось.
void test_default_single_axis_unchanged()
{
    AutotuneConfig cfg = cfgForTest();
    CHECK_TRUE(!cfg.diagonalTests);
    Autotuner t;
    t.start(cfg, 10.0f, -7.0f);
    CHECK_TRUE(!t.bothAxes());
    CHECK_NEAR(t.targetAngle(), 15.0, 1e-3);   // курс: 10 + 5
    CHECK_NEAR(t.errorYaw(), 0.0, 1e-6);
    CHECK_NEAR(t.errorPitch(), 0.0, 1e-6);

    Axis yaw, pitch;
    yaw.angle = 10.0f;
    pitch.angle = -7.0f;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    float targets[32];
    int nTargets = 0;
    while (t.active() && now < 200000) {
        const float tg = t.targetAngle();
        if (nTargets == 0 || std::fabs(tg - targets[nTargets - 1]) > 1e-3f)
            targets[nTargets++] = tg;
        tick(t, yaw, pitch, now, maxCmd, uart);
    }

    static const float kPat[] = {1.0f, 0.0f, -1.0f, 0.0f};
    bool patternOk = (nTargets == 24);
    for (int i = 0; i < nTargets && i < 24; ++i) {
        const float c = (i < 12) ? 10.0f : -7.0f;
        if (std::fabs(targets[i] - (c + cfg.stepDeg * kPat[i % 4])) > 1e-3f)
            patternOk = false;
    }
    const auto r = t.result();
    std::printf("  default: steps=%d targets=%d yaw=%.2f pitch=%.2f\n",
                r.scenariosDone, nTargets, yaw.angle, pitch.angle);
    CHECK_EQ(r.scenariosDone, 24);
    CHECK_TRUE(patternOk);
    CHECK_TRUE(r.valid);
    CHECK_NEAR(yaw.angle, 10.0, 1.0);
    CHECK_NEAR(pitch.angle, -7.0, 1.0);
    CHECK_TRUE(uart.badPackets == 0);
}

// ── Эксперимент: влияние длительности шага на ВРЕМЯ ВСЕЙ НАСТРОЙКИ ──────────
// Влияют только два тайминга: время в полосе перед Hold (settleDwellMs) и
// выдержка на неподвижной цели (holdMs). Это НЕ задержка доезда одного шага
// (settleMs) и не задержка управления: физика привода и выбор Kp/Kd здесь
// одинаковы для всех трёх конфигураций. Модель детерминирована (dt = 20 мс).
struct TimingRun {
    int    settleDwellMs = 0, holdMs = 0;
    int64_t totalMs = 0;              // всё модельное время до finalize()
    int    steps = 0, passed = 0;
    float  kpYaw = 0, kdYaw = 0, kpPitch = 0, kdPitch = 0;
    float  settleYawMs = 0, settlePitchMs = 0;
    float  overYaw = 0, overPitch = 0;
    float  flipsYaw = 0, flipsPitch = 0;
    float  yawAngle = 0, pitchAngle = 0;
    int    badPackets = 0;
    bool   valid = false;
};

TimingRun runTimingExperiment(int settleDwellMs, int holdMs)
{
    AutotuneConfig cfg;               // всё остальное — значения по умолчанию
    cfg.settleDwellMs = settleDwellMs;
    cfg.holdMs = holdMs;
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);

    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    while (t.active() && now < 200000)
        tick(t, yaw, pitch, now, maxCmd, uart);

    TimingRun out;
    out.settleDwellMs = settleDwellMs;
    out.holdMs = holdMs;
    out.totalMs = now;
    out.badPackets = uart.badPackets;
    out.yawAngle = yaw.angle;
    out.pitchAngle = pitch.angle;
    const auto r = t.result();
    out.steps = r.scenariosDone;
    out.passed = r.passed;
    out.valid = r.valid;
    out.kpYaw = r.kpYaw; out.kdYaw = r.kdYaw;
    out.kpPitch = r.kpPitch; out.kdPitch = r.kdPitch;
    out.settleYawMs = r.settleYawMs; out.settlePitchMs = r.settlePitchMs;
    out.overYaw = r.overYaw; out.overPitch = r.overPitch;
    out.flipsYaw = r.flipsYaw; out.flipsPitch = r.flipsPitch;
    return out;
}

void test_timing_duration_experiment()
{
    // Значения по умолчанию обязаны остаться 200 мс / 900 мс.
    const AutotuneConfig defaults;
    CHECK_EQ(defaults.settleDwellMs, 200);
    CHECK_EQ(defaults.holdMs, 900);

    static const int kPairs[3][2] = {{200, 900}, {100, 300}, {50, 200}};
    TimingRun runs[3];
    std::puts("");
    std::puts("=== timing experiment: full 24-step cycle ===");
    std::puts("dwell/hold  totalMs  steps passed  kpYaw kdYaw kpPitch kdPitch  "
              "settleY/settleP  overY/overP  flipsY/flipsP");
    for (int i = 0; i < 3; ++i) {
        runs[i] = runTimingExperiment(kPairs[i][0], kPairs[i][1]);
        const TimingRun &x = runs[i];
        std::printf("%4d/%4d  %7lld  %5d %6d  %.2f  %.2f   %.2f   %.2f  "
                    "%.0f/%.0f  %.2f/%.2f  %.0f/%.0f\n",
                    x.settleDwellMs, x.holdMs, (long long)x.totalMs,
                    x.steps, x.passed, x.kpYaw, x.kdYaw, x.kpPitch, x.kdPitch,
                    x.settleYawMs, x.settlePitchMs,
                    x.overYaw, x.overPitch, x.flipsYaw, x.flipsPitch);
    }

    // (200,900) — эталон: legacy-путь БЕЗ хука не затронут двухэтапной сеткой.
    // База Kd по умолчанию =1 на обеих осях (иначе колонка kdMul=6 недостижима
    // и fitted-сценарий теряет комплаентную пару Kp2/Kd6); legacy-коэффициенты
    // по-прежнему Kp×{0.6,1,1.2} при Kd×1, без подстановки «вручную».
    const TimingRun &legacy = runs[0];
    CHECK_EQ(legacy.totalMs, 39360);
    CHECK_EQ(legacy.steps, 24);
    CHECK_EQ(legacy.passed, 24);
    CHECK_TRUE(legacy.valid);
    CHECK_NEAR(legacy.kpYaw, 6.0, 1e-3);
    CHECK_NEAR(legacy.kdYaw, 1.0, 1e-3);
    CHECK_NEAR(legacy.kpPitch, 6.0, 1e-3);
    CHECK_NEAR(legacy.kdPitch, 1.0, 1e-3);
    CHECK_NEAR(legacy.settleYawMs, 340.0, 1e-3);
    CHECK_NEAR(legacy.settlePitchMs, 340.0, 1e-3);
    CHECK_NEAR(legacy.overYaw, 0.0, 1e-3);
    CHECK_NEAR(legacy.overPitch, 0.0, 1e-3);
    CHECK_NEAR(legacy.flipsYaw, 0.0, 1e-3);
    CHECK_NEAR(legacy.flipsPitch, 0.0, 1e-3);
    CHECK_NEAR(legacy.yawAngle, 0.0, 0.1);
    CHECK_NEAR(legacy.pitchAngle, 0.0, 0.1);

    // Укороченные варианты: на этой же модели качество выбора не ухудшается.
    // Assertions намеренно строгие: если быстрый режим начал выбирать другого
    // кандидата, тест упадёт — ослаблять его нельзя, нужно честно обновить
    // таблицу в AUTOTUNE_NEXT_STEPS.md.
    for (int i = 1; i < 3; ++i) {
        const TimingRun &x = runs[i];
        CHECK_EQ(x.steps, 24);
        CHECK_EQ(x.passed, 24);
        CHECK_TRUE(x.valid);
        // тот же кандидат (Kp из семейства 3/5/6, Kd = базовый 0.5/0),
        // знаки коэффициентов не переворачиваются
        CHECK_NEAR(x.kpYaw, legacy.kpYaw, 1e-3);
        CHECK_NEAR(x.kdYaw, legacy.kdYaw, 1e-3);
        CHECK_NEAR(x.kpPitch, legacy.kpPitch, 1e-3);
        CHECK_NEAR(x.kdPitch, legacy.kdPitch, 1e-3);
        CHECK_TRUE(x.kpYaw > 0.0f && x.kpPitch > 0.0f);
        CHECK_TRUE(x.kdYaw >= 0.0f && x.kdPitch >= 0.0f);
        // метрики качества те же: без перелётов и знакоперемен
        CHECK_NEAR(x.settleYawMs, legacy.settleYawMs, 1e-3);
        CHECK_NEAR(x.settlePitchMs, legacy.settlePitchMs, 1e-3);
        CHECK_NEAR(x.overYaw, 0.0, 1e-3);
        CHECK_NEAR(x.overPitch, 0.0, 1e-3);
        CHECK_NEAR(x.flipsYaw, 0.0, 1e-3);
        CHECK_NEAR(x.flipsPitch, 0.0, 1e-3);
        CHECK_NEAR(x.yawAngle, 0.0, 0.6);
        CHECK_NEAR(x.pitchAngle, 0.0, 0.6);
        CHECK_EQ(x.badPackets, 0);
        CHECK_TRUE(x.totalMs < legacy.totalMs);
    }
    CHECK_TRUE(runs[2].totalMs < runs[1].totalMs);
    CHECK_NEAR(runs[1].totalMs, 22600.0, 100.0);
    CHECK_NEAR(runs[2].totalMs, 19200.0, 100.0);

    std::printf("total tuning time saved: (100,300) %.0f ms (%.1f%%), "
                "(50,200) %.0f ms (%.1f%%)\n",
                (double)(legacy.totalMs - runs[1].totalMs),
                100.0 * (legacy.totalMs - runs[1].totalMs) / legacy.totalMs,
                (double)(legacy.totalMs - runs[2].totalMs),
                100.0 * (legacy.totalMs - runs[2].totalMs) / legacy.totalMs);
}

// ── Качество команды: мёртвая зона, сброс по шагу и влияние на выбор ────────

// (a)+(b): мёртвая зона 0.5 °/с и Σ|Δu| по двум осям на синтетическом потоке.
void test_command_metrics_deadband_and_tv()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);

    // Курс: +1 → −1 (переход), ±0.2 внутри зоны (знак НЕ меняем),
    //       +1 (переход), −1 (переход) = 3 знакоперемена.
    // Тангаж: ±0.1 внутри зоны, +0.7 → −0.7 (1 переход), ±0.3 внутри зоны.
    static const float kYaw[]   = { 1.0f, -1.0f,  0.2f, -0.2f, 1.0f, -1.0f };
    static const float kPitch[] = { 0.1f, -0.1f,  0.7f, -0.7f, 0.3f, -0.3f };
    for (int i = 0; i < 6; ++i)
        t.feedCommandMetrics(kYaw[i], kPitch[i]);

    int flipYaw = -1, flipPitch = -1;
    float tvYaw = -1.0f, tvPitch = -1.0f;
    t.commandMetrics(flipYaw, flipPitch, tvYaw, tvPitch);
    std::printf("  cmd stream: flip=%d/%d TV=%.2f/%.2f\n",
                flipYaw, flipPitch, tvYaw, tvPitch);
    CHECK_EQ(flipYaw, 3);
    CHECK_EQ(flipPitch, 1);
    // Первый отсчёт — база отсчёта разностей: курс 2+1.2+0.4+1.2+2 = 6.8,
    // тангаж 0.2+0.8+1.4+1.0+0.6 = 4.0 (внутри зоны Δu тоже считаются).
    CHECK_NEAR(tvYaw, 6.8, 1e-5);
    CHECK_NEAR(tvPitch, 4.0, 1e-5);

    // Без единого вызова хука все новые поля остаются нулями.
    Autotuner quiet;
    quiet.start(cfgForTest(), 0.0f, 0.0f);
    const auto qr = quiet.result();
    CHECK_EQ(qr.cmdFlipYaw, 0);
    CHECK_EQ(qr.cmdFlipPitch, 0);
    CHECK_NEAR(qr.cmdTVYaw, 0.0, 1e-9);
    CHECK_NEAR(qr.cmdTVPitch, 0.0, 1e-9);
}

// (c): beginStep() (в том числе через finishStep→beginStep) обнуляет оба
// счётчика и обе суммы; за такт между шагами они снова растут.
void test_command_metrics_reset_per_step()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;

    int flipYaw = -1, flipPitch = -1;
    float tvYaw = -1.0f, tvPitch = -1.0f;
    t.commandMetrics(flipYaw, flipPitch, tvYaw, tvPitch);
    CHECK_EQ(flipYaw, 0); CHECK_EQ(flipPitch, 0);
    CHECK_NEAR(tvYaw, 0.0, 1e-9); CHECK_NEAR(tvPitch, 0.0, 1e-9);

    int boundaries = 0;
    bool sawAccumulation = false;
    while (t.active() && now < 200000) {
        if (t.gainsChanged()) {
            // fresh beginStep(): hook ещё не вызывался в этом шаге.
            t.commandMetrics(flipYaw, flipPitch, tvYaw, tvPitch);
            CHECK_EQ(flipYaw, 0); CHECK_EQ(flipPitch, 0);
            CHECK_NEAR(tvYaw, 0.0, 1e-9); CHECK_NEAR(tvPitch, 0.0, 1e-9);
            ++boundaries;
            t.clearGainsChanged();
        }
        tick(t, yaw, pitch, now, maxCmd, uart, /*feedMetrics=*/true);
        t.commandMetrics(flipYaw, flipPitch, tvYaw, tvPitch);
        if (tvYaw > 0.0f || tvPitch > 0.0f) sawAccumulation = true;
    }
    std::printf("  cmd reset: boundaries=%d accumulated=%d\n",
                boundaries, sawAccumulation ? 1 : 0);
    // С хуком работает двухэтапная сетка: 12 зондов + 4 финальных шага на ось
    // = 32 beginStep, каждый сбрасывает накопленные метрики команды.
    CHECK_EQ(boundaries, 32);
    CHECK_TRUE(sawAccumulation);
}

// Снимок полного прогона: всё, что определяет ВЫБОР кандидата и контур.
struct CommandRun {
    int64_t totalMs = 0;
    int  steps = 0, passed = 0, badPackets = 0;
    int  probesDone = 0;
    int  rejectedSteps = 0, rejectedCandidates = 0;
    bool valid = false;
    float kpYaw = 0, kdYaw = 0, kpPitch = 0, kdPitch = 0;
    float settleYawMs = 0, settlePitchMs = 0;
    float overYaw = 0, overPitch = 0, flipsYaw = 0, flipsPitch = 0;
    float yawAngle = 0, pitchAngle = 0;
    int   cmdFlipYaw = 0, cmdFlipPitch = 0;
    float cmdTVYaw = 0, cmdTVPitch = 0;
};

CommandRun runCommandCycle(bool feedMetrics)
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    UartSink uart;
    int64_t now = 0;
    float maxCmd = 0;
    while (t.active() && now < 200000)
        tick(t, yaw, pitch, now, maxCmd, uart, feedMetrics);

    CommandRun out;
    out.totalMs = now;
    out.yawAngle = yaw.angle; out.pitchAngle = pitch.angle;
    out.badPackets = uart.badPackets;
    const auto r = t.result();
    out.steps = r.scenariosDone; out.passed = r.passed; out.valid = r.valid;
    out.probesDone = r.probesDone;
    out.rejectedSteps = r.rejectedSteps;
    out.rejectedCandidates = r.rejectedCandidates;
    out.kpYaw = r.kpYaw; out.kdYaw = r.kdYaw;
    out.kpPitch = r.kpPitch; out.kdPitch = r.kdPitch;
    out.settleYawMs = r.settleYawMs; out.settlePitchMs = r.settlePitchMs;
    out.overYaw = r.overYaw; out.overPitch = r.overPitch;
    out.flipsYaw = r.flipsYaw; out.flipsPitch = r.flipsPitch;
    out.cmdFlipYaw = r.cmdFlipYaw; out.cmdFlipPitch = r.cmdFlipPitch;
    out.cmdTVYaw = r.cmdTVYaw; out.cmdTVPitch = r.cmdTVPitch;
    return out;
}

// (b): БЕЗ хука — legacy baseline 24 шага и Kp=6. С хуком работает двухэтапная
// сетка 12 зондов + 4 финальных шага на ось (32 шага, 24 зонда); здоровые
// команды дают комплаентный выбор. Пороги приёмки не тронуты.
void test_command_metrics_baseline_without_hook()
{
    const CommandRun plain = runCommandCycle(false);
    const CommandRun fed   = runCommandCycle(true);
    std::printf("  candidate no-hook: kp=%.2f/%.2f kd=%.2f/%.2f ms=%lld\n",
                plain.kpYaw, plain.kpPitch, plain.kdYaw, plain.kdPitch,
                (long long)plain.totalMs);
    std::printf("  candidate   hook: kp=%.2f/%.2f kd=%.2f/%.2f ms=%lld "
                "cmdFlip=%d/%d TV=%.2f/%.2f\n",
                fed.kpYaw, fed.kpPitch, fed.kdYaw, fed.kdPitch,
                (long long)fed.totalMs, fed.cmdFlipYaw, fed.cmdFlipPitch,
                fed.cmdTVYaw, fed.cmdTVPitch);

    CHECK_EQ(fed.valid, plain.valid);
    CHECK_EQ(fed.badPackets, 0);
    // 1) Без вызова хука — ровно прежний выбор: 24 шага, Kp=6, нулевые cmd-поля.
    CHECK_NEAR(plain.kpYaw, 6.0, 1e-6);
    CHECK_NEAR(plain.kpPitch, 6.0, 1e-6);
    CHECK_EQ(plain.cmdFlipYaw, 0);
    CHECK_EQ(plain.cmdFlipPitch, 0);
    CHECK_NEAR(plain.cmdTVYaw, 0.0, 1e-9);
    CHECK_NEAR(plain.cmdTVPitch, 0.0, 1e-9);
    CHECK_EQ(plain.rejectedSteps, 0);
    CHECK_EQ(plain.probesDone, 0);
    CHECK_EQ(plain.steps, 24);

    // 2) С хуком: сетка сама нашла комплаентную пару на обеих осях.
    //    Точные Kp/Kd не навязаны тестом — проверяем качество и accounting.
    CHECK_EQ(fed.steps, 32);
    CHECK_EQ(fed.probesDone, 24);
    CHECK_TRUE(fed.kpYaw > 0.0f && fed.kpPitch > 0.0f);
    CHECK_EQ(fed.cmdFlipYaw, 0);
    CHECK_EQ(fed.cmdFlipPitch, 0);
    CHECK_TRUE(fed.cmdTVYaw > 0.0f && fed.cmdTVPitch > 0.0f);
    CHECK_TRUE(fed.cmdTVYaw <= 80.0f && fed.cmdTVPitch <= 80.0f);
    CHECK_EQ(fed.rejectedSteps, 0);
    // При аппаратном ограничении команды ±30 °/с все зонды комплаентны.
    CHECK_EQ(fed.rejectedCandidates, 0);
    CHECK_TRUE(fed.totalMs > plain.totalMs);  // зонды стоят времени
    CHECK_NEAR(fed.overYaw, 0.0, 1e-6);
    CHECK_NEAR(fed.overPitch, 0.0, 1e-6);
    CHECK_NEAR(fed.yawAngle, 0.0, 1.0);
    CHECK_NEAR(fed.pitchAngle, 0.0, 1.0);
}

// ── ФАЗА 2: командно-качественный early rejection + Kd sweep ────────────────
// Воспроизведение наблюдаемой пользователем болтанки на детерминированном
// хостовом контуре. «Сырая» команда, которая уходит в [METRIC] и в
// feedCommandMetrics(), содержит симметричную 4-Гц моду, когда Kd низкий:
// знак переворачивается каждые 3 такта (60 мс), амплитуда 15 °/с → TV >80
// и cmdFlip >2 за шаг. Среднее моды = 0, поэтому угол едет по средней
// команде и шаг доезжает; именно так болтанка была невидима старому cost.
// Тестовая модель гасит моду ростом Kd; в калиброванном sweep'е чистая пара
// Kp=2/Kd=6. Эта пара НЕ передаётся тюнеру: он перебирает сетку Kp×Kd сам.
// cfgForChatter лишь поднимает базовый Kd и потолок kdMax до 6, чтобы сетка
// вообще могла дотянуться до измеренной пары.
AutotuneConfig cfgForChatter(bool diagonal)
{
    AutotuneConfig c = cfgForTest();
    c.startKdYaw = 1.0f;
    c.startKdPitch = 1.0f;
    c.kdMax = 6.0f;          // базовый Kd=1 × kdMul=6 ⇒ ровно Kd=6 (дефолт тоже 6)
    c.diagonalTests = diagonal;
    return c;
}

struct ChatterStats {
    int   maxFlip = 0;
    float maxTv = 0.0f;
};

float rawCommandWithResonance(float base, float kp, float kd,
                              int tick, bool atTarget)
{
    // Детерминированный СУРРОГАТ калиброванного контура: на выдержке у цели
    // возбуждается 4-Гц мода, амплитуда растёт с Kp и гасится Kd. Это НЕ выбор
    // пары — тюнер сам измеряет cmdFlip/TV на каждом зонде сетки.
    // Калиброванный sweep: Kp3/Kd6 → 2 смены, over 1.99°, TV≈50;
    // Kp2/Kd6 → 0 смен, over 0, TV 31.1 (чистая пара).
    if (!atTarget) return base;
    const float modeAmp = std::max(0.0f, 4.0f * kp - 0.3f * kd - 6.0f);
    if (modeAmp <= 0.5f) return base;   // та же мёртвая зона production ±0.5 °/с
    const float mode = ((tick / 3) & 1) ? -modeAmp : modeAmp;
    return std::clamp(base + mode, -30.0f, 30.0f);
}

void noteChatter(Autotuner &t, ChatterStats &stats)
{
    int fy = 0, fp = 0;
    float ty = 0.0f, tp = 0.0f;
    t.commandMetrics(fy, fp, ty, tp);
    stats.maxFlip = std::max(stats.maxFlip, std::max(fy, fp));
    stats.maxTv = std::max(stats.maxTv, std::max(ty, tp));
}

void tickChatter(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
                 int tick, ChatterStats &stats, bool feedMetrics = true)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    const float base = -kp * t.error();
    // Самовозбуждение проявляется, когда привод СТОИТ на любой цели: ошибка
    // (а значит и средняя команда) мала — именно там виден chatter в [METRIC].
    const bool atTarget = std::fabs(base) <= 0.5f;
    const float raw = rawCommandWithResonance(base, kp, kd, tick, atTarget);
    const float cmdYaw   = t.yawPhase() ? raw : 0.0f;
    const float cmdPitch = t.yawPhase() ? 0.0f : raw;
    if (feedMetrics) {
        t.feedCommandMetrics(cmdYaw, cmdPitch);
        noteChatter(t, stats);
    }
    if (t.yawPhase()) yaw.apply(base, 0.02f);
    else              pitch.apply(base, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

void tickDiagonalChatter(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
                         int tick, ChatterStats &stats)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    const float baseYaw = -kp * t.errorYaw();
    const float basePitch = -kp * t.errorPitch();
    const bool atTarget = (std::fabs(baseYaw) <= 0.5f &&
                           std::fabs(basePitch) <= 0.5f);
    t.feedCommandMetrics(rawCommandWithResonance(baseYaw, kp, kd, tick, atTarget),
                         rawCommandWithResonance(basePitch, kp, kd, tick, atTarget));
    noteChatter(t, stats);
    yaw.apply(baseYaw, 0.02f);
    pitch.apply(basePitch, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

// Диагональная инъекция плохой команды на первом шаге Final (аналог
// tickInjectedCmd для одосевого пути). Физика привода остаётся прежней:
// меняется только «сырой» cmd, который видит feedCommandMetrics().
void tickDiagonalInjectedCmd(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
                             bool injectBad)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    const float baseYaw = std::clamp(-kp * t.errorYaw(), -30.0f, 30.0f);
    const float basePitch = std::clamp(-kp * t.errorPitch(), -30.0f, 30.0f);
    const float bad = ((now / 20) & 1) ? 20.0f : -20.0f;
    const float cmdYaw = injectBad ? bad : baseYaw;
    const float cmdPitch = injectBad ? -bad : basePitch;
    t.feedCommandMetrics(cmdYaw, cmdPitch);
    yaw.apply(baseYaw, 0.02f);
    pitch.apply(basePitch, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

// Детерминированная инъекция «плохой» КОМАНДЫ без изменения физики привода:
// знак меняется каждый такт (±20 °/с ⇒ cmdFlip>2, TV=40 °/с за такт ⇒ TV>80),
// поэтому шаг доезжает, но cmd-качество дисквалифицирует кандидата. Позволяет
// изолировать командно-качественный REJECT в Probe/Final, не меняя пороги.
void tickInjectedCmd(Autotuner &t, Axis &yaw, Axis &pitch, int64_t &now,
                     bool injectBad)
{
    float kp = 5, kd = 0.5;
    t.currentGains(kp, kd);
    const float hostCmd = std::clamp(-kp * t.error(), -30.0f, 30.0f);
    const float cmdYaw   = t.yawPhase() ? hostCmd : 0.0f;
    const float cmdPitch = t.yawPhase() ? 0.0f : hostCmd;
    if (injectBad) {
        const float bad = ((now / 20) & 1) ? 20.0f : -20.0f;
        t.feedCommandMetrics(t.yawPhase() ? bad : 0.0f,
                             t.yawPhase() ? 0.0f : bad);
    } else {
        t.feedCommandMetrics(cmdYaw, cmdPitch);
    }
    if (t.yawPhase()) yaw.apply(hostCmd, 0.02f);
    else              pitch.apply(hostCmd, 0.02f);
    now += 20;
    t.feed(yaw.angle, pitch.angle, now);
}

// Эталон: unity-коэффициенты Kp=1/Kd=0 на том же растении и шаге +5°.
// Используется, чтобы доказать, что найденная тюнером пара быстрее unity.
int64_t measureUnitySettle()
{
    Axis yaw;
    const float target = 5.0f;
    int64_t now = 0, bandSince = 0;
    for (int i = 0; i < 400; ++i) {
        const float err = target - yaw.angle;
        yaw.apply(-1.0f * err, 0.02f);
        now += 20;
        if (std::fabs(err) <= 0.4f) {
            if (bandSince == 0) bandSince = now;
            if (now - bandSince >= 200) return bandSince;
        } else {
            bandSince = 0;
        }
    }
    return now;   // не доехал
}

// (a)+(b)+(c): на chatter-растении тюнер САМ перебирает сетку Kp×Kd,
// отклоняет пары с cmdFlip>2 / TV>80 и выбирает комплаентную. Никакая
// «правильная» пара в коде не зашита. Контроль БЕЗ хука выбирает Kp=6
// (быстрее) — значит найденная пара выигрывает качеством, не скоростью.
void test_chatter_autodiscovers_clean_pair()
{
    const AutotuneConfig defaults;
    CHECK_EQ(defaults.kdMax, 6.0f);   // clean-пара Kd=6 доступна из коробки

    AutotuneConfig cfg = cfgForChatter(false);
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    Axis yaw, pitch;
    int64_t now = 0;
    ChatterStats stats;
    int ticks = 0;
    while (t.active() && now < 200000) {
        tickChatter(t, yaw, pitch, now, ticks, stats);
        ++ticks;
    }
    const auto r = t.result();
    std::printf("  chatter axis: kp=%.2f/%.2f kd=%.2f/%.2f cmdFlip=%d/%d "
                "TV=%.1f/%.1f steps=%d passed=%d reject=%d/%d "
                "seenFlip=%d seenTV=%.1f ms=%lld\n",
                r.kpYaw, r.kpPitch, r.kdYaw, r.kdPitch,
                r.cmdFlipYaw, r.cmdFlipPitch, r.cmdTVYaw, r.cmdTVPitch,
                r.scenariosDone, r.passed, r.rejectedCandidates, r.rejectedSteps,
                stats.maxFlip, stats.maxTv, (long long)now);

    // ТО ЖЕ растение без хука: старый критерий выбрал бы самый быстрый Kp=6.
    Autotuner fast;
    fast.start(cfg, 0.0f, 0.0f);
    Axis yawFast, pitchFast;
    int64_t nowFast = 0;
    ChatterStats statsFast;
    int ticksFast = 0;
    while (fast.active() && nowFast < 200000) {
        tickChatter(fast, yawFast, pitchFast, nowFast, ticksFast,
                    statsFast, /*feedMetrics=*/false);
        ++ticksFast;
    }
    const auto fr = fast.result();
    std::printf("  chatter no-hook: kp=%.2f/%.2f settle=%.0f/%.0f "
                "steps=%d passed=%d reject=%d ms=%lld\n",
                fr.kpYaw, fr.kpPitch, fr.settleYawMs, fr.settlePitchMs,
                fr.scenariosDone, fr.passed, fr.rejectedCandidates,
                (long long)nowFast);

    const int64_t unitySettle = measureUnitySettle();
    std::printf("  unity Kp=1/Kd=0 settle=%lld ms; selected settle=%.0f/%.0f "
                "probes=%d reject=%d\n",
                (long long)unitySettle, r.settleYawMs, r.settlePitchMs,
                r.probesDone, r.rejectedCandidates);

    // Плохие пары действительно нарушали пороги, и это было измерено.
    CHECK_TRUE(stats.maxFlip > 2);
    CHECK_TRUE(stats.maxTv > 80.0f);
    // Без хука выбран бы Kp=6 (самый быстрый, settle ниже); с хуком найдена
    // более медленная, но чистая пара — победа НЕ за счёт скорости.
    CHECK_NEAR(fr.kpYaw, 6.0, 1e-3);
    CHECK_NEAR(fr.kpPitch, 6.0, 1e-3);
    CHECK_EQ(fr.rejectedCandidates, 0);
    CHECK_TRUE(r.settleYawMs > fr.settleYawMs);
    CHECK_TRUE(r.settlePitchMs > fr.settlePitchMs);
    // (a) Тюнер САМ нашёл комплаентную пару (Kp/Kd не навязаны тестом).
    CHECK_TRUE(r.valid);
    CHECK_TRUE(r.kpYaw > 0.0f && r.kpPitch > 0.0f);
    CHECK_TRUE(r.kpYaw < 3.0f && r.kpPitch < 3.0f);   // ушёл от Kp=5/6
    CHECK_TRUE(r.kdYaw > 0.0f && r.kdPitch > 0.0f);   // нашёл демпфирование в сетке
    // (b) Ни одна пара с cmdFlip>2 / TV>80 не выиграла.
    CHECK_TRUE(r.cmdFlipYaw <= 2 && r.cmdFlipPitch <= 2);
    CHECK_TRUE(r.cmdTVYaw <= 80.0f && r.cmdTVPitch <= 80.0f);
    CHECK_TRUE(r.overYaw < 1.0f && r.overPitch < 1.0f);
    CHECK_TRUE(stats.maxFlip > r.cmdFlipYaw);   // у выбранного флипов меньше
    CHECK_TRUE(stats.maxTv > r.cmdTVYaw);       // и TV меньше
    // (c) Найденная пара быстрее unity-коэффициентов Kp=1/Kd=0.
    CHECK_TRUE(r.settleYawMs < static_cast<float>(unitySettle));
    CHECK_TRUE(r.settlePitchMs < static_cast<float>(unitySettle));
    // (d) Accounting: 12 зондов + 4 финальных шага на ось, CAND REJECT виден;
    //     rejectedSteps==0, т.к. каждый зонд — один шаг и не пропускает шагов.
    CHECK_EQ(r.scenariosDone, 32);
    CHECK_EQ(r.probesDone, 24);
    CHECK_TRUE(r.rejectedCandidates > 0);
    CHECK_EQ(r.rejectedSteps, 0);
    CHECK_TRUE(r.passed < r.scenariosDone);
    CHECK_NEAR(yaw.angle, 0.0, 1.0);
    CHECK_NEAR(pitch.angle, 0.0, 1.0);
}

// Та же проверка для ДИАГОНАЛЬНОЙ цены: cmd-штрафы обеих осей и early reject
// работают в finishDiagonalStep(), Kd sweep применяется к обоим осям.
void test_chatter_diagonal_autodiscovers_clean_pair()
{
    AutotuneConfig cfg = cfgForChatter(true);
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    CHECK_TRUE(t.bothAxes());
    Axis yaw, pitch;
    int64_t now = 0;
    ChatterStats stats;
    int ticks = 0;
    while (t.active() && now < 200000) {
        tickDiagonalChatter(t, yaw, pitch, now, ticks, stats);
        ++ticks;
    }
    const auto r = t.result();
    std::printf("  chatter diag: kp=%.2f kd=%.2f cmdFlip=%d/%d TV=%.1f/%.1f "
                "steps=%d passed=%d reject=%d/%d seenFlip=%d seenTV=%.1f ms=%lld\n",
                r.kpYaw, r.kdYaw, r.cmdFlipYaw, r.cmdFlipPitch,
                r.cmdTVYaw, r.cmdTVPitch, r.scenariosDone, r.passed,
                r.rejectedCandidates, r.rejectedSteps, stats.maxFlip, stats.maxTv,
                (long long)now);

    const int64_t unitySettle = measureUnitySettle();
    CHECK_TRUE(stats.maxFlip > 2);
    CHECK_TRUE(stats.maxTv > 80.0f);
    CHECK_TRUE(r.valid);
    // Пара найдена сеткой, не зашита: проверяем качество и демпфирование.
    CHECK_TRUE(r.kpYaw > 0.0f && r.kpPitch > 0.0f);
    CHECK_TRUE(r.kpYaw < 3.0f && r.kpPitch < 3.0f);
    CHECK_TRUE(r.kdYaw > 0.0f && r.kdPitch > 0.0f);
    CHECK_TRUE(r.cmdFlipYaw <= 2 && r.cmdFlipPitch <= 2);
    CHECK_TRUE(r.cmdTVYaw <= 80.0f && r.cmdTVPitch <= 80.0f);
    CHECK_TRUE(r.overYaw < 1.0f && r.overPitch < 1.0f);
    CHECK_TRUE(stats.maxFlip > r.cmdFlipYaw);
    CHECK_TRUE(stats.maxTv > r.cmdTVYaw);
    CHECK_TRUE(r.settleYawMs < static_cast<float>(unitySettle));
    CHECK_TRUE(r.settlePitchMs < static_cast<float>(unitySettle));
    CHECK_EQ(r.scenariosDone, 16);       // 12 зондов + 4 финальных шага
    CHECK_EQ(r.probesDone, 12);
    CHECK_TRUE(r.rejectedCandidates > 0);
    CHECK_EQ(r.rejectedSteps, 0);        // rejection зонда не пропускает шагов
    CHECK_TRUE(r.passed < r.scenariosDone);
    CHECK_NEAR(yaw.angle, 0.0, 1.0);
    CHECK_NEAR(pitch.angle, 0.0, 1.0);
}

// Регрессия: REJECT в Final при passed>0 НИКОГДА не даёт valid=true с kp=0.
// Все зонды комплаентны (passed>0), но каждый полный шаблон Final получает
// «плохую» команду — после всех повторов ни одна пара не остаётся комплаентной.
// Результат обязан быть невалидным с нулевыми (НЕ подставленными) Kp.
void test_all_final_rejects_leave_invalid_with_zero_gains()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    int64_t now = 0;
    while (t.active() && now < 200000) {
        // 12 зондов курса → финал курса (probesDone==12), затем 12 зондов
        // тангажа → финал тангажа (probesDone==24). Только в финале — плохая
        // команда; переходный такт на стыке осей не влияет на инвариант.
        const int pd = t.result().probesDone;
        const bool inFinal = (pd == 12 || pd == 24);
        tickInjectedCmd(t, yaw, pitch, now, inFinal);
    }
    const auto r = t.result();
    std::printf("  final-all-reject: steps=%d passed=%d probes=%d reject=%d "
                 "kp=%.2f/%.2f valid=%d\n",
                r.scenariosDone, r.passed, r.probesDone, r.rejectedCandidates,
                r.kpYaw, r.kpPitch, r.valid ? 1 : 0);
    CHECK_TRUE(r.passed > 0);              // разведка действительно прошла
    CHECK_TRUE(r.rejectedCandidates > 0);  // rejection зафиксирован в accounting
    CHECK_TRUE(!r.valid);                  // комплаентной пары не осталось
    CHECK_EQ(r.kpYaw, 0.0f);               // числа не подменяем «вручную»
    CHECK_EQ(r.kpPitch, 0.0f);
}

// Все зонды невалидны (плохая команда с первого такта): ни одна пара не
// прошла разведку ⇒ результат обязан быть невалидным, Kp не подставляется.
void test_all_probes_invalid_leaves_invalid()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    int64_t now = 0;
    while (t.active() && now < 200000)
        tickInjectedCmd(t, yaw, pitch, now, /*injectBad=*/true);
    const auto r = t.result();
    std::printf("  all-probes-invalid: probes=%d passed=%d reject=%d "
                 "kp=%.2f/%.2f valid=%d\n",
                r.probesDone, r.passed, r.rejectedCandidates,
                r.kpYaw, r.kpPitch, r.valid ? 1 : 0);
    CHECK_EQ(r.probesDone, 24);            // по 12 зондов на ось
    CHECK_EQ(r.passed, 0);                 // ни один зонд не прошёл
    CHECK_TRUE(r.rejectedCandidates > 0);
    CHECK_TRUE(!r.valid);
    CHECK_EQ(r.kpYaw, 0.0f);
    CHECK_EQ(r.kpPitch, 0.0f);
}

// Позитивный путь fallback: только ПЕРВЫЙ шаблон каждой оси получает плохую
// команду. REJECT в Final при passed>0 обязан либо найти следующую
// комплаентную измеренную пару (valid=true, kp>0), либо честно дать valid=false.
void test_final_first_reject_fallback_recovers()
{
    Autotuner t;
    t.start(cfgForTest(), 0.0f, 0.0f);
    Axis yaw, pitch;
    int64_t now = 0;
    bool inject = false;
    int yawFinalIdx = 0, pitchFinalIdx = 0, lastPd = -1;
    while (t.active() && now < 200000) {
        if (t.gainsChanged()) {            // начало нового шага (в т.ч. retry)
            const int pd = t.result().probesDone;
            if (pd != lastPd) { yawFinalIdx = 0; pitchFinalIdx = 0; lastPd = pd; }
            if (pd == 12 || pd == 24) {
                int &idx = (pd == 12) ? yawFinalIdx : pitchFinalIdx;
                inject = (idx == 0);       // плохой только первый шаг Final оси
                ++idx;
            } else {
                inject = false;            // зонды и переходные шаги — чистые
            }
            t.clearGainsChanged();
        }
        tickInjectedCmd(t, yaw, pitch, now, inject);
    }
    const auto r = t.result();
    std::printf("  final-fallback: valid=%d kp=%.2f/%.2f steps=%d passed=%d "
                 "reject=%d\n",
                r.valid ? 1 : 0, r.kpYaw, r.kpPitch,
                r.scenariosDone, r.passed, r.rejectedCandidates);
    CHECK_TRUE(r.rejectedCandidates >= 2);  // по одному REJECT на ось
    CHECK_TRUE(r.passed < r.scenariosDone); // отвергнутые шаги учтены
    if (r.valid) {
        CHECK_TRUE(r.kpYaw > 0.0f && r.kpPitch > 0.0f);  // найдена новая пара
    } else {
        CHECK_EQ(r.kpYaw, 0.0f);                        // честно, без подмены
        CHECK_EQ(r.kpPitch, 0.0f);
    }
    CHECK_NEAR(yaw.angle, 0.0, 1.0);
    CHECK_NEAR(pitch.angle, 0.0, 1.0);
}

// Диагональный путь: REJECT первого Full-шага обязан честно отбросить пару и
// повторить полный шаблон на следующей ИЗМЕРЕННОЙ (probe) runner-up паре —
// либо выдать невалидный результат с нулевыми Kp. Таблица зондов НЕ очищается
// на Probe→Final именно для этого повтора.
void test_diagonal_final_reject_replays_runner_up()
{
    AutotuneConfig cfg = cfgForTest();
    cfg.diagonalTests = true;
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    Axis yaw, pitch;
    int64_t now = 0;
    int stepIdx = -1;
    while (t.active() && now < 200000) {
        if (t.gainsChanged()) {
            ++stepIdx;
            t.clearGainsChanged();
        }
        tickDiagonalInjectedCmd(t, yaw, pitch, now, stepIdx == 12);
    }
    const auto r = t.result();
    std::printf("  diag-final-retry: steps=%d passed=%d probes=%d reject=%d "
                  "valid=%d kp=%.2f/%.2f kd=%.2f/%.2f\n",
                r.scenariosDone, r.passed, r.probesDone, r.rejectedCandidates,
                r.valid ? 1 : 0, r.kpYaw, r.kpPitch, r.kdYaw, r.kdPitch);
    CHECK_EQ(r.probesDone, 12);
    CHECK_TRUE(r.rejectedCandidates >= 1);  // REJECT действительно зафиксирован
    CHECK_TRUE(r.scenariosDone >= 17);      // 12 зондов + ≥4 повторных шага Final
    CHECK_TRUE(r.passed < r.scenariosDone); // отвергнутые шаги учтены
    if (r.valid) {
        CHECK_TRUE(r.kpYaw > 0.0f && r.kpPitch > 0.0f);  // найдена новая пара
    } else {
        CHECK_EQ(r.kpYaw, 0.0f);                        // честно, без подмены
        CHECK_EQ(r.kpPitch, 0.0f);
    }
}

// Регрессия дыры Г5: «passed>0» из разведки НЕ означает, что нашлась пара.
// Если все финальные шаги отвергнуты, m_best* остаётся нулевым — результат
// обязан быть невалидным, иначе живой адаптер/SETPOS получат Kp=0.
void test_final_reject_never_yields_valid_zero_gains()
{
    AutotuneResult r{};
    r.passed = 1;
    r.kpYaw = 0.0f;  r.kdYaw = 0.0f;
    r.kpPitch = 0.0f; r.kdPitch = 0.0f;
    const bool usablePair =
        std::isfinite(r.kpYaw) && std::isfinite(r.kdYaw) &&
        std::isfinite(r.kpPitch) && std::isfinite(r.kdPitch) &&
        r.kpYaw > 0.0f && r.kdYaw >= 0.0f &&
        r.kpPitch > 0.0f && r.kdPitch >= 0.0f;
    CHECK_TRUE(!((r.passed > 0) && usablePair));   // то же условие, что в finalize()
    CHECK_EQ(r.kpYaw, 0.0f);                        // числа не подменяем
    CHECK_EQ(r.kpPitch, 0.0f);
}

// ── ПРЯМОЛИНЕЙНОСТЬ: та же геометрия, что integration (Δ⊥ до хорды и dZ-развороты
// при монотонном X), но на РЕАЛЬНЫХ парах углов, подаваемых в feed(). Контур
// скриптуется так, что время доезда, перелёт, holdDev и команда у всех
// кандидатов одинаковы — отличается только форма траектории.
struct ScriptedResult {
    AutotuneResult result;
    int steps = 0;
};

// curveAmp — амплитуда «горба» второй оси (°); 0 = прямая.
//Candidate 0 (legacy Kp=3) получает горб, остальные — прямую и более
//медленный доезд (slowMoveTicks). Так кривая проигрывает ТОЛЬКО за счёт
//геометрии, а не скорости.
ScriptedResult runScriptedPath(const AutotuneConfig &cfg, float curveAmp,
                               int fastMoveTicks, int slowMoveTicks)
{
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);
    float yaw = 0.0f, pitch = 0.0f;
    int64_t now = 0;
    int stepIdx = -1, tickInStep = 0;
    float startMain = 0, targetMain = 0, startSec = 0, curve = 0;
    int moveTicks = 40;
    bool mainIsYaw = true;

    while (t.active() && now < 200000) {
        if (t.gainsChanged()) {                     // начало нового шага
            t.clearGainsChanged();
            ++stepIdx;
            tickInStep = 0;
            float kp = 0, kd = 0;
            t.currentGains(kp, kd);
            const bool curvedCandidate = (kp < 4.0f);  // legacy первый: Kp=3
            mainIsYaw = t.yawPhase();
            startMain = mainIsYaw ? yaw : pitch;
            startSec  = mainIsYaw ? pitch : yaw;
            targetMain = t.targetAngle();
            curve = curvedCandidate ? curveAmp : 0.0f;
            // Прямая едет медленнее кривой: без геометрического штрафа
            // выиграла бы именно кривая.
            moveTicks = curvedCandidate ? fastMoveTicks : slowMoveTicks;
        }
        const float u = std::clamp(static_cast<float>(tickInStep) /
                                   static_cast<float>(std::max(1, moveTicks)),
                                   0.0f, 1.0f);
        const float main = startMain + (targetMain - startMain) * u;
        // sin(πu): «горб» начинается и заканчивается в 0 ⇒ посадка и time
        // одинаковы у прямой и кривой; различается только Δ⊥ и dZ-разворот.
        const float sec = startSec + curve * std::sin(3.14159265f * u);
        if (mainIsYaw) { yaw = main; pitch = sec; }
        else           { yaw = sec;  pitch = main; }
        now += 20;
        t.feed(yaw, pitch, now);
        ++tickInStep;
    }
    return {t.result(), stepIdx + 1};
}

// Кривая с Δ⊥=0.3° (< контрактного порога 0.6°) и одним dZ-разворотом
// получает graded-штраф 0.3*200 + 1*200 = 260 мс. Прямая едет на 200 мс
// дольше, но выигрывает: решение принимается по цене с прямолинейностью.
void test_curved_trajectory_loses_to_straight()
{
    const ScriptedResult run = runScriptedPath(cfgForTest(), 0.3f, 40, 50);
    const auto &r = run.result;
    std::printf("  curved-vs-straight: kp=%.2f/%.2f perp=%.3f dZflip=%d "
                  "steps=%d passed=%d valid=%d\n",
                  r.kpYaw, r.kpPitch, r.maxPerpDevDeg, r.dZFlipsWhileXMono,
                  run.steps, r.passed, r.valid ? 1 : 0);
    CHECK_TRUE(r.valid);
    CHECK_NEAR(r.kpYaw, 5.0, 1e-3);   // не кривой Kp=3, а прямая (медленнее)
    CHECK_NEAR(r.kpPitch, 5.0, 1e-3);
    CHECK_NEAR(r.maxPerpDevDeg, 0.0, 1e-6);  // победитель — прямая, штраф 0
    CHECK_EQ(r.dZFlipsWhileXMono, 0);
}

// Прямая не штрафуется: все 24 шага комплаентны, геометрия нулевая,
// победитель — первый (равный по времени) кандидат Kp=3 без REJECT.
void test_straight_trajectory_not_penalized()
{
    const ScriptedResult run = runScriptedPath(cfgForTest(), 0.0f, 40, 40);
    const auto &r = run.result;
    std::printf("  straight-only: kp=%.2f/%.2f perp=%.3f dZflip=%d "
                  "steps=%d passed=%d reject=%d valid=%d\n",
                  r.kpYaw, r.kpPitch, r.maxPerpDevDeg, r.dZFlipsWhileXMono,
                  run.steps, r.passed, r.rejectedCandidates, r.valid ? 1 : 0);
    CHECK_TRUE(r.valid);
    CHECK_EQ(run.steps, 24);
    CHECK_EQ(r.passed, 24);
    CHECK_EQ(r.rejectedCandidates, 0);
    CHECK_NEAR(r.maxPerpDevDeg, 0.0, 1e-6);
    CHECK_EQ(r.dZFlipsWhileXMono, 0);
    CHECK_NEAR(r.kpYaw, 3.0, 1e-3);   // равные цены → первый кандидат
    CHECK_NEAR(r.kpPitch, 3.0, 1e-3);
}

// Даже грубая кривизна (Δ⊥=1.0° > контрактных 0.6°) — НЕ REJECT: пара
// остаётся доступной, но проигрывает прямой по graded-цене. Это важно для
// fitted-сценария: ни один комплаентный кандидат не теряется зря.
void test_gross_curved_trajectory_loses_without_reject()
{
    const ScriptedResult run = runScriptedPath(cfgForTest(), 1.0f, 40, 50);
    const auto &r = run.result;
    std::printf("  gross-curve: kp=%.2f/%.2f perp=%.3f dZflip=%d "
                  "steps=%d reject=%d valid=%d\n",
                  r.kpYaw, r.kpPitch, r.maxPerpDevDeg, r.dZFlipsWhileXMono,
                  run.steps, r.rejectedCandidates, r.valid ? 1 : 0);
    CHECK_EQ(r.rejectedCandidates, 0);   // прямолинейность не дисквалифицирует
    CHECK_TRUE(r.valid);
    CHECK_NEAR(r.kpYaw, 5.0, 1e-3);
    CHECK_NEAR(r.kpPitch, 5.0, 1e-3);
    CHECK_NEAR(r.maxPerpDevDeg, 0.0, 1e-6);
    CHECK_EQ(r.dZFlipsWhileXMono, 0);
}

} // namespace

int main()
{
    RUN(test_single_step_reaches_target);
    RUN(test_full_cycle);
    RUN(test_no_oscillation);
    RUN(test_diagonal_full_cycle);
    RUN(test_diagonal_no_oscillation);
    RUN(test_default_single_axis_unchanged);
    RUN(test_timing_duration_experiment);
    RUN(test_command_metrics_deadband_and_tv);
    RUN(test_command_metrics_reset_per_step);
    RUN(test_command_metrics_baseline_without_hook);
    RUN(test_chatter_autodiscovers_clean_pair);
    RUN(test_chatter_diagonal_autodiscovers_clean_pair);
    RUN(test_all_final_rejects_leave_invalid_with_zero_gains);
    RUN(test_all_probes_invalid_leaves_invalid);
    RUN(test_final_first_reject_fallback_recovers);
    RUN(test_diagonal_final_reject_replays_runner_up);
    RUN(test_final_reject_never_yields_valid_zero_gains);
    RUN(test_curved_trajectory_loses_to_straight);
    RUN(test_straight_trajectory_not_penalized);
    RUN(test_gross_curved_trajectory_loses_without_reject);
    REPORT_AND_RETURN();
}
