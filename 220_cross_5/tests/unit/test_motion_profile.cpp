// ═══════════════════════════════════════════════════════════════════════
//  Deterministic tests for the REAL MotionProfile class: jerk-limited
//  7-phase S-curve (jerk+ / const accel / jerk− / cruise / jerk− /
//  const decel / jerk+), with 5- and 4-phase degenerations.
//
//  Phase times are computed here INDEPENDENTLY from the documented
//  formulas, then checked against samples of the production class.
// ═══════════════════════════════════════════════════════════════════════
#include "test_framework.h"
#include "motion_profile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

constexpr int64_t T0 = 1700000000000LL;   // realistic epoch-ms start

struct Phases {
    double Ta;        // amax / jmax
    double Tj;        // one jerk ramp
    double plateau;   // constant acceleration time (0 for 4/5-phase)
    double Tacc;      // full acceleration time
    double Tv;        // cruise time
    double T;         // total time
    double aPeak;
    double vPeak;
};

// Independent reference calculation of the phase schedule.
Phases phasesFor(double d, double vmax, double amax, double jmax)
{
    const double Ta = amax / jmax;
    const double vAtFullAccel = amax * Ta;
    const double TjCap = std::min(Ta, std::sqrt(vmax / jmax));
    const double plateauCap = (vmax >= vAtFullAccel)
                            ? std::max(0.0, vmax / amax - Ta) : 0.0;
    const double TaccCap = 2.0 * TjCap + plateauCap;
    const double dCrit = vmax * TaccCap;

    double Tj = 0, Tacc = 0, Tv = 0;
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
// Analytic landing time is generally fractional in ms: round upward so the
// sample is guaranteed to be at/after the exact end of the profile.
int64_t msCeil(double t) { return T0 + static_cast<int64_t>(std::ceil(t * 1000.0)); }

struct S { double pos, vel, acc; };

S atMs(const MotionProfile &p, int64_t ms)
{
    float x = 0.0f, v = 0.0f, a = 0.0f;
    p.sample(ms, x, v, a);
    return {x, v, a};
}

S at(const MotionProfile &p, double t) { return atMs(p, msAt(t)); }
S atEnd(const MotionProfile &p, double t) { return atMs(p, msCeil(t)); }

MotionProfile planned(double from, double to, double vmax, double amax, double jmax)
{
    MotionProfile p;
    MotionProfileConfig cfg;
    cfg.maxSpeed = static_cast<float>(vmax);
    cfg.maxAccel = static_cast<float>(amax);
    cfg.maxJerk  = static_cast<float>(jmax);
    p.plan(static_cast<float>(from), static_cast<float>(to), cfg, T0);
    return p;
}

void printPhases(const char *name, double from, double to,
                 double vmax, double amax, double jmax)
{
    const double d = std::fabs(to - from);
    const Phases p = phasesFor(d, vmax, amax, jmax);
    const char *kind = (p.Tv > 0.0 && p.plateau > 0.0) ? "7-phase (cruise+plateau)"
                     : (p.Tv > 0.0) ? "5-phase (cruise, no plateau)"
                     : (p.plateau > 0.0) ? "5-phase (no cruise)"
                                         : "4-phase (no plateau/cruise)";
    std::printf("  %-26s d=%-7g Ta=%.6f Tj=%.6f plateau=%.6f "
                "Tv=%.6f T=%.6f vPeak=%.4f aPeak=%.4f  %s\n",
                name, d, p.Ta, p.Tj, p.plateau, p.Tv, p.T,
                p.vPeak, p.aPeak, kind);
}

void test_phase_table()
{
    std::puts("[phase_table]");
    std::puts("  case                       distance  phase times [s]");
    printPhases("10deg v20/a200/j2000", 0, 10, 20, 200, 2000);
    printPhases("10deg v30/a200/j2000", 0, 10, 30, 200, 2000);
    printPhases("5deg  v30/a200/j2000", 0,  5, 30, 200, 2000);
    printPhases("2deg  v30/a200/j2000", 0,  2, 30, 200, 2000);
    printPhases("0.01deg v20/a200/j2000", 0, 0.01, 20, 200, 2000);
    printPhases("2deg  v5/a200/j2000", 0, 2, 5, 200, 2000);
    std::puts("");
}

// ── 1. Seven phases with a real cruise AND a const-accel plateau ────────
void test_seven_phase_cruise()
{
    std::puts("[seven_phase_cruise]");
    const Phases p = phasesFor(10.0, 30.0, 200.0, 2000.0);
    CHECK_NEAR(p.Tj, 0.1, 1e-12);
    CHECK_NEAR(p.plateau, 0.05, 1e-12);
    CHECK_NEAR(p.Tacc, 0.25, 1e-12);
    CHECK_NEAR(p.Tv, 10.0 / 30.0 - 0.25, 1e-12);
    CHECK_NEAR(p.T, 10.0 / 30.0 + 0.25, 1e-12);
    CHECK_NEAR(p.vPeak, 30.0, 1e-12);
    CHECK_NEAR(p.aPeak, 200.0, 1e-12);

    MotionProfile prof = planned(0, 10, 30, 200, 2000);
    CHECK_TRUE(prof.valid());
    CHECK_TRUE(!prof.done(T0));
    CHECK_TRUE(!prof.advance(msAt(p.T * 0.5)));

    const S s0 = at(prof, 0.0);
    CHECK_NEAR(s0.pos, 0.0, 1e-6);
    CHECK_NEAR(s0.vel, 0.0, 1e-6);
    CHECK_NEAR(s0.acc, 0.0, 1e-6);

    const S sJerk = at(prof, 0.5 * p.Tj);
    CHECK_NEAR(sJerk.acc, 2000.0 * 0.05, 1e-3);
    CHECK_NEAR(sJerk.vel, 0.5 * 2000.0 * 0.05 * 0.05, 1e-3);
    CHECK_NEAR(sJerk.pos, 2000.0 * std::pow(0.05, 3) / 6.0, 1e-4);

    const S sAccEnd = at(prof, p.Tj);
    CHECK_NEAR(sAccEnd.acc, 200.0, 1e-3);
    CHECK_NEAR(sAccEnd.vel, 10.0, 1e-3);
    CHECK_NEAR(sAccEnd.pos, 2000.0 * std::pow(0.1, 3) / 6.0, 1e-4);

    const S sPlateau = at(prof, p.Tj + 0.5 * p.plateau);
    CHECK_NEAR(sPlateau.acc, 200.0, 1e-3);
    CHECK_NEAR(sPlateau.vel, 15.0, 1e-3);

    const S sAccFinish = at(prof, p.Tacc);
    CHECK_NEAR(sAccFinish.acc, 0.0, 1e-3);
    CHECK_NEAR(sAccFinish.vel, 30.0, 1e-3);
    CHECK_NEAR(sAccFinish.pos, 0.5 * 30.0 * 0.25, 1e-4);

    const S sCruise = at(prof, p.Tacc + 0.5 * p.Tv);
    CHECK_NEAR(sCruise.acc, 0.0, 1e-6);
    CHECK_NEAR(sCruise.vel, 30.0, 1e-4);
    // Cruise midpoint falls on a fractional millisecond (±0.5 ms sampling).
    CHECK_NEAR(sCruise.pos, 5.0, 0.02);

    const S sDecelPlateau = at(prof, p.T - p.Tj - 0.5 * p.plateau);
    CHECK_NEAR(sDecelPlateau.acc, -200.0, 1e-3);

    const S sDecelJerk = at(prof, p.T - p.Tj);
    CHECK_NEAR(sDecelJerk.acc, -200.0, 1e-3);
    CHECK_NEAR(sDecelJerk.vel, 10.0, 0.1);
    CHECK_NEAR(sDecelJerk.pos, 10.0 - 2000.0 * std::pow(0.1, 3) / 6.0, 0.02);

    const S sEnd = atEnd(prof, p.T);
    CHECK_NEAR(sEnd.pos, 10.0, 1e-5);
    CHECK_NEAR(sEnd.vel, 0.0, 1e-5);
    CHECK_NEAR(sEnd.acc, 0.0, 1e-5);
    CHECK_TRUE(prof.advance(msCeil(p.T)));
    CHECK_TRUE(prof.done(msCeil(p.T)));
}

// ── 2. Triangle: cruise disappears, const-accel plateau survives ────────
void test_triangle_no_cruise()
{
    std::puts("[triangle_no_cruise]");
    const Phases p = phasesFor(5.0, 30.0, 200.0, 2000.0);
    CHECK_TRUE(p.Tv == 0.0);
    CHECK_TRUE(p.plateau > 0.0);
    CHECK_TRUE(p.vPeak < 30.0);
    CHECK_NEAR(p.Tj, 0.1, 1e-12);
    CHECK_NEAR(p.Tacc, 0.5 * (0.1 + std::sqrt(0.01 + 4.0 * 5.0 / 200.0)), 1e-12);

    MotionProfile prof = planned(0, 5, 30, 200, 2000);
    const S sMid = at(prof, 0.5 * p.T);
    CHECK_NEAR(sMid.pos, 2.5, 0.01);
    CHECK_NEAR(sMid.vel, p.vPeak, 1e-3);
    CHECK_NEAR(sMid.acc, 0.0, 0.5);

    const S sAcc = at(prof, p.Tj + 0.5 * p.plateau);
    CHECK_NEAR(sAcc.acc, 200.0, 1e-3);
    const S sDec = at(prof, p.T - p.Tj - 0.5 * p.plateau);
    CHECK_NEAR(sDec.acc, -200.0, 1e-3);
    const S sEnd = atEnd(prof, p.T);
    CHECK_NEAR(sEnd.pos, 5.0, 1e-5);
    CHECK_NEAR(sEnd.vel, 0.0, 1e-5);
    CHECK_NEAR(sEnd.acc, 0.0, 1e-5);
}

// ── 3. Pure 4-phase: acceleration never reaches amax ─────────────────────
void test_four_phase_and_very_short()
{
    std::puts("[four_phase_and_very_short]");
    const double distances[] = {1e-3, 0.01, 0.1, 1.0, 2.0};
    for (double d : distances) {
        const Phases p = phasesFor(d, 30.0, 200.0, 2000.0);
        CHECK_TRUE(p.T > 0.0 && std::isfinite(p.T));
        CHECK_TRUE(p.Tj <= p.Ta + 1e-12);
        CHECK_TRUE(p.Tj > 0.0);
        CHECK_TRUE(p.Tv == 0.0);
        CHECK_TRUE(p.plateau == 0.0);
        CHECK_TRUE(p.aPeak <= 200.0 + 1e-9);
        CHECK_TRUE(p.vPeak <= 30.0 + 1e-9);
        MotionProfile prof = planned(0, d, 30, 200, 2000);
        const S sMid = at(prof, 0.5 * p.T);
        CHECK_TRUE(std::isfinite(sMid.pos) && std::isfinite(sMid.vel) &&
                   std::isfinite(sMid.acc));
        const S sEnd = atEnd(prof, p.T);
        CHECK_NEAR(sEnd.pos, d, 1e-5);
        CHECK_NEAR(sEnd.vel, 0.0, 1e-5);
        CHECK_NEAR(sEnd.acc, 0.0, 1e-5);
    }
    // Velocity-limited configuration: vmax < amax²/jmax ⇒ cruise exists,
    // but there is no const-accel plateau.
    const Phases vp = phasesFor(2.0, 5.0, 200.0, 2000.0);
    CHECK_NEAR(vp.Tj, std::sqrt(5.0 / 2000.0), 1e-12);
    CHECK_NEAR(vp.plateau, 0.0, 1e-12);
    CHECK_TRUE(vp.Tv > 0.0);
    CHECK_NEAR(vp.vPeak, 5.0, 1e-12);
    MotionProfile vpProf = planned(0, 2, 5, 200, 2000);
    CHECK_NEAR(at(vpProf, vp.Tacc + 0.5 * vp.Tv).pos, 1.0, 1e-4);
}

// ── 4. Sign symmetry (absolute start/target are preserved) ───────────────
void test_sign_symmetry()
{
    std::puts("[sign_symmetry]");
    const struct Case { double from, to; } cases[] = {
        {0.0, 10.0}, {5.0, 25.0}, {0.0, 2.0}, {100.0, 88.0}
    };
    for (const Case &cs : cases) {
        MotionProfile up = planned(cs.from, cs.to, 30, 200, 2000);
        MotionProfile down = planned(-cs.from, -cs.to, 30, 200, 2000);
        const Phases p = phasesFor(std::fabs(cs.to - cs.from), 30, 200, 2000);
        for (int n = 0; n <= 40; ++n) {
            const double t = p.T * n / 40.0;
            const S a = at(up, t), b = at(down, t);
            CHECK_NEAR(b.pos, -a.pos, 1e-4);
            CHECK_NEAR(b.vel, -a.vel, 1e-4);
            CHECK_NEAR(b.acc, -a.acc, 1e-4);
        }
        CHECK_NEAR(down.target(), static_cast<float>(-cs.to), 1e-6);
    }
}

// ── 5. Exact landing, clamping and large epoch timestamps ────────────────
void test_landing_and_clamp()
{
    std::puts("[landing_and_clamp]");
    const struct Case { double from, to, v, a, j; } cases[] = {
        {0.0, 10.0, 20.0, 200.0, 2000.0},
        {0.0, 10.0, 30.0, 200.0, 2000.0},
        {0.0,  5.0, 30.0, 200.0, 2000.0},
        {0.0,  2.0, 30.0, 200.0, 2000.0},
        {-12.5, 7.5, 12.0, 80.0, 900.0},
        {0.0, 0.01, 20.0, 200.0, 2000.0}
    };
    for (const Case &cs : cases) {
        MotionProfile p = planned(cs.from, cs.to, cs.v, cs.a, cs.j);
        const Phases ph = phasesFor(std::fabs(cs.to - cs.from), cs.v, cs.a, cs.j);
        const S s0 = at(p, 0.0);
        CHECK_NEAR(s0.pos, cs.from, 1e-5);
        CHECK_NEAR(s0.vel, 0.0, 1e-5);
        CHECK_NEAR(s0.acc, 0.0, 1e-5);
        for (double t : {ph.T, ph.T + 0.001, ph.T + 1.0, ph.T + 1e6}) {
            const S s = atEnd(p, t);
            CHECK_NEAR(s.pos, cs.to, 1e-4);
            CHECK_NEAR(s.vel, 0.0, 1e-4);
            CHECK_NEAR(s.acc, 0.0, 1e-4);
        }
        CHECK_TRUE(p.done(msCeil(ph.T)));
        CHECK_TRUE(!p.done(msAt(ph.T - 0.01)));
        // Times before t0 clamp to the start state.
        float x = -1, v = -1, a = -1;
        CHECK_TRUE(p.sample(T0 - 1000, x, v, a));
        CHECK_NEAR(x, cs.from, 1e-5);
        CHECK_NEAR(v, 0.0, 1e-5);
        CHECK_NEAR(a, 0.0, 1e-5);
        CHECK_TRUE(!p.done(T0 - 1000));
    }
}

// ── 6. Limit invariants + piecewise-constant jerk ────────────────────────
void test_limits_and_jerk()
{
    std::puts("[limits_and_jerk]");
    const struct Case { double from, to, v, a, j; } cases[] = {
        {0.0, 10.0, 30.0, 200.0, 2000.0},   // 7-phase
        {0.0,  5.0, 30.0, 200.0, 2000.0},   // 5-phase no cruise
        {0.0,  2.0, 30.0, 200.0, 2000.0},   // 4-phase
        {0.0, 10.0, 20.0, 200.0, 2000.0},   // 10° example
        {0.0,  2.0,  5.0, 200.0, 2000.0},   // velocity-limited
        {0.0,  0.01, 20.0, 200.0, 2000.0}   // very short
    };
    for (const Case &cs : cases) {
        MotionProfile p = planned(cs.from, cs.to, cs.v, cs.a, cs.j);
        const Phases ph = phasesFor(std::fabs(cs.to - cs.from), cs.v, cs.a, cs.j);
        // Boundaries of the piecewise-constant jerk segments.
        const double bounds[] = {0.0, ph.Tj, ph.Tacc - ph.Tj, ph.Tacc,
                                 ph.T - ph.Tacc, ph.T - ph.Tacc + ph.Tj,
                                 ph.T - ph.Tj, ph.T};
        const int64_t hMs = 1;          // sample() has millisecond resolution
        const double h = 0.001;
        const int N = 1200;
        for (int n = -5; n <= N + 5; ++n) {
            const double t = ph.T * n / N;
            const int64_t ms = msAt(t);
            const S s = atMs(p, ms);
            CHECK_NEAR(s.vel, std::max(-cs.v, std::min(cs.v, s.vel)), 1e-4);
            CHECK_TRUE(std::fabs(s.vel) <= cs.v + 1e-3);
            CHECK_TRUE(std::fabs(s.acc) <= cs.a + 1e-3);
            if (n <= 0 || n >= N) continue;       // skip the clamped ends
            // All derivative samples sit on exact millisecond ticks.
            bool nearBoundary = false;
            for (double b : bounds)
                if (std::fabs(ms - msAt(b)) < 3 * hMs) nearBoundary = true;
            if (nearBoundary) continue;
            const S before = atMs(p, ms - hMs), after = atMs(p, ms + hMs);
            const double dt = 2.0 * hMs * 0.001;
            const double posDot = (after.pos - before.pos) / dt;
            const double velDot = (after.vel - before.vel) / dt;
            CHECK_TRUE(std::fabs(posDot - s.vel) < 0.05 + cs.j * h * h / 6.0);
            CHECK_TRUE(std::fabs(velDot - s.acc) < 0.05);
            // Jerk is piecewise constant: 0 or ±jmax on every phase interior.
            const double jerk = (after.acc - before.acc) / dt;
            CHECK_TRUE(std::fabs(jerk) <= cs.j + cs.j * 0.01);
            const bool zero = std::fabs(jerk) < 0.01 * cs.j;
            const bool plus = std::fabs(jerk - cs.j) < 0.01 * cs.j;
            const bool minus = std::fabs(jerk + cs.j) < 0.01 * cs.j;
            CHECK_TRUE(zero || plus || minus);
        }
    }
}

// ── 7. Purity of sample() and done(): call order must not matter ─────────
void test_purity()
{
    std::puts("[purity]");
    MotionProfile p = planned(0, 10, 30, 200, 2000);
    MotionProfile twin = planned(0, 10, 30, 200, 2000);
    const Phases ph = phasesFor(10.0, 30.0, 200.0, 2000.0);
    const int N = 100;
    std::vector<int64_t> ms(N + 1);
    std::vector<S> reference(N + 1);
    for (int i = 0; i <= N; ++i) {
        ms[i] = msAt(ph.T * i / N - 0.25 * ph.T);
        float x = 0, v = 0, a = 0;
        p.sample(ms[i], x, v, a);
        reference[i] = {x, v, a};
    }
    // Backward order, interleaved with calls beyond T and advance() calls.
    for (int i = N; i >= 0; --i) {
        float x = 0, v = 0, a = 0;
        p.sample(msAt(ph.T + 1e5 * (i + 1)), x, v, a);
        p.advance(msAt(0.37 * ph.T));
        p.done(msCeil(ph.T));
        p.sample(ms[i], x, v, a);
        CHECK_NEAR(x, reference[i].pos, 0.0);
        CHECK_NEAR(v, reference[i].vel, 0.0);
        CHECK_NEAR(a, reference[i].acc, 0.0);
    }
    // Advance to completion: earlier samples must be unchanged.
    CHECK_TRUE(p.advance(msCeil(ph.T)));
    for (int i = 0; i <= N; ++i) {
        float x = 0, v = 0, a = 0;
        p.sample(ms[i], x, v, a);
        float tx = 0, tv = 0, ta = 0;
        twin.sample(ms[i], tx, tv, ta);
        CHECK_NEAR(x, reference[i].pos, 0.0);
        CHECK_NEAR(v, reference[i].vel, 0.0);
        CHECK_NEAR(a, reference[i].acc, 0.0);
        CHECK_NEAR(x, tx, 0.0);
        CHECK_NEAR(v, tv, 0.0);
        CHECK_NEAR(a, ta, 0.0);
    }
    CHECK_TRUE(!p.done(T0));
    CHECK_TRUE(p.done(msCeil(ph.T)));
    CHECK_TRUE(!p.done(T0));  // done() is pure: no latched state
    // Zero-distance plan: invalid, done immediately, safe samples.
    MotionProfile idle = planned(12.5, 12.5, 30, 200, 2000);
    CHECK_TRUE(!idle.valid());
    CHECK_TRUE(idle.done(T0));
    float x = -1, v = -1, a = -1;
    CHECK_TRUE(!idle.sample(T0, x, v, a));
    CHECK_NEAR(x, 12.5, 1e-6);
    CHECK_NEAR(v, 0.0, 1e-6);
    CHECK_NEAR(a, 0.0, 1e-6);
}

// ── 8. All three limits actually shape the profile ───────────────────────
void test_limits_are_effective()
{
    std::puts("[limits_are_effective]");
    const auto make = [](double v, double a, double j) {
        return phasesFor(10.0, v, a, j);
    };
    const Phases base = make(20, 200, 2000);
    const Phases slow = make(10, 200, 2000);
    const Phases softA = make(20, 100, 2000);
    const Phases softJ = make(20, 200, 1000);
    CHECK_TRUE(slow.T > base.T + 1e-6);
    CHECK_TRUE(softA.T > base.T + 1e-6);
    CHECK_TRUE(softJ.T > base.T + 1e-6);
    CHECK_TRUE(std::fabs(slow.vPeak - base.vPeak) > 1e-6);
    CHECK_TRUE(std::fabs(softJ.aPeak - base.aPeak) > 1e-6 || softJ.Tj > base.Tj);
    MotionProfile pBase = planned(0, 10, 20, 200, 2000);
    MotionProfile pSlow = planned(0, 10, 10, 200, 2000);
    const double t = 0.35 * base.T;
    CHECK_TRUE(std::fabs(at(pBase, t).pos - at(pSlow, t).pos) > 1e-3);
}

// ── 9. Раздельные ручки: jerkScale меняет ТОЛЬКО maxJerk (ТЗ 1.1) ──────
// НОВАЯ семантика 0x3C: три предела НЕЗАВИСИМЫ. Раньше accelScale
// умножал и maxAccel, и maxJerk (= глобальный масштаб времени); теперь
// jerkScale растягивает только джерк-разы (фронт), не трогая a/v.
//   • jerkScale → только maxJerk: Tj/Ta/фронт меняются, maxAccel/maxSpeed нет;
//   • maxAccel  → Ta и длительность разгона Tacc;
//   • maxSpeed  → Tv/cruise и vPeak;
// все три предела соблюдаются, посадка точная, sample() чист.
void test_independent_knobs()
{
    std::puts("[independent_knobs]");
    const double v0 = 30.0, a0 = 200.0, j0 = 2000.0, d = 10.0;

    const auto makeCfg = [](double v, double a, double j) {
        MotionProfileConfig c;
        c.maxSpeed = static_cast<float>(v);
        c.maxAccel = static_cast<float>(a);
        c.maxJerk  = static_cast<float>(j);
        return c;
    };

    // Сканер варианта: три предела + точная посадка. Границы джерк-фаз
    // пропускаем (центральная разность там даёт переходное значение), как в тесте 6.
    const auto checkProfile = [&](const MotionProfileConfig &c) {
        const Phases ph = phasesFor(d, c.maxSpeed, c.maxAccel, c.maxJerk);
        MotionProfile prof = planned(0.0, d, c.maxSpeed, c.maxAccel, c.maxJerk);
        CHECK_TRUE(prof.valid());
        const double bounds[] = {0.0, ph.Tj, ph.Tacc - ph.Tj, ph.Tacc,
                                 ph.T - ph.Tacc, ph.T - ph.Tacc + ph.Tj,
                                 ph.T - ph.Tj, ph.T};
        const int N = 800;
        for (int i = 0; i <= N; ++i) {
            const double t = ph.T * i / N;
            const int64_t ms = msAt(t);
            const S s = atMs(prof, ms);
            CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) && std::isfinite(s.acc));
            CHECK_TRUE(std::fabs(s.vel) <= c.maxSpeed + 1e-3);   // лимит maxSpeed
            CHECK_TRUE(std::fabs(s.acc) <= c.maxAccel + 1e-3);   // лимит maxAccel
            if (i == 0 || i == N) continue;
            bool near = false;
            for (double b : bounds)
                if (std::fabs(ms - msAt(b)) < 3) near = true;
            if (near) continue;
            const S before = atMs(prof, ms - 1), after = atMs(prof, ms + 1);
            const double jerk = (after.acc - before.acc) / 0.002;
            CHECK_TRUE(std::fabs(jerk) <= c.maxJerk + 0.02 * c.maxJerk); // лимит maxJerk
        }
        const S end = atEnd(prof, ph.T);                 // точная посадка
        CHECK_NEAR(end.pos, d, 1e-5);
        CHECK_NEAR(end.vel, 0.0, 1e-5);
        CHECK_NEAR(end.acc, 0.0, 1e-5);
        return ph;
    };

    const MotionProfileConfig base = makeCfg(v0, a0, j0);
    const Phases phBase = checkProfile(base);           // 7-phase, cruise+plateau

    // (1) jerkScale: меняем ТОЛЬКО maxJerk. Конфиг a/v обязан остаться прежним.
    const double jerkScale = 0.3;
    const MotionProfileConfig softJ = makeCfg(v0, a0, j0 * jerkScale);   // j=600
    CHECK_NEAR(softJ.maxAccel, base.maxAccel, 0.0);    // НЕ изменился
    CHECK_NEAR(softJ.maxSpeed, base.maxSpeed, 0.0);    // НЕ изменился
    CHECK_TRUE(softJ.maxJerk < base.maxJerk);           // изменился ТОЛЬКО jerk
    const Phases phSoftJ = checkProfile(softJ);
    CHECK_TRUE(std::fabs(phSoftJ.Tj - phBase.Tj) > 1e-6);   // фронт поменялся
    CHECK_TRUE(std::fabs(phSoftJ.Ta - phBase.Ta) > 1e-6);   // Ta = amax/jmax
    // Реальные сэмплы расходятся (растянутый фронт), а не общий масштаб времени.
    MotionProfile pBase = planned(0, d, base.maxSpeed, base.maxAccel, base.maxJerk);
    MotionProfile pSoftJ = planned(0, d, softJ.maxSpeed, softJ.maxAccel, softJ.maxJerk);
    CHECK_TRUE(std::fabs(at(pBase, 0.15).pos - at(pSoftJ, 0.15).pos) > 1e-3);
    // СТАРАЯ семантика (масштаб и a, и j) даёт ДРУГОЙ профиль: это был
    // глобальный масштаб времени, а не независимое заваливание фронта.
    const MotionProfileConfig old = makeCfg(v0, a0 * jerkScale, j0 * jerkScale);
    const Phases phOld = phasesFor(d, old.maxSpeed, old.maxAccel, old.maxJerk);
    CHECK_TRUE(std::fabs(phOld.T - phSoftJ.T) > 1e-3);

    // (2) maxAccel: меняем ТОЛЬКО ускорение → Ta и длительность разгона Tacc.
    const MotionProfileConfig softA = makeCfg(v0, a0 * 0.5, j0);        // a=100
    CHECK_NEAR(softA.maxJerk, base.maxJerk, 0.0);
    CHECK_NEAR(softA.maxSpeed, base.maxSpeed, 0.0);
    const Phases phSoftA = checkProfile(softA);
    CHECK_TRUE(std::fabs(phSoftA.Ta - phBase.Ta) > 1e-6);
    CHECK_TRUE(std::fabs(phSoftA.Tacc - phBase.Tacc) > 1e-6);

    // (3) maxSpeed: меняем ТОЛЬКО скорость → Tv/cruise и vPeak; Ta не зависит.
    const MotionProfileConfig slowV = makeCfg(v0 * 0.5, a0, j0);        // v=15
    CHECK_NEAR(slowV.maxAccel, base.maxAccel, 0.0);
    CHECK_NEAR(slowV.maxJerk, base.maxJerk, 0.0);
    const Phases phSlowV = checkProfile(slowV);
    CHECK_TRUE(std::fabs(phSlowV.Tv - phBase.Tv) > 1e-6);
    CHECK_TRUE(std::fabs(phSlowV.vPeak - phBase.vPeak) > 1e-6);
    CHECK_NEAR(phSlowV.Ta, phBase.Ta, 1e-12);   // Ta = amax/jmax, от vmax не зависит

    // Чистота sample(): порядок вызовов и advance() не влияют на результат
    // и для «заваленного» профиля (новая семантика не завела скрытого состояния).
    {
        MotionProfile p = planned(0.0, d, softJ.maxSpeed, softJ.maxAccel, softJ.maxJerk);
        const int N = 50;
        std::vector<S> ref(N + 1);
        std::vector<int64_t> ms(N + 1);
        for (int i = 0; i <= N; ++i) {
            ms[i] = msAt(phSoftJ.T * i / N - 0.2 * phSoftJ.T);
            ref[i] = atMs(p, ms[i]);
        }
        for (int i = N; i >= 0; --i) {
            p.advance(msAt(0.41 * phSoftJ.T));
            p.done(msCeil(phSoftJ.T));
            const S s = atMs(p, ms[i]);
            CHECK_NEAR(s.pos, ref[i].pos, 0.0);
            CHECK_NEAR(s.vel, ref[i].vel, 0.0);
            CHECK_NEAR(s.acc, ref[i].acc, 0.0);
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════
//  Opt-in deterministic dump for the visual graph viewers (HTML + QML).
//
//  GOEN_PROFILE_DUMP=1        enable (default OFF: normal tests stay quiet)
//  GOEN_PROFILE_DUMP_PATH     override the .json artifact path
//  GOEN_PROFILE_DUMP_JS_PATH  override the JS literal path (HTML viewer)
//
//  pos_deg / vel_deg_s / acc_deg_s2 / jerk_deg_s3 — РЕАЛЬНЫЙ
//  MotionProfile::sample() (виртуальная цель). Фазовые метки выведены из
//  конечно-разностного джерка, границы фаз — из той же проверенной таблицы.
//
//  actual_deg — ФАКТИЧЕСКИЙ угол из детерминированной МОДЕЛИ ГСП host/QEMU
//  (см. HostGspPlant ниже): задержка 5 тактов / 100 мс при dt=20 мс,
//  first-order lag τ≈60 мс, slew/насыщение команды ±30 °/s, квант 0.0013°.
//  err_deg = pos_deg - actual_deg. Что это НЕ железо — см. обязательную
//  подпись PLANT_DISCLAIMER, она дублируется в JSON, HTML, QML и Markdown.
// ═══════════════════════════════════════════════════════════════════════

// ОБЯЗАТЕЛЬНАЯ подпись: не выдаём модель за плату.
static const char *const PLANT_DISCLAIMER =
    "модель ГСП host/QEMU, НЕ плата; реальные константы не измерены "
    "(identify.py ждёт лог)";

// Хвост после t=T (конец виртуального профиля → HoldPos), мс. За это время
// модель «доезжает»: задержка 100 мс + ~5τ сглаживания успевают отработать.
constexpr int kHoldTailMs = 400;
// Профиль дампим с шагом 1 мс, хвост HoldPos — с шагом 5 мс (кривая затухания
// гладкая, экономим размер трёх фикстур). t_ms при этом остаётся неубывающим.
constexpr int kHoldTailStepMs = 5;

// ── Детерминированная МОДЕЛЬ ГСП (host/QEMU), НЕ плата ──────────────────
// Иллюстративный stand-in привода для графика «виртуальная цель vs факт».
// Команда скорости = виртуальная vel_deg_s(t) (open-loop feedforward, БЕЗ
// регулятора/обратной связи), далее по тактам 20 мс:
//   • задержка команды 5 тактов = 100 мс (FIFO);
//   • first-order lag скорости τ = 60 мс;
//   • насыщение команды (slew / command limit) ±30 °/s;
//   • квант телеметрии 0.0013°.
// ВАЖНО: реальные константы НЕ измерены (см. PLANT_DISCLAIMER). Это НЕ
// паспортные данные железа и НЕ идентифицированная модель: числа выше — допущения
// для визуализации расхождения. Реальный HoldPos — замкнутый контур 1.2,
// здесь его НЕТ, поэтому остаточная ошибка на конце хвоста — артефакт
// дискретного интегрирования + кванта, а не «недоехавший» привод.
// Самодостаточна: эквивалентна подмножеству (delay+lag+clamp+quant) общего
// фикстурного заголовка Software/tests/gsp_plant_sim.h, но НЕ включает его
// resonance/bias и НЕ требует правки CMakeLists.
struct HostGspPlant {
    static constexpr double kTickS      = 0.020;   // 20 мс, 50 Гц
    static constexpr int    kDelayTicks = 5;       // 100 мс
    static constexpr double kTauS       = 0.060;   // first-order rate lag
    static constexpr double kCmdLimit   = 30.0;    // °/s saturation (slew)
    static constexpr double kQuantDeg   = 0.0013;  // telemetry quantum

    // actual_deg[t_ms], индекс = абсолютное время в мс с начала профиля.
    static std::vector<double> run(const MotionProfile &prof, double from, int totalMs)
    {
        const int nTicks = totalMs / 20 + kDelayTicks + 8;
        std::vector<double> cmd(static_cast<size_t>(nTicks), 0.0);
        for (int k = 0; k < nTicks; ++k) {
            const int64_t ms = T0 + static_cast<int64_t>(k) * 20;
            float x = 0.0f, v = 0.0f, a = 0.0f;
            prof.sample(ms, x, v, a);            // pure; t>=T → vel=0
            cmd[static_cast<size_t>(k)] =
                std::max(-kCmdLimit, std::min(kCmdLimit, static_cast<double>(v)));
        }
        std::vector<double> angle(static_cast<size_t>(totalMs) + 1, from);
        double rate = 0.0, rel = 0.0;
        for (int i = 0; i <= totalMs; ++i) {
            const int tick = i / 20;
            const double applied =
                (tick >= kDelayTicks && tick - kDelayTicks < static_cast<int>(cmd.size()))
                ? cmd[static_cast<size_t>(tick - kDelayTicks)] : 0.0;
            if (i > 0) {
                rate += (applied - rate) * (0.001 / kTauS);
                rel  += rate * 0.001;
            }
            angle[static_cast<size_t>(i)] =
                from + kQuantDeg * std::round(rel / kQuantDeg);
        }
        return angle;
    }
};

struct DumpCase {
    const char *id;
    const char *name;
    double from, to, vmax, amax, jmax;
    double jerkScale;     // 3-й float 0x3C: множитель ТОЛЬКО maxJerk
    bool   frontSeries;   // входит в серию «крутой фронт → заваливание»
};

struct DumpSample {
    int64_t tMs;                       // абсолютный epoch-ms (T0 + t_ms)
    double pos, vel, acc, jerk;        // виртуальная цель
    double actual;                     // факт двигателя (МОДЕЛЬ)
    double err;                        // pos - actual
    const char *phase;                 // фаза профиля или "HoldPos"
};

struct PhaseBand {
    const char *label;
    int t0ms, t1ms;
};

struct PlantSummary {
    double errAtHold, errAtEnd, maxErr, actualAtHold;
};

std::string visualDir()
{
    // CMake compiles this file from an absolute source path in the setups
    // used here; the env overrides below remain the authoritative paths.
    const std::string file = __FILE__;
    const size_t slash = file.find_last_of("/\\");
    const std::string dir = (slash == std::string::npos) ? std::string(".") : file.substr(0, slash);
    return dir + "/../visualization";
}

std::string envOr(const char *name, const std::string &fallback)
{
    const char *v = std::getenv(name);
    return (v && *v) ? std::string(v) : fallback;
}

std::string jsonNum(double v)
{
    if (!std::isfinite(v)) return "0";   // guarded by CHECK_TRUE below
    std::ostringstream o;
    o << std::setprecision(9) << v;
    return o.str();
}

std::string jsonStr(const std::string &s)
{
    std::string r = "\"";
    for (char c : s) {
        switch (c) {
        case '"':  r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n"; break;
        case '\r': r += "\\r"; break;
        case '\t': r += "\\t"; break;
        default:   r += c; break;
        }
    }
    return r + '"';
}

const char *phaseKind(const Phases &p)
{
    if (p.Tv > 0.0 && p.plateau > 0.0) return "7-phase (cruise + const-accel plateau)";
    if (p.Tv > 0.0) return "5-phase (cruise, no const-accel plateau)";
    if (p.plateau > 0.0) return "5-phase (no cruise, plateau merged at midpoint)";
    return "4-phase (jerk-limited only, no plateau/cruise)";
}

// Phase name from the REAL samples: classify by the sign of the
// finite-difference jerk first, then by the sign of acceleration.
const char *phaseLabel(double jerk, double acc, double jmax, double amax)
{
    const double jThr = 0.25 * std::fabs(jmax);
    const double aThr = 0.25 * std::fabs(amax);
    if (jerk >  jThr) return "jerk+";
    if (jerk < -jThr) return "jerk-";
    if (acc  >  aThr) return "const accel";
    if (acc  < -aThr) return "const decel";
    return "cruise";
}

void writeArtifact(const std::string &path, const std::string &text)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream out(path);
    if (!out) {
        std::printf("  DUMP FAIL: cannot open %s\n", path.c_str());
        ++tf::g_fail;
        return;
    }
    out << text;
    std::printf("  DUMP wrote %s (%zu bytes)\n", path.c_str(), text.size());
}

std::string dumpJson(const std::vector<std::pair<std::string, std::string> > &cases)
{
    std::ostringstream o;
    o << std::setprecision(9);
    o << "{\n"
      << "  \"generator\": \"Software/tests/unit/test_motion_profile.cpp\",\n"
      << "  \"profile_source\": \"Software/src/app/gpf/motion_profile.cpp (REAL MotionProfile, virtual target)\",\n"
      << "  \"command\": \"GOEN_PROFILE_DUMP=1 <build>/motion_profile_tests\",\n"
      << "  \"sample_period_ms\": 1,\n"
      << "  \"holdpos_tail_period_ms\": " << kHoldTailStepMs << ",\n"
      << "  \"plant\": {\n"
      << "    \"disclaimer\": " << jsonStr(PLANT_DISCLAIMER) << ",\n"
      << "    \"kind\": \"deterministic host/QEMU GSP stand-in (NOT the board)\",\n"
      << "    \"is_hardware\": false,\n"
      << "    \"control_tick_ms\": 20,\n"
      << "    \"command_delay_ticks\": 5,\n"
      << "    \"command_delay_ms\": 100,\n"
      << "    \"rate_lag_tau_ms\": 60,\n"
      << "    \"slew_cmd_limit_deg_s\": 30,\n"
      << "    \"telemetry_quant_deg\": 0.0013,\n"
      << "    \"drive\": \"open-loop speed feedforward: cmd(t) = virtual vel_deg_s(t); NO feedback controller, NO HoldPos regulator\",\n"
      << "    \"note\": \"actual_deg is a MODEL, not measured hardware. Constants are illustrative; real constants await identify.py + a board log. Residual err at tail end is a discrete-integration/quantization artifact, not a hardware undershoot.\"\n"
      << "  },\n"
      << "  \"note\": \"pos_deg = ВИРТУАЛЬНАЯ ЦЕЛЬ (MotionProfile::sample); actual_deg = ФАКТ ДВИГАТЕЛЯ (host/QEMU model); err_deg = pos_deg - actual_deg. t >= t_hold_ms: профиль завершён, HoldPos (уставка замирает на цели, факт доезжает). Серия front_* = крутой фронт -> заваливание (jerkScale меняет ТОЛЬКО maxJerk).\",\n"
      << "  \"cases\": [\n";

    for (size_t c = 0; c < cases.size(); ++c) {
        const std::string &body = cases[c].second;
        o << body;
        if (c + 1 < cases.size()) o << ",\n";
        else o << "\n";
    }
    o << "  ]\n}\n";
    return o.str();
}

std::string oneCaseJson(const DumpCase &cs, const Phases &ph, int holdMs,
                        const PlantSummary &plant,
                        const std::vector<DumpSample> &s,
                        const std::vector<std::pair<int, std::string> > &annotations,
                        const std::vector<PhaseBand> &bands)
{
    std::ostringstream o;
    o << std::setprecision(9);
    o << "    {\n"
      << "      \"id\": " << jsonStr(cs.id) << ",\n"
      << "      \"name\": " << jsonStr(cs.name) << ",\n"
      << "      \"jerkScale\": " << jsonNum(cs.jerkScale) << ",\n"
      << "      \"front_series\": " << (cs.frontSeries ? "true" : "false") << ",\n"
      << "      \"start_deg\": " << jsonNum(cs.from) << ",\n"
      << "      \"target_deg\": " << jsonNum(cs.to) << ",\n"
      << "      \"limits\": {\"maxSpeed\": " << jsonNum(cs.vmax)
      << ", \"maxAccel\": " << jsonNum(cs.amax)
      << ", \"maxJerk\": " << jsonNum(cs.jmax) << "},\n"
      << "      \"phase_kind\": " << jsonStr(phaseKind(ph)) << ",\n"
      << "      \"phase_times_s\": {\"Ta\": " << jsonNum(ph.Ta)
      << ", \"Tj\": " << jsonNum(ph.Tj)
      << ", \"plateau\": " << jsonNum(ph.plateau)
      << ", \"Tacc\": " << jsonNum(ph.Tacc)
      << ", \"Tv\": " << jsonNum(ph.Tv)
      << ", \"T\": " << jsonNum(ph.T)
      << ", \"aPeak\": " << jsonNum(ph.aPeak)
      << ", \"vPeak\": " << jsonNum(ph.vPeak) << "},\n"
      << "      \"t_hold_ms\": " << holdMs << ",\n"
      << "      \"hold_tail_ms\": " << kHoldTailMs << ",\n"
      << "      \"plant\": {\"err_at_hold_deg\": " << jsonNum(plant.errAtHold)
      << ", \"err_at_end_deg\": " << jsonNum(plant.errAtEnd)
      << ", \"max_err_deg\": " << jsonNum(plant.maxErr)
      << ", \"actual_at_hold_deg\": " << jsonNum(plant.actualAtHold) << "},\n"
      << "      \"annotations\": [";
    for (size_t i = 0; i < annotations.size(); ++i) {
        if (i) o << ", ";
        o << "{\"t_ms\": " << annotations[i].first
          << ", \"label\": " << jsonStr(annotations[i].second) << "}";
    }
    o << "],\n      \"phases\": [";
    for (size_t i = 0; i < bands.size(); ++i) {
        if (i) o << ", ";
        o << "{\"label\": " << jsonStr(bands[i].label)
          << ", \"t0_ms\": " << bands[i].t0ms
          << ", \"t1_ms\": " << bands[i].t1ms << "}";
    }
    o << "],\n      \"samples\": [\n";
    for (size_t i = 0; i < s.size(); ++i) {
        const DumpSample &x = s[i];
        o << "        {\"t_ms\": " << (x.tMs - T0)
          << ", \"pos_deg\": " << jsonNum(x.pos)
          << ", \"vel_deg_s\": " << jsonNum(x.vel)
          << ", \"acc_deg_s2\": " << jsonNum(x.acc)
          << ", \"jerk_deg_s3\": " << jsonNum(x.jerk)
          << ", \"phase\": " << jsonStr(x.phase)
          << ", \"actual_deg\": " << jsonNum(x.actual)
          << ", \"err_deg\": " << jsonNum(x.err) << "}";
        if (i + 1 < s.size()) o << ",";
        o << "\n";
    }
    o << "      ]\n    }";
    return o.str();
}

void dumpOneCase(const DumpCase &cs, std::vector<std::pair<std::string, std::string> > &out)
{
    const double d = std::fabs(cs.to - cs.from);
    const Phases ph = phasesFor(d, cs.vmax, cs.amax, cs.jmax);
    MotionProfile prof = planned(cs.from, cs.to, cs.vmax, cs.amax, cs.jmax);

    const int holdMs  = static_cast<int>(std::ceil(ph.T * 1000.0));  // t=T, мс
    const int totalMs = holdMs + kHoldTailMs;
    const std::vector<double> actual = HostGspPlant::run(prof, cs.from, totalMs);

    // Плотная сетка 1 мс для производных/фаз. В дамп уйдёт профиль целиком
    // (1 мс) + хвост HoldPos с шагом kHoldTailStepMs.
    std::vector<DumpSample> dense(static_cast<size_t>(totalMs) + 1);
    for (int i = 0; i <= totalMs; ++i) {
        const int64_t ms = T0 + i;
        float x = 0.0f, v = 0.0f, a = 0.0f;
        prof.sample(ms, x, v, a);
        dense[i] = {ms, x, v, a, 0.0, actual[i], x - actual[i], "cruise"};
        CHECK_TRUE(std::isfinite(x) && std::isfinite(v) && std::isfinite(a));
        CHECK_TRUE(std::isfinite(actual[i]));
    }
    const double dt = 0.001;
    for (int i = 0; i < holdMs; ++i) {
        if (i == 0) dense[i].jerk = (dense[1].acc - dense[0].acc) / dt;
        else        dense[i].jerk = (dense[i + 1].acc - dense[i - 1].acc) / (2.0 * dt);
        dense[i].phase = phaseLabel(dense[i].jerk, dense[i].acc, cs.jmax, cs.amax);
    }
    // t >= T: виртуальный профиль завершён → HoldPos (уставка замирает на цели).
    for (int i = holdMs; i <= totalMs; ++i) {
        dense[i].jerk = 0.0;
        dense[i].phase = "HoldPos";
    }

    // Точная посадка виртуальной цели в момент t=T, прямо из sample().
    CHECK_NEAR(dense[holdMs].pos, cs.to, 1e-5);
    CHECK_NEAR(dense[holdMs].vel, 0.0, 1e-5);
    CHECK_NEAR(dense[holdMs].acc, 0.0, 1e-5);
    CHECK_TRUE(prof.done(T0 + holdMs));
    CHECK_NEAR(dense[totalMs].pos, cs.to, 1e-5);   // после T уставка замирает

    // Сводка по модели для инфо-панели графика.
    PlantSummary plant;
    plant.actualAtHold = dense[holdMs].actual;
    plant.errAtHold    = dense[holdMs].pos - dense[holdMs].actual;
    plant.errAtEnd     = dense[totalMs].pos - dense[totalMs].actual;
    plant.maxErr       = 0.0;
    for (int i = 0; i <= totalMs; ++i)
        plant.maxErr = std::max(plant.maxErr, std::fabs(dense[i].err));

    // Отсчёты, реально попадающие в JSON/JS-фикстуру.
    std::vector<DumpSample> s;
    for (int t = 0; t <= totalMs; ++t)
        if (t <= holdMs || (t - holdMs) % kHoldTailStepMs == 0 || t == totalMs)
            s.push_back(dense[static_cast<size_t>(t)]);

    std::vector<std::pair<int, std::string> > annotations;
    const auto ann = [&](double t, const char *label) {
        const int ms = static_cast<int>(std::llround(t * 1000.0));
        if (ms > 0 && ms < static_cast<int>(std::llround(ph.T * 1000.0)))
            annotations.push_back({ms, label});
    };
    ann(ph.Tj, "Tj");
    if (ph.plateau > 0.0) ann(ph.Tacc - ph.Tj, " plateau end");
    ann(ph.Tacc, ph.Tv > 0.0 ? "cruise start" : "midpoint");
    if (ph.Tv > 0.0) ann(ph.Tacc + ph.Tv, "cruise end");
    if (ph.plateau > 0.0) ann(ph.Tacc + ph.Tv + ph.Tj, "const decel");
    ann(ph.T - ph.Tj, "final jerk+");
    annotations.push_back({holdMs, "HoldPos @ t=T"});

    std::vector<double> bounds = {0.0, ph.Tj, ph.Tacc - ph.Tj, ph.Tacc,
                                  ph.Tacc + ph.Tv, ph.Tacc + ph.Tv + ph.Tj,
                                  ph.T - ph.Tj, ph.T};
    for (double &b : bounds) b = std::max(0.0, std::min(ph.T, b));
    std::sort(bounds.begin(), bounds.end());
    bounds.erase(std::unique(bounds.begin(), bounds.end(),
                             [](double a, double b) { return std::fabs(a - b) < 1e-6; }),
                 bounds.end());
    std::vector<PhaseBand> bands;
    for (size_t i = 0; i + 1 < bounds.size(); ++i) {
        const int t0 = static_cast<int>(std::llround(bounds[i] * 1000.0));
        const int t1 = static_cast<int>(std::llround(bounds[i + 1] * 1000.0));
        const double mid = 0.5 * (bounds[i] + bounds[i + 1]);
        int idx = static_cast<int>(std::llround(mid * 1000.0));
        idx = std::max(0, std::min(holdMs - 1, idx));
        bands.push_back({dense[static_cast<size_t>(idx)].phase, t0, t1});
    }
    if (!bands.empty()) bands.back().t1ms = holdMs;   // закрыть зазор до t=T
    bands.push_back({"HoldPos", holdMs, totalMs});

    out.push_back({cs.id, oneCaseJson(cs, ph, holdMs, plant, s, annotations, bands)});
    std::printf("  DUMP %-14s k=%.2f Tj=%.3f T=%.3f hold=%dms samples=%d "
                "err@T=%.3f err@end=%.4f landing=(%.6f, %.6f, %.6f)\n",
                cs.id, cs.jerkScale, ph.Tj, ph.T, holdMs, static_cast<int>(s.size()),
                plant.errAtHold, plant.errAtEnd,
                dense[holdMs].pos, dense[holdMs].vel, dense[holdMs].acc);
}

void dumpForVisualization()
{
    std::puts("[profile_dump] GOEN_PROFILE_DUMP=1 — sampling REAL MotionProfile");
    const std::string base = visualDir();
    const std::string jsonPath = envOr("GOEN_PROFILE_DUMP_PATH",
                                       base + "/fixtures/motion_profile_dump.json");
    const std::string jsPath = envOr("GOEN_PROFILE_DUMP_JS_PATH",
                                     base + "/motion_profile_fixture.js");
    const std::string qmlJsPath = base + "/qml/trapezoid_fixture.js";

    // 4 базовых сценария формы профиля + серия «крутой фронт → заваливание».
    // Серия: один и тот же 10° ход, фиксированные v=30 / a=200 / j=2000·k;
    // меняется ТОЛЬКО maxJerk через jerkScale (новая семантика 0x3C). Показывает,
    // где двигатель (host/QEMU модель) «успевает за трапецией», а где «доезжает
    // в HoldPos». В handlers базовый j берётся из SetPos.MaxJerk (default 2000).
    const DumpCase cases[] = {
        {"cruise_v20",        "10° cruise (v=20)",                  0.0, 10.0, 20.0, 200.0, 2000.0,        1.00, false},
        {"seven_phase_v30",   "10° full 7-phase (v=30)",            0.0, 10.0, 30.0, 200.0, 2000.0,        1.00, false},
        {"triangle_5deg",     "5° triangle (no cruise)",            0.0,  5.0, 30.0, 200.0, 2000.0,        1.00, false},
        {"four_phase_2deg",   "2° 4-phase (jerk-limited only)",     0.0,  2.0, 30.0, 200.0, 2000.0,        1.00, false},
        {"front_k1p00",       "ФРОНТ 10° jerkScale=1.00 (крутой)",  0.0, 10.0, 30.0, 200.0, 2000.0*1.00,  1.00, true},
        {"front_k0p60",       "ФРОНТ 10° jerkScale=0.60",           0.0, 10.0, 30.0, 200.0, 2000.0*0.60,  0.60, true},
        {"front_k0p30",       "ФРОНТ 10° jerkScale=0.30",           0.0, 10.0, 30.0, 200.0, 2000.0*0.30,  0.30, true},
        {"front_k0p15",       "ФРОНТ 10° jerkScale=0.15 (завал)",   0.0, 10.0, 30.0, 200.0, 2000.0*0.15,  0.15, true}
    };
    std::vector<std::pair<std::string, std::string> > bodies;
    for (const DumpCase &cs : cases) dumpOneCase(cs, bodies);

    const std::string json = dumpJson(bodies);
    writeArtifact(jsonPath, json);
    writeArtifact(jsPath,
                  "/* motion_profile_fixture.js — GENERATED by\n"
                  " * Software/tests/unit/test_motion_profile.cpp (GOEN_PROFILE_DUMP=1).\n"
                  " * pos_deg = REAL MotionProfile (виртуальная цель);\n"
                  " * actual_deg = МОДЕЛЬ ГСП host/QEMU, НЕ плата; реальные константы\n"
                  " * не измерены (identify.py ждёт лог). Не выдавать за железо.\n"
                  " * Do not edit by hand. Included by trapezoid_profile_graph.html.\n"
                  " */\nvar MOTION_PROFILE_DUMP = " + json + ";\n");
    writeArtifact(qmlJsPath,
                  "/* trapezoid_fixture.js — GENERATED by\n"
                  " * Software/tests/unit/test_motion_profile.cpp (GOEN_PROFILE_DUMP=1).\n"
                  " * pos_deg = REAL MotionProfile (виртуальная цель);\n"
                  " * actual_deg = МОДЕЛЬ ГСП host/QEMU, НЕ плата; реальные константы\n"
                  " * не измерены (identify.py ждёт лог). Не выдавать за железо.\n"
                  " * Do not edit by hand. Imported by TrapezoidGraph.qml:\n"
                  " *   .import \"trapezoid_fixture.js\" as TrapezoidFixture\n"
                  " */\nvar TRAPEZOID_FIXTURE = " + json + ";\n");
}

} // namespace

int main()
{
    if (const char *flag = std::getenv("GOEN_PROFILE_DUMP")) {
        if (std::string(flag) == "1") dumpForVisualization();
    }
    test_phase_table();
    RUN(test_seven_phase_cruise);
    RUN(test_triangle_no_cruise);
    RUN(test_four_phase_and_very_short);
    RUN(test_sign_symmetry);
    RUN(test_landing_and_clamp);
    RUN(test_limits_and_jerk);
    RUN(test_purity);
    RUN(test_limits_are_effective);
    RUN(test_independent_knobs);
    REPORT_AND_RETURN();
}
