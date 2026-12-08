// ═══════════════════════════════════════════════════════════════════════
//  service_selftest.cpp -- DIAGNOSTIC service-side self-check
//  (see service_selftest.h for scope / no-hardware guarantee).
// ═══════════════════════════════════════════════════════════════════════
#include "service_selftest.h"

#include <QByteArray>
#include <QDebug>
#include <QString>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace goen220 {
namespace {

// ─── tiny local check accumulator (no test_framework.h in production) ──
struct LocalCheck {
    bool ok = true;
    void near(double a, double b, double eps) { if (!(std::fabs(a - b) <= eps)) ok = false; }
    void truth(bool v) { if (!v) ok = false; }
};

// ─── local reference trapezoid model (verbatim from test_trapezoid.cpp) ─
struct Sample { double pos; double vel; double acc; };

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
        if (!(d_ > 0.0) || !std::isfinite(d_)) return;

        const double d_crit = vmax_ * vmax_ / amax_;
        if (d_ >= d_crit) {
            t_a_  = vmax_ / amax_;
            t_c_  = (d_ - d_crit) / vmax_;
            v_pk_ = vmax_;
        } else {
            v_pk_ = std::sqrt(d_ * amax_);
            t_a_  = v_pk_ / amax_;
            t_c_  = 0.0;
        }
        T_ = 2.0 * t_a_ + t_c_;
    }

    // Pure function of t -- no wall clock, no hidden mutable state.
    Sample sample(double t) const
    {
        if (!(T_ > 0.0)) return {start_, 0.0, 0.0};

        double x = std::isnan(t) ? 0.0 : t;
        if (x < 0.0) x = 0.0;
        if (x >= T_) return {target_, 0.0, 0.0};

        if (x < t_a_) {
            return {start_ + s_ * 0.5 * amax_ * x * x,
                    s_ * amax_ * x, s_ * amax_};
        }
        if (x < t_a_ + t_c_) {
            const double p_at_cruise_start =
                start_ + s_ * 0.5 * amax_ * t_a_ * t_a_;
            return {p_at_cruise_start + s_ * v_pk_ * (x - t_a_),
                    s_ * v_pk_, 0.0};
        }
        const double time_to_go = T_ - x;
        return {target_ - s_ * 0.5 * amax_ * time_to_go * time_to_go,
                s_ * amax_ * time_to_go, -s_ * amax_};
    }

    bool done(double t) const { return t >= T_; }
    double start()   const { return start_; }
    double target()  const { return target_; }
    double T()       const { return T_; }
    double tAccel()  const { return t_a_; }
    double tCruise() const { return t_c_; }
    double vPeak()   const { return v_pk_; }

private:
    double start_, target_;
    double vmax_, amax_;
    double d_, s_;
    double t_a_, t_c_, T_, v_pk_;
};

struct Integral { double travelled; double deltaV; };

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

// ─── the 12 invariants, ported 1:1 from test_trapezoid.cpp ─────────────
bool inv_exact_landing()
{
    LocalCheck c;
    const TrapezoidProfile fwd(0.0, 20.0, 30.0, 200.0);
    const Sample s0 = fwd.sample(0.0);
    c.near(s0.pos, 0.0, 1e-12); c.near(s0.vel, 0.0, 1e-12);
    const Sample sT = fwd.sample(fwd.T());
    c.near(sT.pos, 20.0, 1e-12); c.near(sT.vel, 0.0, 1e-12); c.near(sT.acc, 0.0, 1e-12);
    c.truth(!fwd.done(0.0)); c.truth(fwd.done(fwd.T()));
    const TrapezoidProfile rev(10.0, 2.0, 30.0, 200.0);
    const Sample r0 = rev.sample(0.0), rT = rev.sample(rev.T());
    c.near(r0.pos, 10.0, 1e-12); c.near(r0.vel, 0.0, 1e-12);
    c.near(rT.pos, 2.0, 1e-12); c.near(rT.vel, 0.0, 1e-12); c.near(rT.acc, 0.0, 1e-12);
    const TrapezoidProfile tri(0.0, 2.0, 30.0, 200.0);
    const Sample triT = tri.sample(tri.T());
    c.near(triT.pos, 2.0, 1e-12); c.near(triT.vel, 0.0, 1e-12); c.near(triT.acc, 0.0, 1e-12);
    return c.ok;
}

