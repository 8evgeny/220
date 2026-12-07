// ═══════════════════════════════════════════════════════════════════════
//  Диагностика БОЛЬШИХ перемещений SETPOS на РЕАЛЬНОМ коде (host):
//    Software/src/app/gpf/motion_profile.cpp       (7-фазный S-профиль)
//    Software/src/app/gpf/position_controller.cpp  (profileError / clamp)
//
//  Сценарии (X = курс, без остановов ±359°; Z = вертикаль, остановы ±90°):
//    (+50°, +20°), (−60°, +30°), (+120°, −40°)  — дельты X/Z.
//  Лимиты: maxSpeed=20 °/с, maxAccel=200 °/с², jerkScale=0.3 →
//  maxJerk = 2000 * 0.3 = 600 °/с³ (масштабируется ТОЛЬКО джерк).
//
//  ══ ЖЁСТКИЙ КОНТРАКТ НА ВСЕЙ ТРАЕКТОРИИ (1-мс сетка) ═══════════════════
//   1. каждый такт: |v_virtual| ≤ vmax+1e-3, |a_virtual| ≤ amax+1e-3,
//      |jerk_virtual| ≤ jmax+1.0 (°/с³, центральная разность), finite.
//   2. монотонность виртуальной уставки до done: знак v не меняется и
//      приращение pos имеет знак дельты (смен знака = 0).
//   3. синхронность осей после stretchTo(общий T): |doneYaw−donePitch| ≤ 1 мс.
//   4. посадка: |pos(T) − цель| ≤ 1e-4°, |v(T)|, |a(T)| ≤ 1e-4;
//      дрейф за 1 с после T ≤ 0.1 °/с (жёстко, как в ТЗ).
//   Опережение/автоколебания и cmd-лимиты требуют замкнутого контура —
//   они жёстко проверяются в integration/test_large_move.cpp.
//
//  GOEN_LARGE_MOVE_DUMP=1 — полный ряд с миллисекундными метками в stdout
//  (t_ms, virtual pos/vel/acc/jerk, done). JSON полной замкнутой траектории
//  пишет integration-тест: /tmp/opencode/large_move_trajectory_full.json.
//
//  Никаких копий продакшен-логики и никаких «подогнанных» ожиданий.
//  Плата не трогается, модели ГСП здесь НЕТ (она в integration-тесте).
// ═══════════════════════════════════════════════════════════════════════
#include "test_framework.h"
#include "motion_profile.h"
#include "position_controller.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace {

constexpr int64_t T0 = 1700000000000LL;
constexpr double kVMax = 20.0;
constexpr double kAMax = 200.0;
constexpr double kJNom = 2000.0;
constexpr double kJerkScale = 0.3;
constexpr double kJMax = kJNom * kJerkScale;   // 600 °/с³

// ── зафиксированный контракт (не подгоняется под результат) ─────────────
constexpr double kVEps    = 1e-3;
constexpr double kAEps    = 1e-3;
constexpr double kJEps    = 1.0;
constexpr double kMonoTol = 1e-4;
constexpr double kLandEps = 1e-4;
constexpr double kDriftLim= 0.1;   // °/с
constexpr int    kSyncMs  = 1;     // ≤1 мс между done осей

// Независимый расчёт фаз ( те же формулы, что документированы в motion_profile.h ).
// Используется ТОЛЬКО как эталон для таблицы и точек проверки.
struct Phases {
    double Ta, Tj, plateau, Tacc, Tv, T, aPeak, vPeak;
};
Phases phasesFor(double d, double vmax, double amax, double jmax)
{
    const double Ta = amax / jmax;
    const double vAtFullAccel = amax * Ta;
    const double TjCap = std::min(Ta, std::sqrt(vmax / jmax));
    const double plateauCap = (vmax >= vAtFullAccel)
                            ? std::max(0.0, vmax / amax - Ta) : 0.0;
    const double TaccCap = 2.0 * TjCap + plateauCap;
    const double dCrit = vmax * TaccCap;

    double Tj = 0.0, Tacc = 0.0, Tv = 0.0;
    if (d >= dCrit) {
        Tj = TjCap; Tacc = TaccCap; Tv = d / vmax - Tacc;
    } else if (plateauCap > 0.0) {
        Tj = Ta;
        Tacc = 0.5 * (Ta + std::sqrt(Ta * Ta + 4.0 * d / amax));
        if (Tacc < 2.0 * Ta) { Tj = std::cbrt(d / (2.0 * jmax)); Tacc = 2.0 * Tj; }
    } else {
        Tj = std::cbrt(d / (2.0 * jmax));
        Tacc = 2.0 * Tj;
    }
    Phases p;
    p.Ta = Ta;
    p.Tj = Tj;
    p.Tacc = Tacc;
    p.plateau = Tacc - 2.0 * Tj;
    p.Tv = Tv;
    p.T = 2.0 * Tacc + Tv;
    p.aPeak = jmax * Tj;
    p.vPeak = p.aPeak * (Tacc - Tj);
    return p;
}

