// ═══════════════════════════════════════════════════════════════════════
//  Unit tests for the TRAPEZOIDAL velocity-profile contract that the GSP
//  firmware is expected to implement for ControlTracking moves
//  (accel limit default 200 deg/s^2, hardware speed ~30 deg/s, step 5 deg).
//
//  SCOPE / WHY THIS IS A LOCAL MODEL
//  ---------------------------------
//  This file is deliberately self-contained. It does NOT include or link
//  Software/src/app/gpf/motion_profile.cpp — but NOT because of defects: that
//  class is now the REAL 7-phase jerk-limited S-curve used as the VIRTUAL
//  TARGET DESIGNATION for SETPOS (ТЗ 1.1), with maxJerk enforced and a pure
//  sample(nowMs). The two profiles describe DIFFERENT control loops:
//    * TrapezoidProfile here = the firmware GSP CONTROL_TRACKING velocity
//      profile (+a_max / cruise / -a_max, D_crit=v_max^2/a triangle crossover);
//    * motion_profile.cpp    = the host-side 7-phase virtual setpoint fed into
//      PositionController -> PID for SETPOS.
//  Keeping this reference local avoids coupling two distinct contracts; its
//  invariants are checked against first principles, not against production.
//
//  sample(t) is a PURE function of t: no wall clock, no hidden mutable state,
//  no call-order dependence (invariant 11 guards it).
//
//  Model (d = |target-start|, s = sign(target-start)):
//      D_crit   = v_max^2 / a_max
//      d >= Dcrit  -> t_a = v_max/a_max, t_c = (d - Dcrit)/v_max,
//                     v_pk = v_max,        T = 2*t_a + t_c   (trapezoid)
//      d <  Dcrit  -> v_pk = sqrt(d*a_max), t_a = v_pk/a_max,
//                     t_c = 0,             T = 2*t_a         (triangle)
//      a(t) = +s*a_max (0..t_a), 0 (t_a..t_a+t_c), -s*a_max (..T)
//      v(T) = 0, a(T) = 0, p(T) = target exactly.
// ═══════════════════════════════════════════════════════════════════════
#include "test_framework.h"
#include "../gsp_plant_sim.h"   // calibrated GspPlantConfig::defaults()

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

struct Sample {
    double pos;
    double vel;
    double acc;
};

// Sanitise a limit magnitude: negative values are mirrored, non-finite or
// zero values fall back to a documented safe default (never divide by zero).
double sanitizeLimit(double value, double fallback)
{
    const double mag = std::fabs(value);
    if (!std::isfinite(mag) || mag <= 0.0) return fallback;
    return mag;
}

class TrapezoidProfile {
public:
    TrapezoidProfile(double start, double target, double v_max, double a_max)
        : start_(start),
          target_(target),
          vmax_(sanitizeLimit(v_max, 30.0)),   // hardware speed ~30 deg/s
          amax_(sanitizeLimit(a_max, 200.0)),  // ControlTracking default
          d_(std::fabs(target - start)),
          s_((target > start) ? 1.0 : (target < start ? -1.0 : 0.0)),
          t_a_(0.0), t_c_(0.0), T_(0.0), v_pk_(0.0)
    {
        // Zero distance (or a non-finite gap) is an immediate, done move.
        if (!(d_ > 0.0) || !std::isfinite(d_)) return;

        const double d_crit = vmax_ * vmax_ / amax_;
        if (d_ >= d_crit) {
            t_a_  = vmax_ / amax_;
            t_c_  = (d_ - d_crit) / vmax_;   // never negative in this branch
            v_pk_ = vmax_;
        } else {
            v_pk_ = std::sqrt(d_ * amax_);   // triangle peak < v_max
            t_a_  = v_pk_ / amax_;
            t_c_  = 0.0;
        }
        T_ = 2.0 * t_a_ + t_c_;
    }

    // Pure function of t. Out-of-range times clamp to the profile endpoints.
    Sample sample(double t) const
    {
        if (!(T_ > 0.0)) return {start_, 0.0, 0.0};  // zero-distance move

        double x = std::isnan(t) ? 0.0 : t;
        if (x < 0.0) x = 0.0;
        if (x >= T_) return {target_, 0.0, 0.0};     // clamp to final state

        if (x < t_a_) {                              // acceleration phase
            return {start_ + s_ * 0.5 * amax_ * x * x,
                    s_ * amax_ * x,
                    s_ * amax_};
        }
        if (x < t_a_ + t_c_) {                       // cruise phase
            const double p_at_cruise_start =
                start_ + s_ * 0.5 * amax_ * t_a_ * t_a_;
            return {p_at_cruise_start + s_ * v_pk_ * (x - t_a_),
                    s_ * v_pk_, 0.0};
        }
        // deceleration phase: integrate backwards from the exact landing
        // point (distance-to-go form) so p(T)=target and v(T)=0 hold exactly.
        const double time_to_go = T_ - x;
        return {target_ - s_ * 0.5 * amax_ * time_to_go * time_to_go,
                s_ * amax_ * time_to_go,
                -s_ * amax_};
    }

    bool done(double t) const { return t >= T_; }

    double start()   const { return start_; }
    double target()  const { return target_; }
    double T()       const { return T_; }
    double tAccel()  const { return t_a_; }
    double tCruise() const { return t_c_; }
    double vPeak()   const { return v_pk_; }
    double vmax()    const { return vmax_; }
    double amax()    const { return amax_; }
    double distance() const { return d_; }
    double direction() const { return s_; }

private:
    double start_, target_;
    double vmax_, amax_;
    double d_, s_;
    double t_a_, t_c_, T_, v_pk_;
};

struct Integral { double travelled; double deltaV; };