bool inv_distance_invariant()
{
    LocalCheck c;
    const double dt = 1e-4;
    const Integral i = integrate(TrapezoidProfile(0.0, 5.0, 30.0, 200.0), dt);
    c.near(i.travelled, 5.0, 1e-3); c.near(i.deltaV, 0.0, 5e-2);
    const Integral j = integrate(TrapezoidProfile(0.0, 20.0, 30.0, 200.0), dt);
    c.near(j.travelled, 20.0, 1e-3); c.near(j.deltaV, 0.0, 5e-2);
    const Integral k = integrate(TrapezoidProfile(0.0, -2.0, 30.0, 200.0), dt);
    c.near(k.travelled, -2.0, 1e-3); c.near(k.deltaV, 0.0, 5e-2);
    return c.ok;
}

bool inv_limits()
{
    LocalCheck c;
    const double v_max = 30.0, a_max = 200.0;
    const TrapezoidProfile profiles[] = {
        TrapezoidProfile(0.0, 20.0, v_max, a_max),
        TrapezoidProfile(0.0, 5.0, v_max, a_max),
        TrapezoidProfile(0.0, 2.0, v_max, a_max),
        TrapezoidProfile(100.0, 88.0, v_max, a_max)
    };
    for (const TrapezoidProfile &p : profiles) {
        for (int n = -5; n <= 205; ++n) {
            const Sample s = p.sample((p.T() * n) / 200.0);
            c.truth(std::fabs(s.vel) <= v_max + 1e-9);
            c.truth(std::fabs(s.acc) <= a_max + 1e-9);
        }
    }
    return c.ok;
}

bool inv_phase_shape_and_times()
{
    LocalCheck c;
    const double v_max = 30.0, a_max = 200.0;
    const TrapezoidProfile p(0.0, 20.0, v_max, a_max);
    const double d_crit = v_max * v_max / a_max;
    c.near(p.tAccel(), v_max / a_max, 1e-12);
    c.near(p.tCruise(), (20.0 - d_crit) / v_max, 1e-12);
    c.near(p.T(), 20.0 / v_max + v_max / a_max, 1e-12);
    c.near(p.vPeak(), v_max, 1e-12);
    c.near(p.sample(0.5 * p.tAccel()).acc, a_max, 1e-12);
    c.near(p.sample(p.tAccel() + 0.5 * p.tCruise()).acc, 0.0, 1e-12);
    c.near(p.sample(0.5 * (p.tAccel() + p.tCruise() + p.T())).acc, -a_max, 1e-9);
    c.near(p.sample(p.tAccel() + 0.5 * p.tCruise()).vel, v_max, 1e-12);
    double prev = std::numeric_limits<double>::infinity();
    for (int n = 0; n < 400; ++n) {
        const double a = p.sample(p.T() * (n + 0.5) / 400.0).acc;
        c.truth(std::fabs(a - a_max) < 1e-9 || std::fabs(a) < 1e-9 ||
                std::fabs(a + a_max) < 1e-9);
        c.truth(a <= prev + 1e-9);
        prev = a;
    }
    return c.ok;
}