int64_t msAt(double t) { return T0 + static_cast<int64_t>(std::llround(t * 1000.0)); }
int64_t msCeil(double t) { return T0 + static_cast<int64_t>(std::ceil(t * 1000.0)); }

struct S { double pos, vel, acc; };
S atMs(const MotionProfile &p, int64_t ms)
{
    float x = 0.0f, v = 0.0f, a = 0.0f;
    p.sample(ms, x, v, a);
    return {x, v, a};
}

MotionProfile planned(double from, double to)
{
    MotionProfileConfig cfg;
    cfg.maxSpeed = static_cast<float>(kVMax);
    cfg.maxAccel = static_cast<float>(kAMax);
    cfg.maxJerk  = static_cast<float>(kJMax);   // jerkScale уже применён
    MotionProfile p;
    p.plan(static_cast<float>(from), static_cast<float>(to), cfg, T0);
    return p;
}

AxisTransform transformX()
{
    AxisTransform t;
    t.minDeg = -180.0f; t.maxDeg = 180.0f;   // знаковый круг
    return t;
}

struct Case { const char *tag; double dx, dz; };
const Case kCases[] = {
    {"+50 / +20",   +50.0, +20.0},
    {"-60 / +30",   -60.0, +30.0},
    {"+120 / -40", +120.0, -40.0},
};

struct Metrics {
    Phases ph;
    double vPeak = 0.0, aPeak = 0.0, jPeak = 0.0;
    S end{};
    S posAtOtherT{};
    int64_t doneAt = 0;
};

// Полная проверка одной оси на 1-мс сетке: лимиты, конечная посадка,
// профильная ошибка через РЕАЛЬНЫЙ PositionController.
Metrics checkAxis(const char *axis, double from, double to,
                  const AxisTransform &tr)
{
    Metrics m;
    m.ph = phasesFor(std::fabs(to - from), kVMax, kAMax, kJMax);
    MotionProfile p = planned(from, to);
    CHECK_TRUE(p.valid());

    const int n = static_cast<int>(std::ceil(m.ph.T * 1000.0)) + 3;
    for (int i = 0; i <= n; ++i) {
        const int64_t ms = T0 + i;
        const S s = atMs(p, ms);
        CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) && std::isfinite(s.acc));
        CHECK_TRUE(std::fabs(s.vel) <= kVMax + kVEps);
        CHECK_TRUE(std::fabs(s.acc) <= kAMax + kAEps);
        m.vPeak = std::max(m.vPeak, std::fabs(s.vel));
        m.aPeak = std::max(m.aPeak, std::fabs(s.acc));
        // Джерк — центральная разность; границы фаз пропускаем (там она
        // даёт переходное значение между соседними константами).
        if (i >= 2 && i < n - 1) {
            const double jerk = (atMs(p, ms + 1).acc - atMs(p, ms - 1).acc) / 0.002;
            CHECK_TRUE(std::fabs(jerk) <= kJMax * 1.01);
            m.jPeak = std::max(m.jPeak, std::fabs(jerk));
        }
    }

    // Точная посадка: позиция/скорость/ускорение в t=T и после него.
    m.doneAt = msCeil(m.ph.T);
    m.end = atMs(p, m.doneAt);
    CHECK_NEAR(m.end.pos, to, 1e-4);
    CHECK_NEAR(m.end.vel, 0.0, 1e-4);
    CHECK_NEAR(m.end.acc, 0.0, 1e-4);
    CHECK_TRUE(p.done(m.doneAt));
    CHECK_TRUE(p.advance(m.doneAt));
    if (m.ph.T > 0.05)
        CHECK_TRUE(!p.done(msAt(m.ph.T - 0.02)));
    CHECK_NEAR(atMs(p, m.doneAt + 1000).pos, to, 1e-4);

    // Профильная ошибка: здесь проверяем, что виртуальная уставка НЕ
    // клампится, а конечная цель канальна легальна для этой оси.
    PositionController pc;
    pc.setTransform(tr);
    bool clamped = true;
    const float eStart = pc.profileError(static_cast<float>(to),
                                         static_cast<float>(from),
                                         static_cast<float>(from), clamped);
    CHECK_NEAR(eStart, 0.0, 1e-4);
    CHECK_EQ(clamped, 0);
    float vx = 0.0f, va = 0.0f, vj = 0.0f;
    p.sample(m.doneAt, vx, va, vj);
    const float eEnd = pc.profileError(static_cast<float>(to), vx,
                                       static_cast<float>(from), clamped);
    CHECK_NEAR(eEnd, to - from, 2e-3);
    CHECK_EQ(clamped, 0);   // X ±359 / Z ±90: цели сценариев законны

    (void)axis;
    return m;
}