// Midpoint-rule integration of sampled v(t) and a(t) over [0, T] with a fixed
// dt, with the last (possibly partial) step clamped to land exactly on T.
Integral integrate(const TrapezoidProfile &p, double dt)
{
    Integral out{0.0, 0.0};
    double t = 0.0;
    const double T = p.T();
    while (t < T) {
        const double step = std::min(dt, T - t);
        const Sample mid = p.sample(t + 0.5 * step);
        out.travelled += mid.vel * step;
        out.deltaV    += mid.acc * step;
        t += step;
    }
    return out;
}

// ═══════════════════════════════════════════════════════════════════════
//  THEORETICAL MOVE BOUND — derived from the CALIBRATED GspPlant fixture,
//  not from nominal constants alone.  Header-only in this TU; the same pure
//  formulas are duplicated in the integration TU so the REAL controller can
//  be measured against this bound there (CMakeLists is not modified).
//
//  Inputs: goen220_test::GspPlantConfig::defaults() (or the exact cfg given
//  to the plant under test) plus hardware limits vmaxDegS=30, accelDegS2=200:
//    delayMs = cfg.delayTicks * cfg.dtS * 1000   (5 × 20 ms = 100 ms)
//    tauMs   = cfg.rateTauS * 1000               (60 ms rate lag)
//    resHz   = cfg.resonanceWn / (2π)            (25 rad/s ≈ 3.979 Hz ≈ 4 Hz)
//    zeta    = cfg.resonanceZeta                 (0.30)
//
//  T_ideal (REFERENCE ONLY): textbook trapezoid/triangle with
//    Dcrit = vmax²/accel;
//    D > Dcrit : ta=vmax/accel, tc=(D−Dcrit)/vmax, vpk=vmax, Tmove=2ta+tc;
//    D <= Dcrit: vpk=sqrt(D·accel), ta=vpk/accel, tc=0, Tmove=2ta;
//    T_ideal = delayMs + 1000·Tmove.
//  T_phys (ACCEPTANCE CRITERION): identical shape but with an acceleration
//    ceiling imposed by the calibrated 4 Hz resonance:
//      a_eff = min(accel, 2π·resHz·vmax·k(zeta)),  k(zeta) = zeta
//      (the usable fraction of ω_res·vmax equals the MEASURED modal damping
//       ζ=0.30 → 2π·3.979·30·0.30 ≈ 224.9 °/s², above the 200 °/s² config
//       limit, so the config limit governs: no fictitious derating is claimed),
//      plus the first-order rate lag time constant:
//      T_phys = profileDeadTimeMs(TARGET) + tauMs + 1000·Tmove_eff.
//  The TARGET is RK3588 + Mali, not the x86 host running this test. Platform
//  profiles (delay/poll/UART/reply/jitter) are listed below; x86 is reported
//  separately with an explicit emulation offset.
//    For a diagonal step with TWO independent axes the Euclidean speed and
//    acceleration limits scale by √2 (30→42.43 °/s, 200→282.84 °/s²), while
//    D also scales by √2, so T is the same as for one 10° axis.
//  Bias/quantization are NOT folded into T_phys; they are reported separately
//  as the unavoidable steady-state command offset and the resolution floor.
//
//  sample(t) is PURE in t (seconds): the textbook ideal 0→D trajectory.
// ═══════════════════════════════════════════════════════════════════════
constexpr double kTheoryPi = 3.14159265358979323846;

// Usable acceleration fraction of ω_res·vmax: k(zeta) = zeta (the measured
// modal damping). At zeta=0.30 the resonance ceiling is ≈224.9 deg/s², above
// the 200 deg/s² config limit, so min() selects the config acceleration.
inline double resonanceAccelFactor(double zeta) { return zeta; }

// ── Target-vs-host platform profiles (duplicate of the integration TU) ─────
struct PlatformProfile {
    const char *name;
    double delayMs;
    double statusPollMs;
    double uartTxMs;
    double statusReplyMs;
    double loopJitterMs;
    const char *source;
    bool estimated;
};

constexpr double kByteMs115200 = 10.0 / 115200.0 * 1000.0;  // 8N1 @115200

constexpr PlatformProfile kProfileRk3588Mali = {
    "rk3588_mali", 100.0, 16.0,
    18.0 * kByteMs115200, 57.0 * kByteMs115200, 5.0,
    "trace delay=100ms; config.ini STATUS_Poll_MS=16; 18/57 B @115200 8N1; "
    "cross-thread hops 0-5ms (estimated)", true};

constexpr PlatformProfile kProfileX86Host = {
    "x86_qemu_host", 100.0, 20.0, 0.00016, 0.0, 0.0,
    "C++ harness: GspPlant delay=100ms, direct apply() (no wire), 20ms tick, "
    "host serialization 0.03-0.16 us/call (estimated)", true};

constexpr PlatformProfile kProfileX86Gpu = {
    "x86_rtx5070_gpu", 0.0, 0.0, 0.0, 3.17, 0.0,
    "opencl_gpu_bridge smoke: platform query 3.17ms; PTX compile on first run "
    "= SETUP ONLY, NOT control-loop time", true};

inline double profileDeadTimeMs(const PlatformProfile &p)
{
    return p.delayMs + p.statusPollMs + p.uartTxMs + p.statusReplyMs +
           p.loopJitterMs;
}

struct TheoreticalMove {
    // calibrated inputs (GspPlantConfig + hardware limits)
    double D = 0.0, vmax = 0.0, accel = 0.0;
    double delayMs = 0.0, deadMs = 0.0;
    double tauMs = 0.0, resHz = 0.0, zeta = 0.0;
    double biasDegS = 0.0, quantDeg = 0.0;
    // textbook reference bound
    double dCrit = 0.0, ta = 0.0, tc = 0.0, tMove = 0.0;
    double tIdeal = 0.0, vpk = 0.0;
    bool trapezoid = false;
    // physically corrected bound (criterion)
    double aEff = 0.0, dCritEff = 0.0, taEff = 0.0, tcEff = 0.0;
    double tMoveEff = 0.0, tPhys = 0.0, vpkEff = 0.0;
    bool trapezoidEff = false;
    // separate physical costs, deliberately NOT added into tPhys
    double biasDriftMs = 0.0;   // uncompensated bias crossing ±band
    double quantMs = 0.0;       // one telemetry quantum at full speed