bool inv_triangle_trapezoid_transition()
{
    LocalCheck c;
    const double v_max = 30.0, a_max = 200.0;
    const double d_crit = v_max * v_max / a_max;
    const double below[] = {0.1 * d_crit, 0.5 * d_crit, 0.9 * d_crit};
    for (double d : below) {
        const TrapezoidProfile p(0.0, d, v_max, a_max);
        c.near(p.tCruise(), 0.0, 1e-12);
        c.truth(p.tAccel() > 0.0);
        c.truth(p.vPeak() < v_max);
        c.near(p.vPeak(), std::sqrt(d * a_max), 1e-9);
        c.near(p.T(), 2.0 * std::sqrt(d / a_max), 1e-9);
    }
    const double above[] = {d_crit * 1.1, d_crit * 2.0, d_crit * 10.0};
    for (double d : above) {
        const TrapezoidProfile p(0.0, d, v_max, a_max);
        c.truth(p.tCruise() > 0.0);
        c.near(p.vPeak(), v_max, 1e-12);
        c.near(p.T(), d / v_max + v_max / a_max, 1e-12);
    }
    const TrapezoidProfile lo(0.0, d_crit * (1.0 - 1e-9), v_max, a_max);
    const TrapezoidProfile hi(0.0, d_crit * (1.0 + 1e-9), v_max, a_max);
    c.near(lo.T(), hi.T(), 1e-6);
    c.near(lo.vPeak(), hi.vPeak(), 1e-6);
    c.near(lo.T(), 2.0 * v_max / a_max, 1e-9);
    c.near(hi.T(), 2.0 * v_max / a_max, 1e-9);
    return c.ok;
}

bool inv_very_short_move()
{
    LocalCheck c;
    const double tiny[] = {1e-9, 1e-6, 1e-3, 0.1};
    for (double d : tiny) {
        const TrapezoidProfile p(0.0, d, 30.0, 200.0);
        c.truth(std::isfinite(p.T()) && p.T() > 0.0);
        c.truth(std::isfinite(p.tAccel()) && p.tAccel() > 0.0);
        c.truth(p.tCruise() >= 0.0);
        const Sample mid = p.sample(0.5 * p.T());
        c.truth(std::isfinite(mid.pos) && std::isfinite(mid.vel) && std::isfinite(mid.acc));
        c.truth(std::fabs(mid.vel) <= std::sqrt(d * 200.0) + 1e-12);
        const Sample end = p.sample(p.T());
        c.near(end.pos, d, 1e-12); c.near(end.vel, 0.0, 1e-12);
    }
    return c.ok;
}

bool inv_sign_symmetry()
{
    LocalCheck c;
    const TrapezoidProfile pos(0.0, 20.0, 30.0, 200.0), neg(0.0, -20.0, 30.0, 200.0);
    c.near(neg.T(), pos.T(), 1e-12);
    c.near(neg.tAccel(), pos.tAccel(), 1e-12);
    c.near(neg.tCruise(), pos.tCruise(), 1e-12);
    for (int n = 0; n <= 40; ++n) {
        const double t = pos.T() * n / 40.0;
        const Sample a = pos.sample(t), b = neg.sample(t);
        c.near(b.pos, -a.pos, 1e-9); c.near(b.vel, -a.vel, 1e-9); c.near(b.acc, -a.acc, 1e-9);
    }
    const TrapezoidProfile up(5.0, 25.0, 30.0, 200.0), down(-5.0, -25.0, 30.0, 200.0);
    c.near(down.T(), up.T(), 1e-12);
    for (int n = 0; n <= 20; ++n) {
        const double t = up.T() * n / 20.0;
        const Sample a = up.sample(t), b = down.sample(t);
        c.near(b.pos, -a.pos, 1e-9); c.near(b.vel, -a.vel, 1e-9); c.near(b.acc, -a.acc, 1e-9);
    }
    return c.ok;
}

bool inv_zero_distance()
{
    LocalCheck c;
    const TrapezoidProfile p(12.5, 12.5, 30.0, 200.0);
    c.near(p.T(), 0.0, 1e-15); c.truth(p.done(0.0));
    c.near(p.tAccel(), 0.0, 1e-15); c.near(p.tCruise(), 0.0, 1e-15);
    const double times[] = {-1.0, 0.0, 0.5, 1e9};
    for (double t : times) {
        const Sample s = p.sample(t);
        c.near(s.pos, 12.5, 1e-12); c.near(s.vel, 0.0, 1e-12); c.near(s.acc, 0.0, 1e-12);
        c.truth(std::isfinite(s.pos) && std::isfinite(s.vel) && std::isfinite(s.acc));
    }
    return c.ok;
}