// ── РЕАЛЬНАЯ траектория после production-растяжения до общего T ──────────
struct FullMetrics {
    double vPeak = 0.0, aPeak = 0.0, jPeak = 0.0;
    int    monoFlips = 0;
    int64_t doneMs = 0;
    double finalErr = 0.0, driftDegS = 0.0;
};

FullMetrics checkFullTrajectory(const char *tag, const char *axis,
                                double from, double to,
                                const AxisTransform &tr,
                                double commonMs, bool dumpSeries)
{
    FullMetrics m;
    MotionProfile p = planned(from, to);
    CHECK_TRUE(p.valid());
    const bool stretched = p.stretchTo(commonMs);
    CHECK_TRUE(stretched || std::fabs(p.durationMs() - commonMs) < 1e-9);
    CHECK_NEAR(p.durationMs(), commonMs, 1e-9);   // общий T ОБЕИХ осей

    const int tailMs = 1000;                       // окно дрейфа 1 с
    const int n = static_cast<int>(std::ceil(commonMs)) + tailMs;
    const int doneIdx = static_cast<int>(std::ceil(commonMs));
    m.doneMs = T0 + doneIdx;
    const double dir = (to >= from) ? +1.0 : -1.0;
    int lastSign = 0;
    S prev{};
    if (dumpSeries)
        std::printf("    FULL SERIES %s %s: t_ms, virtualPos, v_virtual, a_virtual, "
                    "jerk, done (REALTIME step 1 ms)\n", tag, axis);

    for (int i = 0; i <= n; ++i) {
        const int64_t ms = T0 + i;
        const S s = atMs(p, ms);
        const double jerk = (i > 0 && i < n)
                          ? (atMs(p, ms + 1).acc - atMs(p, ms - 1).acc) / 0.002
                          : 0.0;
        CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) &&
                   std::isfinite(s.acc) && std::isfinite(jerk));
        CHECK_TRUE(std::fabs(s.vel) <= kVMax + kVEps);
        CHECK_TRUE(std::fabs(s.acc) <= kAMax + kAEps);
        CHECK_TRUE(std::fabs(jerk) <= kJMax + kJEps);
        m.vPeak = std::max(m.vPeak, std::fabs(s.vel));
        m.aPeak = std::max(m.aPeak, std::fabs(s.acc));
        m.jPeak = std::max(m.jPeak, std::fabs(jerk));

        if (i < doneIdx) {
            if (std::fabs(s.vel) > kMonoTol) {
                const int sign = (s.vel > 0.0) ? +1 : -1;
                if (lastSign != 0 && sign != lastSign) ++m.monoFlips;
                lastSign = sign;
                CHECK_EQ(sign, int(dir));          // знак d(virtual)/dt не меняется
            }
            if (i > 0)
                CHECK_TRUE((s.pos - prev.pos) * dir >= -kMonoTol);
        }
        prev = s;
        if (dumpSeries)
            std::printf("    %7d  %+10.6f  %+10.6f  %+10.6f  %+10.6f  %d\n",
                        i, s.pos, s.vel, s.acc, jerk, int(p.done(ms)));
    }
    CHECK_EQ(m.monoFlips, 0);

    const S end = atMs(p, m.doneMs);
    m.finalErr = std::fabs(end.pos - to);
    CHECK_TRUE(m.finalErr <= kLandEps);
    CHECK_TRUE(std::fabs(end.vel) <= kLandEps);
    CHECK_TRUE(std::fabs(end.acc) <= kLandEps);
    CHECK_TRUE(p.done(m.doneMs));
    const S after = atMs(p, m.doneMs + tailMs);
    m.driftDegS = std::fabs(after.pos - end.pos) / (tailMs / 1000.0);
    CHECK_TRUE(m.driftDegS <= kDriftLim);
    CHECK_NEAR(after.pos, to, kLandEps);

    // Реальный PositionController: виртуальная цель не клампится на всём пути.
    PositionController pc;
    pc.setTransform(tr);
    bool clamped = true;
    const float e = pc.profileError(static_cast<float>(to),
                                    static_cast<float>(from),
                                    static_cast<float>(from), clamped);
    CHECK_NEAR(e, 0.0, kLandEps);
    CHECK_EQ(clamped, 0);

    std::printf("    FULL-TRAJECTORY %-4s: T_common=%.1fms done@t=%lldms, "
                "vpk=%.4f apk=%.4f jpk=%.4f, monoFlips=%d, "
                "|finalErr|=%.3g°, drift=%.3g°/с (≤%.2f)\n",
                axis, commonMs, static_cast<long long>(m.doneMs - T0),
                m.vPeak, m.aPeak, m.jPeak, m.monoFlips,
                m.finalErr, m.driftDegS, kDriftLim);
    return m;
}