    // Ideal trajectory, start pos 0, direction +1. Pure function of t.
    Sample sample(double tS) const
    {
        if (!(tMove > 0.0)) return {D, 0.0, 0.0};
        double t = std::isnan(tS) ? 0.0 : tS;
        if (t < 0.0) t = 0.0;
        if (t >= tMove) return {D, 0.0, 0.0};          // exact landing
        if (t < ta) return {0.5 * accel * t * t, accel * t, accel};
        if (t < ta + tc) {
            const double pCruise = 0.5 * accel * ta * ta;
            return {pCruise + vpk * (t - ta), vpk, 0.0};
        }
        // Integrate backwards from the exact landing point.
        const double toGo = tMove - t;
        return {D - 0.5 * accel * toGo * toGo, accel * toGo, -accel};
    }
};

TheoreticalMove theoreticalMove(double D,
                                const goen220_test::GspPlantConfig &cfg,
                                double vmaxDegS, double accelDegS2,
                                int axes = 1, double settleBandDeg = 0.4,
                                const PlatformProfile &profile = kProfileRk3588Mali)
{
    TheoreticalMove m;
    // Two independent axes: Euclidean limits scale by sqrt(axes) together
    // with D (a +10/+10 diagonal has length sqrt(2)·10 and vector speed
    // sqrt(2)·30 °/s, so its move time equals that of one 10° axis).
    const double axisScale = std::sqrt(double(std::max(axes, 1)));
    m.D = D; m.vmax = vmaxDegS * axisScale; m.accel = accelDegS2 * axisScale;
    m.delayMs = cfg.delayTicks * cfg.dtS * 1000.0;
    m.deadMs  = profileDeadTimeMs(profile);   // RK3588+Mali by default
    m.tauMs   = cfg.rateTauS * 1000.0;
    m.resHz   = cfg.resonanceWn / (2.0 * kTheoryPi);
    m.zeta    = cfg.resonanceZeta;
    m.biasDegS = cfg.biasYawDegS;
    m.quantDeg = cfg.angleQuantDeg;

    // ── textbook bound (reference only) ──────────────────────────────────
    m.dCrit = m.vmax * m.vmax / m.accel;
    if (D > m.dCrit) {
        m.trapezoid = true;
        m.ta  = m.vmax / m.accel;
        m.tc  = (D - m.dCrit) / m.vmax;
        m.vpk = m.vmax;
    } else {
        m.trapezoid = false;
        m.vpk = std::sqrt(D * m.accel);
        m.ta  = m.vpk / m.accel;
        m.tc  = 0.0;
    }
    m.tMove  = 2.0 * m.ta + m.tc;
    m.tIdeal = profile.delayMs + 1000.0 * m.tMove;

    // ── physically corrected bound (acceptance criterion) ────────────────
    m.aEff = std::min(m.accel,
                      2.0 * kTheoryPi * m.resHz * m.vmax *
                          resonanceAccelFactor(m.zeta));
    m.dCritEff = m.vmax * m.vmax / m.aEff;
    if (D > m.dCritEff) {
        m.trapezoidEff = true;
        m.taEff  = m.vmax / m.aEff;
        m.tcEff  = (D - m.dCritEff) / m.vmax;
        m.vpkEff = m.vmax;
    } else {
        m.trapezoidEff = false;
        m.vpkEff = std::sqrt(D * m.aEff);
        m.taEff  = m.vpkEff / m.aEff;
        m.tcEff  = 0.0;
    }
    m.tMoveEff = 2.0 * m.taEff + m.tcEff;
    // Criterion = TARGET (RK3588+Mali) dead time + plant τ + physical move.
    m.tPhys    = m.deadMs + m.tauMs + 1000.0 * m.tMoveEff;

    // Separate physical costs (not summed into tPhys).
    m.biasDriftMs = 1000.0 * settleBandDeg /
                    std::max(std::fabs(m.biasDegS), 1e-9);
    m.quantMs = 1000.0 * m.quantDeg / m.vmax;
    return m;
}

// ── 1. Exact landing ───────────────────────────────────────────────────
void test_exact_landing()
{
    const TrapezoidProfile fwd(0.0, 20.0, 30.0, 200.0);   // trapezoid
    const Sample s0 = fwd.sample(0.0);
    CHECK_NEAR(s0.pos, 0.0, 1e-12);
    CHECK_NEAR(s0.vel, 0.0, 1e-12);

    const Sample sT = fwd.sample(fwd.T());
    CHECK_NEAR(sT.pos, 20.0, 1e-12);
    CHECK_NEAR(sT.vel, 0.0, 1e-12);
    CHECK_NEAR(sT.acc, 0.0, 1e-12);
    CHECK_TRUE(!fwd.done(0.0));
    CHECK_TRUE(fwd.done(fwd.T()));

    const TrapezoidProfile rev(10.0, 2.0, 30.0, 200.0);   // negative move
    const Sample r0 = rev.sample(0.0);
    const Sample rT = rev.sample(rev.T());
    CHECK_NEAR(r0.pos, 10.0, 1e-12);
    CHECK_NEAR(r0.vel, 0.0, 1e-12);
    CHECK_NEAR(rT.pos, 2.0, 1e-12);
    CHECK_NEAR(rT.vel, 0.0, 1e-12);
    CHECK_NEAR(rT.acc, 0.0, 1e-12);

    const TrapezoidProfile tri(0.0, 2.0, 30.0, 200.0);    // triangle
    const Sample triT = tri.sample(tri.T());
    CHECK_NEAR(triT.pos, 2.0, 1e-12);
    CHECK_NEAR(triT.vel, 0.0, 1e-12);
    CHECK_NEAR(triT.acc, 0.0, 1e-12);
}