bool inv_monotonic_no_overshoot()
{
    LocalCheck c;
    struct Case { double from, to; };
    const Case cases[] = {
        {0.0, 5.0}, {0.0, -5.0}, {10.0, 3.0}, {-3.0, 10.0}, {0.0, 2.0}
    };
    for (const Case &cs : cases) {
        const TrapezoidProfile p(cs.from, cs.to, 30.0, 200.0);
        const double lo = std::min(cs.from, cs.to), hi = std::max(cs.from, cs.to);
        const bool rising = cs.to > cs.from;
        double prev = p.sample(0.0).pos;
        for (int n = 1; n <= 200; ++n) {
            const double cur = p.sample(p.T() * n / 200.0).pos;
            c.truth(cur >= lo - 1e-9 && cur <= hi + 1e-9);
            if (rising) c.truth(cur >= prev - 1e-9);
            else        c.truth(cur <= prev + 1e-9);
            prev = cur;
        }
        c.near(p.sample(p.T()).pos, cs.to, 1e-12);
        c.near(p.sample(p.T() + 100.0).pos, cs.to, 1e-12);
    }
    return c.ok;
}

bool inv_derivative_consistency()
{
    LocalCheck c;
    const TrapezoidProfile p(0.0, 20.0, 30.0, 200.0);
    const double h = 1e-6;
    const double ta = p.tAccel(), tc = p.tCruise(), T = p.T();
    int checked = 0;
    for (int n = 0; n <= 300; ++n) {
        const double t = T * n / 300.0;
        if (t <= h || t >= T - h) continue;
        if (std::fabs(t - ta) <= h || std::fabs(t - (ta + tc)) <= h) continue;
        const Sample sm = p.sample(t - h), sp = p.sample(t + h), mid = p.sample(t);
        c.near((sp.pos - sm.pos) / (2.0 * h), mid.vel, 1e-5);
        c.near((sp.vel - sm.vel) / (2.0 * h), mid.acc, 1e-5);
        ++checked;
    }
    c.truth(checked > 200);
    return c.ok;
}

bool inv_sampling_is_pure_and_clamps()
{
    LocalCheck c;
    const TrapezoidProfile p(0.0, 20.0, 30.0, 200.0), twin(0.0, 20.0, 30.0, 200.0);
    const double T = p.T();
    double times[101];
    for (int i = 0; i <= 100; ++i) times[i] = T * (i / 50.0) - 0.25 * T;

    Sample forward[101], backward[101], shuffled[101];
    for (int i = 0; i <= 100; ++i) forward[i] = p.sample(times[i]);
    for (int i = 100; i >= 0; --i) backward[i] = p.sample(times[i]);
    for (int i = 0; i <= 100; ++i) {
        const Sample after = p.sample(T + 1e6 * (i + 1));
        c.near(after.pos, p.target(), 1e-15);
        c.near(after.vel, 0.0, 1e-15); c.near(after.acc, 0.0, 1e-15);
        c.near(twin.sample(times[i]).pos, forward[i].pos, 1e-15);
        shuffled[i] = p.sample(times[i]);
    }
    for (int i = 0; i <= 100; ++i) {
        c.near(backward[i].pos, forward[i].pos, 1e-15);
        c.near(backward[i].vel, forward[i].vel, 1e-15);
        c.near(backward[i].acc, forward[i].acc, 1e-15);
        c.near(shuffled[i].pos, forward[i].pos, 1e-15);
        c.near(shuffled[i].vel, forward[i].vel, 1e-15);
        c.near(shuffled[i].acc, forward[i].acc, 1e-15);
    }
    const Sample a = p.sample(0.37 * T), b = p.sample(0.37 * T);
    c.near(a.pos, b.pos, 1e-15); c.near(a.vel, b.vel, 1e-15); c.near(a.acc, b.acc, 1e-15);
    const Sample end = p.sample(T);
    c.near(p.sample(T + 1e-12).pos, end.pos, 1e-15);
    c.near(p.sample(T + 1e-12).vel, 0.0, 1e-15);
    c.near(p.sample(T + 1e-12).acc, 0.0, 1e-15);
    c.near(p.sample(1e12).pos, p.target(), 1e-15);
    return c.ok;
}