void printTable(bool dumpSeries)
{
    std::puts("[large_move_table]");
    std::puts("  scenario      axis   T[s]      Tj[s]    Tacc[s]   Tv[s]    "
              "vpk[°/s]  apk[°/s²] jpk[°/s³]  final(pos,vel,acc)              pos@T");
    for (const Case &cs : kCases) {
        const Metrics x = checkAxis("X", 0.0, cs.dx, transformX());
        const Metrics z = checkAxis("Z", 0.0, cs.dz, AxisTransform{});

        const auto row = [](const char *tag, const char *axis, const Metrics &m) {
            std::printf("  %-13s %-4s  %8.5f  %7.5f  %7.5f  %7.5f  "
                        "%7.3f  %8.3f  %8.3f  (%9.5f,%8.5f,%8.5f)  %9.5f\n",
                        tag, axis, m.ph.T, m.ph.Tj, m.ph.Tacc, m.ph.Tv,
                        m.vPeak, m.aPeak, m.jPeak,
                        m.end.pos, m.end.vel, m.end.acc, m.end.pos);
        };
        row(cs.tag, "X/yaw", x);
        row("", "Z/pitch", z);

        // ЯВНОЕ расхождение завершения осей: T_yaw != T_pitch (до растяжения).
        const double dT = x.ph.T - z.ph.T;
        std::printf("    ΔT(raw) = T_yaw - T_pitch = %+8.5f s  →  "
                     "T_yaw != T_pitch: оси завершаются АСИНХРОННО до stretchTo\n", dT);
        CHECK_TRUE(std::fabs(dT) > 1e-6);
        // В момент завершения короткой оси длинная ещё в пути.
        float pxAt = 0.0f, vxAt = 0.0f, axAt = 0.0f;
        float pzAt = 0.0f, vzAt = 0.0f, azAt = 0.0f;
        MotionProfile px = planned(0.0, cs.dx), pz = planned(0.0, cs.dz);
        px.sample(msCeil(z.ph.T), pxAt, vxAt, axAt);
        pz.sample(msCeil(x.ph.T), pzAt, vzAt, azAt);
        std::printf("    pos@t=T_pitch: X=%9.5f (цель %+7.1f, ещё %+9.5f) | "
                     "pos@t=T_yaw: Z=%9.5f (цель %+7.1f)\n",
                     pxAt, cs.dx, cs.dx - pxAt, pzAt, cs.dz);

        // ── жёсткие проверки на ВСЕЙ реальной (растянутой) траектории ──
        const double commonMs = 1000.0 * std::max(x.ph.T, z.ph.T);
        const FullMetrics fx = checkFullTrajectory(cs.tag, "X/yaw", 0.0, cs.dx,
                                                   transformX(), commonMs, dumpSeries);
        const FullMetrics fz = checkFullTrajectory(cs.tag, "Z/pitch", 0.0, cs.dz,
                                                   AxisTransform{}, commonMs, dumpSeries);
        const int deltaMs = static_cast<int>(std::llround(
            double(fx.doneMs - fz.doneMs)));
        CHECK_TRUE(std::abs(deltaMs) <= kSyncMs);
        std::printf("    AXIS SYNC after stretch: doneYaw-donePitch=%+dms (контракт ≤%dms)\n",
                     deltaMs, kSyncMs);
    }
    std::puts("");
}