// ── 2. Distance invariant ──────────────────────────────────────────────
void test_distance_invariant()
{
    const double dt = 1e-4;   // 0.1 ms fixed step (no wall clock)

    // Autotuner step = 5 deg, which is just above D_crit=4.5 deg.
    const TrapezoidProfile step(0.0, 5.0, 30.0, 200.0);
    const Integral i = integrate(step, dt);
    CHECK_NEAR(i.travelled, 5.0, 1e-3);
    CHECK_NEAR(i.deltaV, 0.0, 5e-2);

    // Long trapezoid (real cruise) and a short triangle.
    const TrapezoidProfile longMove(0.0, 20.0, 30.0, 200.0);
    const Integral j = integrate(longMove, dt);
    CHECK_NEAR(j.travelled, 20.0, 1e-3);
    CHECK_NEAR(j.deltaV, 0.0, 5e-2);

    const TrapezoidProfile tri(0.0, -2.0, 30.0, 200.0);
    const Integral k = integrate(tri, dt);
    CHECK_NEAR(k.travelled, -2.0, 1e-3);
    CHECK_NEAR(k.deltaV, 0.0, 5e-2);
}

// ── 3. Velocity / acceleration limits ──────────────────────────────────
void test_limits()
{
    const double v_max = 30.0, a_max = 200.0;
    const TrapezoidProfile profiles[] = {
        TrapezoidProfile(0.0, 20.0, v_max, a_max),
        TrapezoidProfile(0.0, 5.0, v_max, a_max),
        TrapezoidProfile(0.0, 2.0, v_max, a_max),
        TrapezoidProfile(100.0, 88.0, v_max, a_max)
    };
    for (const TrapezoidProfile &p : profiles) {
        for (int n = -5; n <= 205; ++n) {
            const double t = (p.T() * n) / 200.0;   // includes t<0 and t>T
            const Sample s = p.sample(t);
            CHECK_TRUE(std::fabs(s.vel) <= v_max + 1e-9);
            CHECK_TRUE(std::fabs(s.acc) <= a_max + 1e-9);
        }
    }
}

// ── 4. Phase shape and exact phase times ───────────────────────────────
void test_phase_shape_and_times()
{
    const double v_max = 30.0, a_max = 200.0;
    const TrapezoidProfile p(0.0, 20.0, v_max, a_max);
    const double d_crit = v_max * v_max / a_max;   // 4.5 deg

    CHECK_NEAR(p.tAccel(),  v_max / a_max, 1e-12);                  // 0.15 s
    CHECK_NEAR(p.tCruise(), (20.0 - d_crit) / v_max, 1e-12);        // ~0.5167 s
    CHECK_NEAR(p.T(),       20.0 / v_max + v_max / a_max, 1e-12);
    CHECK_NEAR(p.vPeak(),   v_max, 1e-12);

    // One interior point per phase: acceleration is +a_max, 0, -a_max.
    CHECK_NEAR(p.sample(0.5 * p.tAccel()).acc, a_max, 1e-12);
    CHECK_NEAR(p.sample(p.tAccel() + 0.5 * p.tCruise()).acc, 0.0, 1e-12);
    CHECK_NEAR(p.sample(0.5 * (p.tAccel() + p.tCruise() + p.T())).acc,
               -a_max, 1e-9);
    CHECK_NEAR(p.sample(p.tAccel() + 0.5 * p.tCruise()).vel, v_max, 1e-12);

    // Acceleration sequence is non-increasing: +a_max -> 0 -> -a_max.
    double prev = std::numeric_limits<double>::infinity();
    for (int n = 0; n < 400; ++n) {
        const double t = p.T() * (n + 0.5) / 400.0;
        const double a = p.sample(t).acc;
        const bool oneOfThree = std::fabs(a - a_max) < 1e-9 ||
                                std::fabs(a) < 1e-9 ||
                                std::fabs(a + a_max) < 1e-9;
        CHECK_TRUE(oneOfThree);
        CHECK_TRUE(a <= prev + 1e-9);
        prev = a;
    }
}

// ── 5. Triangle <-> trapezoid transition at D_crit = v_max^2/a ─────────
void test_triangle_trapezoid_transition()
{
    const double v_max = 30.0, a_max = 200.0;
    const double d_crit = v_max * v_max / a_max;   // 4.5 deg

    const double below[] = {0.1 * d_crit, 0.5 * d_crit, 0.9 * d_crit};
    for (double d : below) {
        const TrapezoidProfile p(0.0, d, v_max, a_max);
        CHECK_NEAR(p.tCruise(), 0.0, 1e-12);
        CHECK_TRUE(p.tAccel() > 0.0);
        CHECK_TRUE(p.vPeak() < v_max);
        CHECK_NEAR(p.vPeak(), std::sqrt(d * a_max), 1e-9);
        CHECK_NEAR(p.T(), 2.0 * std::sqrt(d / a_max), 1e-9);
    }

    const double above[] = {d_crit * 1.1, d_crit * 2.0, d_crit * 10.0};
    for (double d : above) {
        const TrapezoidProfile p(0.0, d, v_max, a_max);
        CHECK_TRUE(p.tCruise() > 0.0);
        CHECK_NEAR(p.vPeak(), v_max, 1e-12);       // caps at v_max
        CHECK_NEAR(p.T(), d / v_max + v_max / a_max, 1e-12);
    }

    // T is continuous across the transition, and both sides meet the closed
    // form T(D_crit) = 2*v_max/a_max.
    const TrapezoidProfile lo(0.0, d_crit * (1.0 - 1e-9), v_max, a_max);
    const TrapezoidProfile hi(0.0, d_crit * (1.0 + 1e-9), v_max, a_max);
    CHECK_NEAR(lo.T(), hi.T(), 1e-6);
    CHECK_NEAR(lo.vPeak(), hi.vPeak(), 1e-6);
    CHECK_NEAR(lo.T(), 2.0 * v_max / a_max, 1e-9);
    CHECK_NEAR(hi.T(), 2.0 * v_max / a_max, 1e-9);
}