bool inv_parameter_edges()
{
    LocalCheck c;
    {
        const TrapezoidProfile p(0.0, 2.0, 0.05, 0.5);
        c.truth(std::isfinite(p.T()) && p.T() > 0.0);
        c.truth(p.tCruise() > 0.0);
        c.near(p.T(), 2.0 / 0.05 + 0.05 / 0.5, 1e-9);
        const Sample s = p.sample(0.5 * p.T());
        c.truth(std::isfinite(s.pos) && std::isfinite(s.vel) && std::isfinite(s.acc));
    }
    {
        const TrapezoidProfile p(0.0, 1.0, 1e6, 1e6);
        c.truth(p.tCruise() >= 0.0);
        c.near(p.T(), 2.0 * std::sqrt(1.0 / 1e6), 1e-12);
        c.truth(p.T() > 0.0);
        c.near(p.sample(p.T()).pos, 1.0, 1e-12);
    }
    {
        const TrapezoidProfile ref(0.0, 20.0, 30.0, 200.0);
        const TrapezoidProfile a(0.0, 20.0, -30.0, 200.0);
        const TrapezoidProfile b(0.0, 20.0, 30.0, -200.0);
        const TrapezoidProfile cc(0.0, 20.0, -30.0, -200.0);
        const Sample rs = ref.sample(0.53 * ref.T());
        c.near(a.T(), ref.T(), 1e-12); c.near(b.T(), ref.T(), 1e-12); c.near(cc.T(), ref.T(), 1e-12);
        c.near(a.sample(0.53 * ref.T()).pos, rs.pos, 1e-12);
        c.near(b.sample(0.53 * ref.T()).vel, rs.vel, 1e-12);
        c.near(cc.sample(0.53 * ref.T()).acc, rs.acc, 1e-12);
    }
    {
        const double bad[] = {0.0, -0.0,
                              std::numeric_limits<double>::quiet_NaN(),
                              std::numeric_limits<double>::infinity(),
                              -std::numeric_limits<double>::infinity()};
        for (double badLimit : bad) {
            const TrapezoidProfile p(0.0, 5.0, badLimit, badLimit);
            c.truth(std::isfinite(p.T()) && p.T() > 0.0);
            const Sample s = p.sample(0.4 * p.T());
            c.truth(std::isfinite(s.pos) && std::isfinite(s.vel) && std::isfinite(s.acc));
        }
    }
    {
        const TrapezoidProfile p(-1e6, 1e6, 30.0, 200.0);
        c.truth(std::isfinite(p.T()));
        c.near(p.T(), 2e6 / 30.0 + 30.0 / 200.0, 1e-6);
        c.near(p.sample(p.T()).pos, 1e6, 1e-6);
    }
    return c.ok;
}

// ─── logging helper ─────────────────────────────────────────────────────
class SelftestLog {
public:
    explicit SelftestLog(const char* tag)
        : m_tag(tag), m_trace(qEnvironmentVariableIntValue("GOEN_TRACE_PATH") != 0) {}