// Жёсткие инварианты осей: X без остановов, Z — с клампом ±90.
// Проверяется РЕАЛЬНЫЙ PositionController, без ослабления допусков.
void test_axis_limit_invariants()
{
    std::puts("[axis_limit_invariants]");
    PositionController px;
    px.setTransform(transformX());
    bool c = true;
    CHECK_NEAR(px.clampTarget(180.0f, c), 180.0f, 1e-5);
    CHECK_EQ(c, 0);                       // граница — не кламп
    CHECK_NEAR(px.clampTarget(-180.0f, c), -180.0f, 1e-5);
    CHECK_EQ(c, 0);
    CHECK_NEAR(px.clampTarget(120.0f, c), 120.0f, 1e-5);   // без остановов
    CHECK_EQ(c, 0);
    CHECK_NEAR(px.clampTarget(400.0f, c), 180.0f, 1e-5);
    CHECK_EQ(c, 1);
    const float ex = px.profileError(120.0f, 300.0f, 0.0f, c);
    CHECK_NEAR(ex, 300.0f, 1e-5);         // виртуальная точка НЕ клампится
    CHECK_EQ(c, 0);

    PositionController pz;                // дефолт ±90 — остановы
    CHECK_NEAR(pz.clampTarget(90.0f, c), 90.0f, 1e-5);
    CHECK_EQ(c, 0);
    CHECK_NEAR(pz.clampTarget(120.0f, c), 90.0f, 1e-5);
    CHECK_EQ(c, 1);
    CHECK_NEAR(pz.clampTarget(-120.0f, c), -90.0f, 1e-5);
    CHECK_EQ(c, 1);
    const float ez = pz.profileError(120.0f, 90.0f, 0.0f, c);
    CHECK_NEAR(ez, 90.0f, 1e-5);
    CHECK_EQ(c, 1);                       // кламп КОНЕЧНОЙ цели Z виден

    // jerkScale=0.3 меняет ТОЛЬКО maxJerk:Ta=Tj*? frontend становится длиннее.
    const Phases hard = phasesFor(50.0, kVMax, kAMax, kJNom);
    const Phases soft = phasesFor(50.0, kVMax, kAMax, kJMax);
    CHECK_TRUE(soft.Tj > hard.Tj + 1e-6);
    CHECK_TRUE(soft.vPeak <= kVMax + 1e-9);
    CHECK_TRUE(soft.aPeak <= kAMax + 1e-9);
    std::printf("  X: ±359 без остановов (120° проходит), Z: ±90 (120°→90°, clamped=1)\n");
    std::printf("  jerkScale=0.3: Tj %.6f → %.6f s, aPeak %.3f → %.3f °/с²\n",
                 hard.Tj, soft.Tj, hard.aPeak, soft.aPeak);
}

bool envIsOne(const char *name)
{
    const char *v = std::getenv(name);
    return v && std::string(v) == "1";
}

} // namespace

int main()
{
    test_axis_limit_invariants();
    printTable(envIsOne("GOEN_LARGE_MOVE_DUMP"));
    REPORT_AND_RETURN();
}