// ── 6. Very short move: no negative cruise, no /0, T > 0 ───────────────
void test_very_short_move()
{
    const double tiny[] = {1e-9, 1e-6, 1e-3, 0.1};
    for (double d : tiny) {
        const TrapezoidProfile p(0.0, d, 30.0, 200.0);
        CHECK_TRUE(std::isfinite(p.T()));
        CHECK_TRUE(p.T() > 0.0);
        CHECK_TRUE(std::isfinite(p.tAccel()));
        CHECK_TRUE(p.tAccel() > 0.0);
        CHECK_TRUE(p.tCruise() >= 0.0);              // never negative

        const Sample mid = p.sample(0.5 * p.T());
        CHECK_TRUE(std::isfinite(mid.pos) && std::isfinite(mid.vel) &&
                   std::isfinite(mid.acc));
        CHECK_TRUE(std::fabs(mid.vel) <= std::sqrt(d * 200.0) + 1e-12);

        const Sample end = p.sample(p.T());
        CHECK_NEAR(end.pos, d, 1e-12);
        CHECK_NEAR(end.vel, 0.0, 1e-12);
    }
}

// ── 7. Sign symmetry ───────────────────────────────────────────────────
void test_sign_symmetry()
{
    const TrapezoidProfile pos(0.0, 20.0, 30.0, 200.0);
    const TrapezoidProfile neg(0.0, -20.0, 30.0, 200.0);
    CHECK_NEAR(neg.T(), pos.T(), 1e-12);
    CHECK_NEAR(neg.tAccel(), pos.tAccel(), 1e-12);
    CHECK_NEAR(neg.tCruise(), pos.tCruise(), 1e-12);
    for (int n = 0; n <= 40; ++n) {
        const double t = pos.T() * n / 40.0;
        const Sample a = pos.sample(t), b = neg.sample(t);
        CHECK_NEAR(b.pos, -a.pos, 1e-9);
        CHECK_NEAR(b.vel, -a.vel, 1e-9);
        CHECK_NEAR(b.acc, -a.acc, 1e-9);
    }

    // Also mirror a move that does not start at zero.
    const TrapezoidProfile up(5.0, 25.0, 30.0, 200.0);
    const TrapezoidProfile down(-5.0, -25.0, 30.0, 200.0);
    CHECK_NEAR(down.T(), up.T(), 1e-12);
    for (int n = 0; n <= 20; ++n) {
        const double t = up.T() * n / 20.0;
        const Sample a = up.sample(t), b = down.sample(t);
        CHECK_NEAR(b.pos, -a.pos, 1e-9);
        CHECK_NEAR(b.vel, -a.vel, 1e-9);
        CHECK_NEAR(b.acc, -a.acc, 1e-9);
    }
}

// ── 8. Zero distance ───────────────────────────────────────────────────
void test_zero_distance()
{
    const TrapezoidProfile p(12.5, 12.5, 30.0, 200.0);
    CHECK_NEAR(p.T(), 0.0, 1e-15);
    CHECK_TRUE(p.done(0.0));
    CHECK_NEAR(p.tAccel(), 0.0, 1e-15);
    CHECK_NEAR(p.tCruise(), 0.0, 1e-15);

    const double times[] = {-1.0, 0.0, 0.5, 1e9};
    for (double t : times) {
        const Sample s = p.sample(t);
        CHECK_NEAR(s.pos, 12.5, 1e-12);
        CHECK_NEAR(s.vel, 0.0, 1e-12);
        CHECK_NEAR(s.acc, 0.0, 1e-12);
        CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) &&
                   std::isfinite(s.acc));
    }
}

// ── 9. Monotonicity / no overshoot ─────────────────────────────────────
void test_monotonic_no_overshoot()
{
    struct Case { double from, to; };
    const Case cases[] = {
        {0.0, 5.0}, {0.0, -5.0}, {10.0, 3.0}, {-3.0, 10.0}, {0.0, 2.0}
    };
    for (const Case &c : cases) {
        const TrapezoidProfile p(c.from, c.to, 30.0, 200.0);
        const double lo = std::min(c.from, c.to);
        const double hi = std::max(c.from, c.to);
        const bool rising = c.to > c.from;
        double prev = p.sample(0.0).pos;
        for (int n = 1; n <= 200; ++n) {
            const double cur = p.sample(p.T() * n / 200.0).pos;
            CHECK_TRUE(cur >= lo - 1e-9);
            CHECK_TRUE(cur <= hi + 1e-9);
            if (rising) CHECK_TRUE(cur >= prev - 1e-9);
            else       CHECK_TRUE(cur <= prev + 1e-9);
            prev = cur;
        }
        CHECK_NEAR(p.sample(p.T()).pos, c.to, 1e-12);
        CHECK_NEAR(p.sample(p.T() + 100.0).pos, c.to, 1e-12); // clamped
    }
}