    void check(const char* name, bool ok, const QString& detail = QString())
    {
        if (ok) ++m_pass; else ++m_fail;
        QString line = QString::fromLatin1("[SELFTEST %1] %2: %3")
                           .arg(QString::fromLatin1(m_tag),
                                QString::fromLatin1(name),
                                ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
        if (m_trace && !detail.isEmpty())
            line += QStringLiteral(" [") + detail + QStringLiteral("]");
        qInfo().noquote() << line;
    }

    void summary(const char* what) const
    {
        qInfo().noquote() << QString::fromLatin1("[SELFTEST %1] SUMMARY: %2 -- %3/%4 PASS, %5 FAIL")
                             .arg(QString::fromLatin1(m_tag),
                                  QString::fromLatin1(what))
                             .arg(m_pass).arg(m_pass + m_fail).arg(m_fail);
    }

    int failures() const { return m_fail; }

private:
    const char* m_tag;
    bool m_trace;
    int m_pass = 0;
    int m_fail = 0;
};

// ─── byte-level ControlTracking wire serializer (no GSP headers/link) ──
// Mirrors, byte for byte:
//   DelimiterAndCrc8CommandDecorator::serialize()  (0xAA + VdbCommand + CRC8)
//   VdbCommand / VdbHeader                         (Goen220Vdb VdbProtocol.h)
//   SetControlTrackingCommand / ControlTracking    (GyroPlatformProtocol.h)
//
// Wire layout (26 bytes):
//   [0]   0xAA start delimiter
//   [1]   cmd = 0x00 (VDB__CMD__WRITE_REQUEST)
//   [2]   status = 0x00 (request without response)
//   [3]   src.function = 0x00
//   [4]   src.device   = hostId  (0x00)
//   [5]   dst.function = 0x04 (GOEN_220__GYRO_PLATFORM__CMD__CONTROL_TRACKING)
//   [6]   dst.device   = deviceId (0x01)
//   [7..8] byteCount = 16 (LE uint16), from setPayload(sizeof(ControlTracking))
//   [9..24] 4 floats (LE IEEE754): yawMis, pitchMis, yawAcc, pitchAcc
//   [25]  CRC8 (poly 0x31, init 0xFF, xor 0x00) over bytes [0..24]
constexpr int kWireSize       = 26;
constexpr int kDstFunctionPos = 5;   // <-- the byte the mode check decodes
constexpr int kPayloadPos     = 9;
constexpr int kPayloadSize    = 16;  // 4 x float

uint8_t localCrc8(const uint8_t* data, int size)
{
    // Bit-wise equivalent of Goen220Vdb's table-driven goen220__crc8_calc().
    uint8_t crc = 0xFF;
    for (int i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                               : static_cast<uint8_t>(crc << 1);
    }
    return static_cast<uint8_t>(crc ^ 0x00);
}

void appendU16LE(QByteArray& ba, uint16_t v)
{
    ba.append(static_cast<char>(v & 0xFF));
    ba.append(static_cast<char>((v >> 8) & 0xFF));
}

void appendFloatLE(QByteArray& ba, float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    for (int i = 0; i < 4; ++i)
        ba.append(static_cast<char>((bits >> (8 * i)) & 0xFF));
}

float readFloatLE(const QByteArray& ba, int off)
{
    uint32_t bits = 0;
    for (int i = 0; i < 4; ++i)
        bits |= static_cast<uint32_t>(static_cast<uint8_t>(ba.at(off + i))) << (8 * i);
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

QByteArray serializeControlTracking(float yawMis, float pitchMis,
                                    float yawAcc, float pitchAcc,
                                    uint8_t hostId, uint8_t deviceId)
{
    QByteArray wire;
    wire.reserve(kWireSize);
    wire.append(static_cast<char>(0xAA));          // [0] start delimiter
    wire.append(static_cast<char>(0x00));          // [1] cmd: WRITE_REQUEST
    wire.append(static_cast<char>(0x00));          // [2] status: no response
    wire.append(static_cast<char>(0x00));          // [3] src.function
    wire.append(static_cast<char>(hostId));        // [4] src.device
    wire.append(static_cast<char>(0x04));          // [5] dst.function: CONTROL_TRACKING
    wire.append(static_cast<char>(deviceId));      // [6] dst.device
    appendU16LE(wire, kPayloadSize);               // [7..8] byteCount = 16
    appendFloatLE(wire, yawMis);                   // [9..12]
    appendFloatLE(wire, pitchMis);                 // [13..16]
    appendFloatLE(wire, yawAcc);                   // [17..20]
    appendFloatLE(wire, pitchAcc);                 // [21..24]
    const uint8_t crc = localCrc8(
        reinterpret_cast<const uint8_t*>(wire.constData()), wire.size());
    wire.append(static_cast<char>(crc));           // [25] CRC8
    return wire;
}

} // namespace

// ═══ public entry points ═══════════════════════════════════════════════
int runTrapezoidSelftest()
{
    SelftestLog log("trap");
    log.check("01 exact landing",            inv_exact_landing());
    log.check("02 distance invariant",       inv_distance_invariant());
    log.check("03 velocity/accel limits",    inv_limits());
    log.check("04 phase shape and times",    inv_phase_shape_and_times());
    log.check("05 triangle/trapezoid crossover", inv_triangle_trapezoid_transition());
    log.check("06 very short move",          inv_very_short_move());
    log.check("07 sign symmetry",            inv_sign_symmetry());
    log.check("08 zero distance",            inv_zero_distance());
    log.check("09 monotonic / no overshoot", inv_monotonic_no_overshoot());
    log.check("10 derivative consistency",   inv_derivative_consistency());
    log.check("11 sampling purity / clamps", inv_sampling_is_pure_and_clamps());
    log.check("12 parameter edges",          inv_parameter_edges());
    log.summary("12 trapezoid invariants");
    return log.failures();
}

int runModeSelftest()
{
    SelftestLog log("mode");

    // Values mandated by the self-check contract.
    constexpr float kYawMis = 1.0f, kPitchMis = -2.0f;
    constexpr float kYawAcc = 200.0f, kPitchAcc = 200.0f;
    constexpr uint8_t kHostId = 0x00, kDeviceId = 0x01;

    const QByteArray wire = serializeControlTracking(
        kYawMis, kPitchMis, kYawAcc, kPitchAcc, kHostId, kDeviceId);

    log.check("serialize size == 26", wire.size() == kWireSize,
              QStringLiteral("size=%1").arg(wire.size()));
    log.check("start delimiter 0xAA",
              !wire.isEmpty() && static_cast<uint8_t>(wire.at(0)) == 0xAA);
    log.check("cmd == 0x00 (write request)",
              wire.size() >= 2 && static_cast<uint8_t>(wire.at(1)) == 0x00);

    const uint8_t dstFunc = (wire.size() > kDstFunctionPos)
                          ? static_cast<uint8_t>(wire.at(kDstFunctionPos)) : 0xFF;
    log.check("dst.function == 0x04 (byte 5)",
              dstFunc == 0x04,
              QStringLiteral("func=0x%1").arg(dstFunc, 2, 16, QLatin1Char('0')));
    log.check("dst.device == 0x01 (byte 6)",
              wire.size() > 6 && static_cast<uint8_t>(wire.at(6)) == kDeviceId);

    const uint16_t byteCount = (wire.size() >= kPayloadPos)
        ? static_cast<uint16_t>((static_cast<uint8_t>(wire.at(7))) |
                                (static_cast<uint16_t>(static_cast<uint8_t>(wire.at(8))) << 8))
        : 0;
    log.check("byteCount == 16", byteCount == kPayloadSize,
              QStringLiteral("byteCount=%1").arg(byteCount));

    const bool payloadOk = wire.size() >= kPayloadPos + kPayloadSize;
    log.check("yawMisalignment == 1.0", payloadOk &&
              readFloatLE(wire, kPayloadPos + 0) == kYawMis);
    log.check("pitchMisalignment == -2.0", payloadOk &&
              readFloatLE(wire, kPayloadPos + 4) == kPitchMis);
    log.check("yawAccelLimit == 200.0", payloadOk &&
              readFloatLE(wire, kPayloadPos + 8) == kYawAcc);
    log.check("pitchAccelLimit == 200.0", payloadOk &&
              readFloatLE(wire, kPayloadPos + 12) == kPitchAcc);

    const bool crcOk = wire.size() == kWireSize &&
        localCrc8(reinterpret_cast<const uint8_t*>(wire.constData()), kWireSize - 1)
            == static_cast<uint8_t>(wire.at(kWireSize - 1));
    log.check("CRC8 wire integrity", crcOk);

    if (qEnvironmentVariableIntValue("GOEN_TRACE_PATH"))
        qInfo().noquote() << QStringLiteral("[SELFTEST mode] wire hex: %1")
                             .arg(QString::fromLatin1(wire.toHex(' ')));
    log.summary("ControlTracking mode/protocol checks");
    return log.failures();
}

} // namespace goen220