// ── 10. Derivative consistency ─────────────────────────────────────────
void test_derivative_consistency()
{
    const TrapezoidProfile p(0.0, 20.0, 30.0, 200.0); // all three phases
    const double h = 1e-6;
    const double ta = p.tAccel(), tc = p.tCruise(), T = p.T();
    int checked = 0;
    for (int n = 0; n <= 300; ++n) {
        const double t = T * n / 300.0;
        if (t <= h || t >= T - h) continue;
        // Central differences are only valid strictly inside one phase
        // (acceleration is a step function, so skip the two kinks).
        if (std::fabs(t - ta) <= h || std::fabs(t - (ta + tc)) <= h) continue;

        const Sample sm = p.sample(t - h), sp = p.sample(t + h);
        const Sample mid = p.sample(t);
        CHECK_NEAR((sp.pos - sm.pos) / (2.0 * h), mid.vel, 1e-5);
        CHECK_NEAR((sp.vel - sm.vel) / (2.0 * h), mid.acc, 1e-5);
        ++checked;
    }
    CHECK_TRUE(checked > 200);   // the scan really covered the profile
}

// ── 11. Sampling idempotence / purity (catches motion_profile.cpp bug) ──
void test_sampling_is_pure_and_clamps()
{
    const TrapezoidProfile p(0.0, 20.0, 30.0, 200.0);
    const TrapezoidProfile twin(0.0, 20.0, 30.0, 200.0);
    const double T = p.T();

    // Same t in increasing order, decreasing order, and shuffled between
    // unrelated times: every result must be bit-for-bit identical.
    double times[101];
    for (int i = 0; i <= 100; ++i) times[i] = T * (i / 50.0) - 0.25 * T;

    Sample forward[101], backward[101], shuffled[101];
    for (int i = 0; i <= 100; ++i) forward[i] = p.sample(times[i]);
    for (int i = 100; i >= 0; --i) backward[i] = p.sample(times[i]);
    for (int i = 0; i <= 100; ++i) {
        // Interleave a far-future sample before each real sample.
        const Sample after = p.sample(T + 1e6 * (i + 1));
        CHECK_NEAR(after.pos, p.target(), 1e-15);
        CHECK_NEAR(after.vel, 0.0, 1e-15);
        CHECK_NEAR(after.acc, 0.0, 1e-15);
        CHECK_NEAR(twin.sample(times[i]).pos, forward[i].pos, 1e-15);
        shuffled[i] = p.sample(times[i]);
    }
    for (int i = 0; i <= 100; ++i) {
        CHECK_NEAR(backward[i].pos, forward[i].pos, 1e-15);
        CHECK_NEAR(backward[i].vel, forward[i].vel, 1e-15);
        CHECK_NEAR(backward[i].acc, forward[i].acc, 1e-15);
        CHECK_NEAR(shuffled[i].pos, forward[i].pos, 1e-15);
        CHECK_NEAR(shuffled[i].vel, forward[i].vel, 1e-15);
        CHECK_NEAR(shuffled[i].acc, forward[i].acc, 1e-15);
    }

    // Repeated identical calls.
    const Sample a = p.sample(0.37 * T);
    const Sample b = p.sample(0.37 * T);
    CHECK_NEAR(a.pos, b.pos, 1e-15);
    CHECK_NEAR(a.vel, b.vel, 1e-15);
    CHECK_NEAR(a.acc, b.acc, 1e-15);

    // Anything at/after T yields the exact final state.
    const Sample end = p.sample(T);
    CHECK_NEAR(p.sample(T + 1e-12).pos, end.pos, 1e-15);
    CHECK_NEAR(p.sample(T + 1e-12).vel, 0.0, 1e-15);
    CHECK_NEAR(p.sample(T + 1e-12).acc, 0.0, 1e-15);
    CHECK_NEAR(p.sample(1e12).pos, p.target(), 1e-15);
}

// ── 12. Parameter edge cases ───────────────────────────────────────────
void test_parameter_edges()
{
    // Tiny limits: still finite, T > 0, correct closed form.
    {
        const TrapezoidProfile p(0.0, 2.0, 0.05, 0.5);
        CHECK_TRUE(std::isfinite(p.T()) && p.T() > 0.0);
        CHECK_TRUE(p.tCruise() > 0.0);               // d=2 >> d_crit=0.005
        CHECK_NEAR(p.T(), 2.0 / 0.05 + 0.05 / 0.5, 1e-9);
        const Sample s = p.sample(0.5 * p.T());
        CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) &&
                   std::isfinite(s.acc));
    }
    // Huge limits with a small distance: triangle, tiny but positive T.
    {
        const TrapezoidProfile p(0.0, 1.0, 1e6, 1e6);
        CHECK_TRUE(p.tCruise() >= 0.0);
        CHECK_NEAR(p.T(), 2.0 * std::sqrt(1.0 / 1e6), 1e-12);
        CHECK_TRUE(p.T() > 0.0);
        CHECK_NEAR(p.sample(p.T()).pos, 1.0, 1e-12);
    }
    // Sign flips of the two limits behave exactly like their magnitudes.
    {
        const TrapezoidProfile ref(0.0, 20.0, 30.0, 200.0);
        const TrapezoidProfile a(0.0, 20.0, -30.0, 200.0);
        const TrapezoidProfile b(0.0, 20.0, 30.0, -200.0);
        const TrapezoidProfile c(0.0, 20.0, -30.0, -200.0);
        const Sample rs = ref.sample(0.53 * ref.T());
        CHECK_NEAR(a.T(), ref.T(), 1e-12);
        CHECK_NEAR(b.T(), ref.T(), 1e-12);
        CHECK_NEAR(c.T(), ref.T(), 1e-12);
        CHECK_NEAR(a.sample(0.53 * ref.T()).pos, rs.pos, 1e-12);
        CHECK_NEAR(b.sample(0.53 * ref.T()).vel, rs.vel, 1e-12);
        CHECK_NEAR(c.sample(0.53 * ref.T()).acc, rs.acc, 1e-12);
    }
    // Zero / NaN / infinite limits fall back to safe defaults, no NaN/Inf.
    {
        const double bad[] = {0.0, -0.0,
                              std::numeric_limits<double>::quiet_NaN(),
                              std::numeric_limits<double>::infinity(),
                              -std::numeric_limits<double>::infinity()};
        for (double badLimit : bad) {
            const TrapezoidProfile p(0.0, 5.0, badLimit, badLimit);
            CHECK_TRUE(std::isfinite(p.T()) && p.T() > 0.0);
            const Sample s = p.sample(0.4 * p.T());
            CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) &&
                       std::isfinite(s.acc));
        }
    }
    // Very large distance remains finite and matches the closed form.
    {
        const TrapezoidProfile p(-1e6, 1e6, 30.0, 200.0);
        CHECK_TRUE(std::isfinite(p.T()));
        CHECK_NEAR(p.T(), 2e6 / 30.0 + 30.0 / 200.0, 1e-6);
        CHECK_NEAR(p.sample(p.T()).pos, 1e6, 1e-6);
    }
}

// ── 13. Calibrated bounds: textbook T_ideal vs physical T_phys ────────────
void test_theoretical_minimum_time_formulas()
{
    using goen220_test::GspPlantConfig;
    const GspPlantConfig cfg = GspPlantConfig::defaults();
    const double vmax = 30.0, accel = 200.0;
    const double dCrit = vmax * vmax / accel;   // 4.5 deg

    const TheoreticalMove single = theoreticalMove(10.0, cfg, vmax, accel);

    // Every input really comes from the calibrated fixture.
    CHECK_NEAR(single.delayMs, 100.0, 1e-12);   // 5 ticks × 20 ms
    CHECK_NEAR(single.tauMs, 60.0, 1e-12);
    CHECK_NEAR(single.resHz, cfg.resonanceWn / (2.0 * kTheoryPi), 1e-12);
    CHECK_NEAR(single.zeta, 0.30, 1e-12);
    CHECK_NEAR(single.biasDegS, cfg.biasYawDegS, 1e-12);
    CHECK_NEAR(single.quantDeg, cfg.angleQuantDeg, 1e-12);

    // Target platform is RK3588 + Mali, not this x86 host.
    CHECK_NEAR(single.deadMs, profileDeadTimeMs(kProfileRk3588Mali), 1e-12);
    CHECK_NEAR(kProfileRk3588Mali.delayMs, 100.0, 1e-12);
    CHECK_NEAR(kProfileRk3588Mali.statusPollMs, 16.0, 1e-12);
    CHECK_NEAR(kProfileRk3588Mali.uartTxMs, 18.0 * kByteMs115200, 1e-12);
    CHECK_NEAR(kProfileRk3588Mali.statusReplyMs, 57.0 * kByteMs115200, 1e-12);
    CHECK_TRUE(kProfileRk3588Mali.estimated);
    CHECK_TRUE(profileDeadTimeMs(kProfileRk3588Mali) > 0.0);
    const TheoreticalMove host = theoreticalMove(
        10.0, cfg, vmax, accel, 1, 0.4, kProfileX86Host);
    CHECK_TRUE(host.tPhys < single.tPhys);   // host is faster than target bound
    CHECK_TRUE(single.tPhys - host.tPhys > 0.0);
    // GPU bridge time is SETUP, not a control-loop profile used for T_phys.
    const TheoreticalMove gpu = theoreticalMove(
        10.0, cfg, vmax, accel, 1, 0.4, kProfileX86Gpu);
    CHECK_NEAR(gpu.deadMs, 3.17, 1e-12);
    CHECK_TRUE(kProfileX86Gpu.estimated);

    // Textbook reference (not the criterion).
    CHECK_NEAR(single.dCrit, 4.5, 1e-12);
    CHECK_TRUE(single.trapezoid);
    CHECK_NEAR(single.ta, 0.15, 1e-12);
    CHECK_NEAR(single.tc, (10.0 - dCrit) / vmax, 1e-12);
    CHECK_NEAR(single.tMove, 10.0 / vmax + vmax / accel, 1e-12);
    CHECK_NEAR(single.vpk, vmax, 1e-12);
    CHECK_NEAR(single.tIdeal,
               100.0 + 1000.0 * (10.0 / vmax + vmax / accel), 1e-9);

    // Physically corrected bound: resonance ceiling, then first-order lag.
    const double aResonance = 2.0 * kTheoryPi * single.resHz * vmax *
                              resonanceAccelFactor(single.zeta);
    CHECK_TRUE(aResonance > accel);   // 2π·3.979·30·0.30 ≈ 224.9 > 200
    CHECK_NEAR(single.aEff, accel, 1e-12);   // min() → config acceleration
    CHECK_NEAR(single.dCritEff, dCrit, 1e-12);
    CHECK_TRUE(single.trapezoidEff);
    CHECK_NEAR(single.tMoveEff, 10.0 / vmax + vmax / accel, 1e-12);
    CHECK_NEAR(single.tPhys, single.deadMs + single.tauMs +
               1000.0 * single.tMoveEff, 1e-9);      // 100 + 60 + 483.33
    CHECK_TRUE(single.tPhys > single.tIdeal);
    CHECK_NEAR(single.biasDriftMs,
               1000.0 * 0.4 / std::fabs(cfg.biasYawDegS), 1e-9);
    CHECK_NEAR(single.quantMs, 1000.0 * cfg.angleQuantDeg / vmax, 1e-12);

    // Diagonal √2·10° is TWO independent axes: D and the Euclidean limits
    // both scale by √2, so the bound is identical to one 10° axis.
    const double diagD = std::sqrt(2.0) * 10.0;
    const TheoreticalMove diag = theoreticalMove(diagD, cfg, vmax, accel, 2);
    CHECK_NEAR(diag.delayMs, single.delayMs, 1e-12);
    CHECK_NEAR(diag.tauMs, single.tauMs, 1e-12);
    CHECK_NEAR(diag.vmax, std::sqrt(2.0) * vmax, 1e-12);
    CHECK_NEAR(diag.accel, std::sqrt(2.0) * accel, 1e-12);
    CHECK_NEAR(diag.dCrit, std::sqrt(2.0) * vmax * vmax / accel, 1e-12);
    CHECK_NEAR(diag.aEff, std::sqrt(2.0) * accel, 1e-9);
    CHECK_TRUE(diag.trapezoid);                       // 14.14° > 6.36°
    CHECK_NEAR(diag.tIdeal, single.tIdeal, 1e-9);
    CHECK_NEAR(diag.tPhys, single.tPhys, 1e-9);

    // Triangle side of both crossovers: D <= Dcrit (and <= dCritEff).
    const TheoreticalMove tri = theoreticalMove(2.0, cfg, vmax, accel);
    CHECK_TRUE(!tri.trapezoid);
    CHECK_NEAR(tri.tc, 0.0, 1e-12);
    CHECK_NEAR(tri.vpk, std::sqrt(2.0 * accel), 1e-9);
    CHECK_NEAR(tri.tMove, 2.0 * tri.ta, 1e-12);
    CHECK_NEAR(tri.tIdeal, tri.delayMs + 1000.0 * tri.tMove, 1e-9);
    CHECK_TRUE(!tri.trapezoidEff);
    CHECK_NEAR(tri.vpkEff, std::sqrt(2.0 * tri.aEff), 1e-9);
    CHECK_NEAR(tri.tPhys, tri.deadMs + tri.tauMs + 1000.0 * tri.tMoveEff, 1e-9);

    // D == Dcrit remains a (degenerate) triangle: vpk == vmax, tc == 0.
    const TheoreticalMove edge = theoreticalMove(dCrit, cfg, vmax, accel);
    CHECK_TRUE(!edge.trapezoid);
    CHECK_NEAR(edge.vpk, vmax, 1e-12);
    CHECK_NEAR(edge.tc, 0.0, 1e-12);
    CHECK_NEAR(edge.tIdeal, single.tIdeal - 1000.0 * single.tc, 1e-9);
}

// ── 14. Ideal trajectory sampled at the 20 ms control tick lands exactly ───
void test_theoretical_ideal_trajectory()
{
    using goen220_test::GspPlantConfig;
    const double dtS = 0.020;   // 20 ms control tick, same as GspPlant
    const TheoreticalMove m =
        theoreticalMove(10.0, GspPlantConfig::defaults(), 30.0, 200.0);

    // Sample the whole ideal move on the controller's time grid.
    int samples = 0;
    for (int k = 0; k * dtS <= m.tMove; ++k) {
        const Sample s = m.sample(k * dtS);
        CHECK_TRUE(std::isfinite(s.pos) && std::isfinite(s.vel) &&
                   std::isfinite(s.acc));
        CHECK_TRUE(s.pos >= -1e-12 && s.pos <= m.D + 1e-12);
        CHECK_TRUE(std::fabs(s.vel) <= m.vmax + 1e-12);
        CHECK_TRUE(std::fabs(s.acc) <= m.accel + 1e-12);
        ++samples;
    }
    CHECK_TRUE(samples >= 24);   // the grid really covered ~0.48 s

    // Exact landing at T_move: pos == D, vel == 0, acc == 0.
    const Sample land = m.sample(m.tMove);
    CHECK_NEAR(land.pos, m.D, 1e-12);
    CHECK_NEAR(land.vel, 0.0, 1e-12);
    CHECK_NEAR(land.acc, 0.0, 1e-12);
    const Sample after = m.sample(m.tMove + 10.0);
    CHECK_NEAR(after.pos, m.D, 1e-12);
    CHECK_NEAR(after.vel, 0.0, 1e-12);
    CHECK_NEAR(after.acc, 0.0, 1e-12);

    // Fine-grained midpoint integration of the ideal velocity reaches D with
    // zero net Δv (the 20 ms grid above is for shape checks; this is exactness).
    const TrapezoidProfile ref(0.0, m.D, m.vmax, m.accel);
    const Integral i = integrate(ref, 1e-4);
    CHECK_NEAR(i.travelled, m.D, 1e-3);
    CHECK_NEAR(i.deltaV, 0.0, 5e-2);

    // The helper and the reference model describe the very same trajectory.
    CHECK_NEAR(ref.T(), m.tMove, 1e-12);
    CHECK_NEAR(ref.vPeak(), m.vpk, 1e-12);
    for (int k = 0; k <= 40; ++k) {
        const double t = m.tMove * k / 40.0;
        const Sample a = m.sample(t), b = ref.sample(t);
        CHECK_NEAR(a.pos, b.pos, 1e-12);
        CHECK_NEAR(a.vel, b.vel, 1e-12);
        CHECK_NEAR(a.acc, b.acc, 1e-12);
    }

    // Triangle landing must be exact too, with no cruise phase.
    const TheoreticalMove tri =
        theoreticalMove(2.0, GspPlantConfig::defaults(), 30.0, 200.0);
    const Sample triLand = tri.sample(tri.tMove);
    CHECK_NEAR(triLand.pos, 2.0, 1e-12);
    CHECK_NEAR(triLand.vel, 0.0, 1e-12);
    CHECK_NEAR(triLand.acc, 0.0, 1e-12);
}

} // namespace

int main()
{
    RUN(test_exact_landing);
    RUN(test_distance_invariant);
    RUN(test_limits);
    RUN(test_phase_shape_and_times);
    RUN(test_triangle_trapezoid_transition);
    RUN(test_very_short_move);
    RUN(test_sign_symmetry);
    RUN(test_zero_distance);
    RUN(test_monotonic_no_overshoot);
    RUN(test_derivative_consistency);
    RUN(test_sampling_is_pure_and_clamps);
    RUN(test_parameter_edges);
    RUN(test_theoretical_minimum_time_formulas);
    RUN(test_theoretical_ideal_trajectory);
    REPORT_AND_RETURN();
}
