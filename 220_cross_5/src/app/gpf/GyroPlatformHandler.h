#ifndef GYRO_PLATFORM_HANDLER_H
#define GYRO_PLATFORM_HANDLER_H


#include <QCoreApplication>
#include <QObject>
#include <QMutex>
#include <QTimer>
#include <QVector>
#include <QPair>
#include <QSettings>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "tracker_adapter/vdb_vrt_tracker_adapter_impl.hpp"
#include "track_diag.h"
#include "auto_tuner.h"
#include "platform_identifier.h"
#include "motion_profile.h"
#include "position_controller.h"


// ═══════════════════════════════════════════════════════════════════════════
//  Native STATUS motion trace — Qt-free, deterministic, host-testable.
//
//  This is the data source for the accel/slew/a_real estimators. It is filled
//  ONLY from the real STATUS callbacks (62 Hz angle frames + command marks at
//  the exact issueSpeed() point). No qDebug/[GSP] log parsing, no 1 s log
//  throttle, no 100 Hz RX requirement: the low-frequency ramp is recovered by
//  smoothing >=3 STATUS frames and fitting the FIRST linear segment after the
//  front, before the resonance tail.
//
//  The types are deliberately namespace-scope and dependency-free so the host
//  test can drive the very same estimator without the Qt event loop, the UART
//  or the board. PlatformIdSink owns one instance; PlatformIdentifier can read
//  it through the Sink API (see PlatformIdSink::motionEstimate()).
// ═══════════════════════════════════════════════════════════════════════════
struct PlatformMotionSample
{
    std::int64_t tMs = 0;   // epoch ms of THAT STATUS frame (not log write time)
    double       deg = 0.0; // yaw or internal pitch (−rawX), degrees
};

struct PlatformMotionCmd
{
    std::int64_t tMs = 0;   // epoch ms of the real issueSpeed() call
    double       yaw = 0.0, pitch = 0.0;  // FF setpoint, °/с
};

struct PlatformMotionFront
{
    bool         ok = false;
    std::int64_t tMs = 0;
    double       cmdDegS = 0.0;
    double       accelDegS2 = 0.0;   // dv/dt on first linear segment
    double       aRealDegS2 = 0.0;   // same, stronger low-frequency smoothing
    double       plateauDegS = 0.0;  // attained speed = measured slew plateau
    double       r2 = 0.0, r2Real = 0.0;
    int          points = 0, pointsReal = 0;
    std::string  reason;
};

struct PlatformMotionEstimate
{
    bool   valid = false;
    double accelDegS2 = 0.0, slewDegS = 0.0, aRealDegS2 = 0.0;
    int    fronts = 0, samples = 0;
    double spread = 0.0;   // half-IQR of independent front slopes
    double r2 = 0.0, confidence = 0.0;
    std::string reason, method;
};

class PlatformMotionEstimator
{
public:
    static constexpr int    kRingCapacity   = 512;
    static constexpr int    kCmdCapacity    = 64;
    static constexpr int    kMinFronts      = 3;    // ≥3 independent fronts
    static constexpr int    kMinSmooth      = 3;    // ≥3 STATUS frames
    static constexpr int    kSmoothFrames   = 5;    // ~64 ms @62 Hz ⇒ 12.5 Hz suppressed
    static constexpr int    kSpeedWindow    = 7;    // LS window for v(t) per frame
    static constexpr double kMaxSpreadRatio = 0.50; // half-IQR ≤ 50 % of median
    static constexpr double kMinR2          = 0.60;
    static constexpr std::int64_t kWindowMs      = 600;
    static constexpr std::int64_t kPlateauLoMs   = 250;
    static constexpr std::int64_t kPlateauHiMs   = 500;
    static constexpr double kPlateauMinDegS = 2.0;
    static constexpr double kFrontCmdMin    = 8.0;  // same edge gate as P1/P2
    static constexpr double kOnsetFrac      = 0.12;
    static constexpr double kSegmentEndFrac = 0.90;

    void reset()
    {
        for (int a = 0; a < 2; ++a) { m_count[a] = 0; m_head[a] = 0; }
        m_cmdCount = 0; m_cmdHead = 0;
    }

    void addAngle(int axis, std::int64_t tMs, double deg)
    {
        if (axis != 0 && axis != 1) return;
        if (tMs <= 0 || !std::isfinite(deg)) return;
        PlatformMotionSample &s = m_ang[axis][m_head[axis]];
        s.tMs = tMs; s.deg = deg;
        m_head[axis] = (m_head[axis] + 1) % kRingCapacity;
        if (m_count[axis] < kRingCapacity) ++m_count[axis];
    }

    void addCommand(std::int64_t tMs, double yaw, double pitch)
    {
        if (tMs <= 0 || !std::isfinite(yaw) || !std::isfinite(pitch)) return;
        PlatformMotionCmd &c = m_cmd[m_cmdHead];
        c.tMs = tMs; c.yaw = yaw; c.pitch = pitch;
        m_cmdHead = (m_cmdHead + 1) % kCmdCapacity;
        if (m_cmdCount < kCmdCapacity) ++m_cmdCount;
    }

    // Oldest → newest snapshot of one ring. Undefined/non-monotonic entries
    // are dropped; equal timestamps are kept (stable order).
    std::vector<PlatformMotionSample> samples(int axis) const
    {
        std::vector<PlatformMotionSample> out;
        if (axis != 0 && axis != 1) return out;
        const int n = m_count[axis];
        out.reserve(n);
        for (int i = 0; i < n; ++i)
            out.push_back(m_ang[axis][(m_head[axis] - n + i + kRingCapacity) % kRingCapacity]);
        std::stable_sort(out.begin(), out.end(),
                         [](const PlatformMotionSample &a, const PlatformMotionSample &b)
                         { return a.tMs < b.tMs; });
        return out;
    }

    std::vector<PlatformMotionCmd> commands() const
    {
        std::vector<PlatformMotionCmd> out;
        out.reserve(m_cmdCount);
        for (int i = 0; i < m_cmdCount; ++i)
            out.push_back(m_cmd[(m_cmdHead - m_cmdCount + i + kCmdCapacity) % kCmdCapacity]);
        std::stable_sort(out.begin(), out.end(),
                         [](const PlatformMotionCmd &a, const PlatformMotionCmd &b)
                         { return a.tMs < b.tMs; });
        return out;
    }

    int sampleCount(int axis) const { return (axis == 0 || axis == 1) ? m_count[axis] : 0; }
    int commandCount() const { return m_cmdCount; }

    // Centered running median; k is clamped to an odd value >= kMinSmooth.
    static std::vector<double> medianFilter(const std::vector<double> &in, int k)
    {
        std::vector<double> out;
        out.reserve(in.size());
        if (k < kMinSmooth) k = kMinSmooth;
        if (k % 2 == 0) ++k;
        const int half = k / 2;
        for (size_t i = 0; i < in.size(); ++i) {
            std::vector<double> w;
            const int lo = static_cast<int>(i) - half, hi = static_cast<int>(i) + half;
            for (int j = std::max(0, lo); j <= std::min(static_cast<int>(in.size()) - 1, hi); ++j)
                w.push_back(in[j]);
            std::sort(w.begin(), w.end());
            out.push_back(w.empty() ? 0.0 : w[w.size() / 2]);
        }
        return out;
    }

    static double median(std::vector<double> v)
    {
        if (v.empty()) return 0.0;
        std::sort(v.begin(), v.end());
        const size_t n = v.size();
        return (n % 2) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    }

    static double halfIqr(std::vector<double> v)
    {
        if (v.size() < 2) return 0.0;
        std::sort(v.begin(), v.end());
        return 0.5 * (v[(v.size() - 1) * 3 / 4] - v[(v.size() - 1) / 4]);
    }

    // LS fit with R². Used for v(t) on the ramp and for angle windows.
    static bool fitLine(const std::vector<double> &t, const std::vector<double> &v,
                        double &slope, double &intercept, double &r2)
    {
        const size_t n = std::min(t.size(), v.size());
        if (n < 4) return false;
        double st = 0.0, sv = 0.0;
        for (size_t i = 0; i < n; ++i) { st += t[i]; sv += v[i]; }
        const double mt = st / n, mv = sv / n;
        double sxx = 0.0, sxy = 0.0, syy = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double dt = t[i] - mt, dv = v[i] - mv;
            sxx += dt * dt; sxy += dt * dv; syy += dv * dv;
        }
        if (!(sxx > 0.0) || !(syy > 0.0)) return false;
        slope = sxy / sxx;
        intercept = mv - slope * mt;
        double sse = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const double r = v[i] - (slope * t[i] + intercept);
            sse += r * r;
        }
        r2 = 1.0 - sse / syy;
        return std::isfinite(slope) && std::isfinite(r2);
    }

    // Every independent front, including REJECTED ones (with a reason).
    std::vector<PlatformMotionFront> fronts(int axis) const
    {
        std::vector<PlatformMotionFront> out;
        const auto s = samples(axis);
        const auto c = commands();
        if (s.empty()) return out;
        for (const PlatformMotionCmd &mark : c) {
            const double cmd = (axis == 0) ? mark.yaw : mark.pitch;
            // issueSpeed() is called once per issued step; a zero/low setpoint
            // is a release, not a front. Every significant mark is therefore
            // an INDEPENDENT front, including a repeated same-sign setpoint.
            if (!(std::fabs(cmd) >= kFrontCmdMin)) continue;
            PlatformMotionFront f;
            f.tMs = mark.tMs; f.cmdDegS = cmd;
            const double sign = (cmd >= 0.0) ? 1.0 : -1.0;
            std::vector<PlatformMotionSample> win;
            for (const auto &x : s)
                if (x.tMs >= mark.tMs && x.tMs - mark.tMs <= kWindowMs)
                    win.push_back({x.tMs, x.deg * sign});  // normalize direction
            if (static_cast<int>(win.size()) < kSpeedWindow + kMinSmooth + 4) {
                f.reason = "too few STATUS frames after front";
                out.push_back(f); continue;
            }
            f = fitRamp(win, kSmoothFrames, kSpeedWindow, f);
            out.push_back(f);
        }
        return out;
    }

    // Aggregated, honest result for one axis. No field is rewritten to PASS:
    // n>=3 fronts, half-IQR <= 50 % of the median, R²>=0.60 are hard gates.
    PlatformMotionEstimate estimate(int axis) const
    {
        PlatformMotionEstimate r;
        r.method = "62 Hz native STATUS frames: >=3-frame median, LS v(t) on"
                   " the first linear ramp before the resonance tail, median"
                   " over independent command fronts";
        const auto all = fronts(axis);
        std::vector<double> acc, real, slew, r2s;
        for (const auto &f : all) {
            if (!f.ok) continue;
            acc.push_back(f.accelDegS2);
            real.push_back(f.aRealDegS2);
            slew.push_back(f.plateauDegS);
            r2s.push_back(std::min(f.r2, f.r2Real));
        }
        r.fronts = static_cast<int>(acc.size());
        r.samples = sampleCount(axis);
        if (r.fronts < kMinFronts) {
            r.reason = "only " + std::to_string(r.fronts) + " usable ramp fronts (<" +
                       std::to_string(kMinFronts) + ")";
            return r;
        }
        r.accelDegS2 = median(acc);
        r.aRealDegS2 = median(real);
        r.slewDegS   = median(slew);
        r.r2         = median(r2s);
        r.spread     = std::max(halfIqr(acc), halfIqr(real));
        const double scale = std::max(1e-9, std::fabs(r.accelDegS2));
        if (!(r.r2 >= kMinR2)) {
            r.reason = "ramp fit R²=" + std::to_string(r.r2) + " < " +
                       std::to_string(kMinR2);
            return r;
        }
        if (!(r.spread <= kMaxSpreadRatio * scale)) {
            r.reason = "front-to-front half-IQR=" + std::to_string(r.spread) +
                       " exceeds 50 % of median accel=" + std::to_string(r.accelDegS2);
            return r;
        }
        const double slewSpread = halfIqr(slew);
        if (!(slewSpread <= kMaxSpreadRatio * std::max(1e-9, std::fabs(r.slewDegS)))) {
            r.reason = "plateau half-IQR=" + std::to_string(slewSpread) +
                       " exceeds 50 % of median slew=" + std::to_string(r.slewDegS);
            return r;
        }
        if (!(r.accelDegS2 > 0.0 && r.aRealDegS2 > 0.0 && r.slewDegS > 0.0)) {
            r.reason = "non-positive ramp/plateau estimate";
            return r;
        }
        r.valid = true;
        r.confidence = std::min(1.0, r.fronts / 6.0);
        r.reason = "measured from " + std::to_string(r.fronts) +
                   " independent STATUS ramp fronts, half-IQR=" +
                   std::to_string(r.spread) + " deg/s², R²=" + std::to_string(r.r2) +
                   "; no 100 Hz RX required";
        return r;
    }

private:
    struct FitResult
    {
        bool ok = false; double slope = 0.0, r2 = 0.0; int points = 0;
        std::string reason;
    };

    static FitResult fitRampOnce(const std::vector<double> &t,
                                 const std::vector<double> &angle,
                                 int smoothK, int speedW,
                                 double &plateauOut)
    {
        FitResult fr;
        const std::vector<double> sm = medianFilter(angle, smoothK);
        std::vector<double> vt, vv;
        for (size_t i = 0; i + static_cast<size_t>(speedW) <= sm.size(); ++i) {
            std::vector<double> tt, aa;
            for (int j = 0; j < speedW; ++j) {
                tt.push_back(t[i + j] / 1000.0);  // seconds ⇒ deg/s
                aa.push_back(sm[i + j]);
            }
            double a = 0.0, b = 0.0, r2 = 0.0;
            if (!fitLine(tt, aa, a, b, r2)) continue;
            vt.push_back(t[i + speedW / 2]);
            vv.push_back(a);
        }
        if (vv.size() < 5) { fr.reason = "too few v(t) points"; return fr; }
        const std::int64_t t0 = static_cast<std::int64_t>(t.front());
        std::vector<double> plat;
        for (size_t i = 0; i < vv.size(); ++i) {
            const double age = vt[i] - t0;
            if (age >= kPlateauLoMs && age <= kPlateauHiMs) plat.push_back(std::fabs(vv[i]));
        }
        if (static_cast<int>(plat.size()) < 3) {
            fr.reason = "no late plateau window"; return fr;
        }
        const double plateau = median(plat);
        plateauOut = plateau;
        if (!(plateau >= kPlateauMinDegS)) {
            fr.reason = "plateau below 2 deg/s (no motion)"; return fr;
        }
        const double onsetThr = std::max(kOnsetFrac * plateau, 0.5);
        size_t onset = vv.size();
        for (size_t i = 0; i < vv.size(); ++i)
            if (vv[i] >= onsetThr) { onset = i; break; }
        if (onset == vv.size()) { fr.reason = "no response onset"; return fr; }
        size_t end = vv.size() - 1;
        for (size_t i = onset + 1; i < vv.size(); ++i) {
            if (vv[i] >= kSegmentEndFrac * plateau ||
                vt[i] - t0 > kPlateauHiMs) { end = i; break; }
        }
        if (end <= onset + 2 || vt[end] - vt[onset] < 40.0) {
            fr.reason = "first linear segment too short"; return fr;
        }
        std::vector<double> ts, vs;
        for (size_t i = onset; i <= end; ++i) {
            ts.push_back(vt[i] / 1000.0);
            vs.push_back(vv[i]);
        }
        double a = 0.0, b = 0.0, r2 = 0.0;
        if (!fitLine(ts, vs, a, b, r2)) { fr.reason = "ramp fit failed"; return fr; }
        if (!(r2 >= kMinR2)) {
            fr.reason = "ramp R²=" + std::to_string(r2) + " < 0.60"; return fr;
        }
        fr.ok = true; fr.slope = a; fr.r2 = r2;
        fr.points = static_cast<int>(vs.size());
        return fr;
    }

    static PlatformMotionFront fitRamp(const std::vector<PlatformMotionSample> &win,
                                       int smoothK, int speedW, PlatformMotionFront f)
    {
        std::vector<double> t, a;
        t.reserve(win.size()); a.reserve(win.size());
        for (const auto &x : win) { t.push_back(static_cast<double>(x.tMs)); a.push_back(x.deg); }
        double plateau = 0.0, plateauReal = 0.0;
        const FitResult base = fitRampOnce(t, a, smoothK, speedW, plateau);
        const FitResult real = fitRampOnce(t, a, smoothK + 2, speedW + 2, plateauReal);
        f.plateauDegS = plateau;
        if (!base.ok) { f.reason = "base: " + base.reason; return f; }
        if (!real.ok) { f.reason = "a_real: " + real.reason; return f; }
        f.ok = true;
        f.accelDegS2 = base.slope; f.r2 = base.r2; f.points = base.points;
        f.aRealDegS2 = real.slope; f.r2Real = real.r2; f.pointsReal = real.points;
        f.reason = "first linear ramp: " + std::to_string(base.points) + " STATUS frames";
        return f;
    }

    PlatformMotionSample m_ang[2][kRingCapacity] = {};
    int  m_count[2] = {0, 0}, m_head[2] = {0, 0};
    PlatformMotionCmd m_cmd[kCmdCapacity] = {};
    int  m_cmdCount = 0, m_cmdHead = 0;
};

// ── vmax plateau decision, shared by P3 and the host stand ─────────────────
// A plateau requires >=5 CONSECUTIVE windows with a growing setpoint, a flat
// attained speed, a >=1 s hold, an untouched corridor and no mechanical stop.
// An uncertified lower bound is diagnostic only — never a blocker of a real
// plateau, never promoted to a measurement.
struct PlatformVmaxAttempt
{
    double cmdDegS = 0.0, attainedDegS = 0.0;
    bool   monotonic = false, nearStop = false;
    double holdMs = 0.0, corridorDeg = 0.0;
};

struct PlatformVmaxPlateau
{
    bool   valid = false;
    double valueDegS = 0.0, spreadDegS = 0.0;
    double lowerBoundDegS = 0.0;
    int    windows = 0, attempts = 0, lowerBoundN = 0;
    std::string reason, method;
};

inline PlatformVmaxPlateau evaluatePlatformVmax(
    const std::vector<PlatformVmaxAttempt> &attempts, double safeMaxDegS,
    int minWindows = 5)
{
    PlatformVmaxPlateau r;
    r.attempts = static_cast<int>(attempts.size());
    r.method = ">=5 consecutive P3 windows: cmd up, attained speed flat,"
               " >=1 s hold, >=40 deg free corridor, not at a stop";
    if (minWindows < 5) minWindows = 5;  // never relax the criterion
    std::vector<const PlatformVmaxAttempt *> clean;
    for (const auto &a : attempts) {
        if (!a.monotonic || a.nearStop || a.holdMs < 1000.0 || a.corridorDeg < 40.0)
            continue;
        if (!(a.attainedDegS > 1.0) || a.attainedDegS >= safeMaxDegS + 0.5) continue;
        clean.push_back(&a);
        r.lowerBoundDegS = std::max(r.lowerBoundDegS, a.attainedDegS);
    }
    r.lowerBoundN = static_cast<int>(clean.size());
    int bestStart = -1, bestLen = 0;
    for (size_t i = 0; i < clean.size(); ++i) {
        int len = 1;
        for (size_t j = i + 1; j < clean.size(); ++j) {
            const double d01 = std::fabs(clean[j]->attainedDegS - clean[j - 1]->attainedDegS);
            const double tol = 0.05 * std::max(1.0, d01) + 0.5;
            if (!(clean[j]->cmdDegS > clean[j - 1]->cmdDegS) || d01 > tol) break;
            ++len;
        }
        if (len > bestLen) { bestLen = len; bestStart = static_cast<int>(i); }
    }
    if (bestStart >= 0 && bestLen >= minWindows) {
        std::vector<double> flat;
        for (int k = bestStart; k < bestStart + bestLen; ++k)
            flat.push_back(clean[k]->attainedDegS);
        r.valid = true;
        r.windows = bestLen;
        r.valueDegS = PlatformMotionEstimator::median(flat);
        r.spreadDegS = PlatformMotionEstimator::halfIqr(flat);
        r.reason = "speed plateau over " + std::to_string(bestLen) +
                   " consecutive increasing setpoints, half-IQR=" +
                   std::to_string(r.spreadDegS) + " deg/s";
    } else {
        r.reason = "no clean plateau inside safe corridor after " +
                   std::to_string(r.attempts) + " setpoint attempts; best run=" +
                   std::to_string(bestLen) + " (<" + std::to_string(minWindows) + ")";
    }
    return r;
}


#define YAW_ACCEL_LIMIT     (20.0f)
#define PITCH_ACCEL_LIMIT   (20.0f)

// Параметры калибровки
#define CALIBRATION_DURATION_MS   3000    // Длительность измерения дрейфа, мс
#define CALIBRATION_SAMPLE_MS      50     // Интервал выборки, мс


class Goen220GyroPlatformHost;
class Pid;
class SettingsManager;


class QTimer;


// ─── Диагностические метрики качества шага (только наблюдение) ────────────────
// Накапливаются по тактам controlStep() с фиксированным dt = Step_MS (20 мс):
// никаких замеров реального времени и никакого влияния на контур управления.
// Значения берутся из уже доступных target/actual/error/cmd хендлера.
// Семантика сходимости повторяет AutotuneConfig: |error| <= bandDeg в течение
// kDwellSamples тактов (0.4° в течение 200 мс).
struct StepMetrics
{
    enum class Axis : quint8 { None, Yaw, Pitch };

    static constexpr double kDtS          = 0.020;  // один такт контура, с
    static constexpr double kBandDeg      = 0.4;    // AutotuneConfig::bandDeg
    static constexpr int    kDwellSamples = 10;     // 200 мс при dt = 20 мс
    static constexpr double kCmdDeadband  = 0.5;    // мёртвая зона знака команды, °/с

    void reset(Axis axis, float target, float startActual);
    void clear() { reset(Axis::None, 0.0f, 0.0f); }
    void sample(float actual, float error, float cmd);
    bool settled() const { return settleSample >= 0; }

    Axis   axis                 = Axis::None;
    float  target               = 0.0f;   // уставка шага/профиля, °
    float  startActual          = 0.0f;   // угол в начале шага — база для перелёта
    int    samples              = 0;      // число отсчётов (таков)
    int    settleSample         = -1;     // 0-based индекс первого отсчёта выдержки
    double settleMs             = -1.0;   // время доезда, мс (-1 — не доехал)
    int    crossings            = 0;      // знакопеременения ошибки за весь шаг
    int    crossingsAfterSettle = 0;      // знакопеременения после сходимости
    double iae                  = 0.0;    // ∫|e|dt за весь шаг, °·с
    double iaeAfterSettle       = 0.0;    // ∫|e|dt после сходимости, °·с
    double maxAbsErrAfterSettle = 0.0;    // макс. |e| после сходимости, °
    double overshootDeg         = 0.0;    // перелёт в сторону движения шага, °
    double cmdTV                = 0.0;    // Σ|u[k]−u[k−1]|, °/с
    double cmdPeak              = 0.0;    // max|u|, °/с
    int    cmdFlips             = 0;      // знакопеременения команды за весь шаг (|u| > kCmdDeadband)

private:
    int    bandRun        = 0;
    int    lastSign       = 0;
    int    lastSettleSign = 0;
    int    lastCmdSign    = 0;   // последний знак команды вне мёртвой зоны
    bool   haveCmd        = false;
    double prevCmd        = 0.0;
    // Кольцо последних kDwellSamples ошибок: в момент сходимости нужно
    // вернуть IAE/переходы именно с начала цикла выдержки (как в тесте).
    float  ring[kDwellSamples] = {};
    int    ringPos        = 0;
};


// ─── Диагностика модели ГСП: structured per-tick запись ─────────────────────
// Чистое наблюдение: запись идёт ТОЛЬКО при GOEN_TRACE_PATH, без аллокаций и
// форматирования в выключенном пути. Кольцо фиксированного размера.
//
// tMs — реальная метка такта (epoch, мс), НЕ индекс·период. Оценка чистого
// запаздывания объекта (вне этого файла): по фронту команды (|Δcmd| > порога)
// берётся ПЕРВЫЙ последующий отсчёт с заметным |Δactual| > порога;
// delay ≈ t(first significant Δactual) − t(cmd edge). Поскольку метка
// реальная, оценка остаётся корректной при любом периоде такта (20/10 мс).
struct PlantLogRecord
{
    static constexpr int kCapacity = 4096;   // максимум отсчётов в кольце

    int64_t tMs         = 0;      // метка времени такта, мс (epoch)
    float   cmdYaw      = 0.0f;   // реально выданная скорость на ГСП, °/с
    float   cmdPitch    = 0.0f;
    float   actualYaw   = 0.0f;   // угол мотора, ° (уже имеющиеся m_yawAngle/m_pitchAngle)
    float   actualPitch = 0.0f;
    float   errYaw      = 0.0f;   // ошибка сценария (target − actual), °
    float   errPitch    = 0.0f;
    bool    autotuneActive = false;
};


// ─── Keep-alive дрейфа vs свежая внешняя команда движения ──────────────────
// updateSpeed() в покое посылает ГОЛЫЙ bias m_yawCorr/m_pitchCorr. В движении
// дрейф УЖЕ добавлен к команде (onTrackerSpeed: yaw + m_yawCorr), поэтому
// отдельный keep-alive там не нужен и затирает активную команду.
//
// Интервал: historical 2000 мс → при дрейфе ~0.6 °/с команда отставала на
// 1.2°, что видно как самопроизвольный «уход» платформы. 200 мс = 10 тактов
// контура (Step_MS=20) → не более 0.12° устаревшей поправки; 5 команд/с
// против ~62 STATUS/с, т.е. нагрузка на канал вырастает незначительно.
// Интервал кратен такту контура, поэтому не создаёт дополнительного jitter.
//
// Окно: свежая команда SET_SPEED/SET_SPEED_DEG (и SETPOS/ARR-переход) защищает
// движение на 1.5 с — это ровно 7 тактов keep-alive при 200 мс. После окна
// keep-alive возобновляется сам, без навсегда отключённой компенсации.
struct ExternalSpeedHold
{
    static constexpr std::int64_t kKeepAliveIntervalMs = 200;
    static constexpr std::int64_t kWindowMs            = 1500;

    std::int64_t lastCmdMs = 0;

    void stamp(std::int64_t nowMs) { lastCmdMs = nowMs; }
    void clear()                   { lastCmdMs = 0; }
    bool active(std::int64_t nowMs) const
    {
        return lastCmdMs != 0 && nowMs >= lastCmdMs &&
               (nowMs - lastCmdMs) < kWindowMs;
    }
};

// Внешняя 0x24/0xA7 скорость держится ГСП-limited время (~2 с). Демон обязан
// ПОВТОРЯть ту же команду каждый keep-alive такт (200 мс), иначе платформа
// самопроизвольно встаёт. Нулевая команда — останов, повтор отменяется.
struct ExternalSpeedReplay
{
    float z = 0.0f, x = 0.0f;
    bool  active = false;

    void accept(float cmdZ, float cmdX)
    {
        const bool moving = (cmdZ > 0.01f || cmdZ < -0.01f ||
                             cmdX > 0.01f || cmdX < -0.01f);
        if (moving) { z = cmdZ; x = cmdX; active = true; }
        else        { z = x = 0.0f; active = false; }
    }
    void clear() { z = x = 0.0f; active = false; }
    bool shouldRefresh(bool otherOwner) const { return active && !otherOwner; }
};

// Дедупликация setMode(): повтор ТОГО ЖЕ режима в течение окна игнорируется.
// 300 мс = 200 мс между повторными командами + джиттер таймера UDP.
struct ModeRequestDedup
{
    static constexpr std::int64_t kWindowMs = 300;

    int          lastMode = -1;
    std::int64_t lastMs   = 0;

    bool duplicate(int mode, std::int64_t nowMs) const
    {
        return lastMode == mode && nowMs >= lastMs &&
               (nowMs - lastMs) < kWindowMs;
    }
    void accept(int mode, std::int64_t nowMs) { lastMode = mode; lastMs = nowMs; }
};


class GyroPlatformHandler : public QObject, public ITrackerSpeedSink
{
    Q_OBJECT

public:
    explicit GyroPlatformHandler( Goen220GyroPlatformHost *const host, QObject *parent = nullptr);
    ~GyroPlatformHandler();

    // ── Комплексная идентификация платформы (предшествует автотюну) ──────
    bool platformIdActive() const { return m_platformId.isRunning(); }
    int  platformIdProgress() const { return m_platformId.progress(); }
    const PlatformIdentifier::Result &platformIdResult() const { return m_platformId.result(); }
    void startPlatformId();
    void stopPlatformId();
    // Внешняя команда имеет приоритет над идентификацией: корректно
    // завершаем цикл с reason=external_command и НЕ теряем саму команду.
    void abortPlatformIdForExternalCommand();

    // ── Снимок занятости для CMD_Parser::proc_ARR_SET() ───────────────────
    // ARR_SET не должен сбрасывать режим в RotaryPlatform, пока идёт
    // стабилизация/движение/идентификация. Флаги публикуются атомарно:
    // парсер и хендлер живут в разных потоках.
    enum ActivityBit : quint8 {
        ActStabilization  = 1u << 0,
        ActMotion         = 1u << 1,
        ActIdentification = 1u << 2,
    };
    static quint8 activityFlags() { return s_activityFlags.load(std::memory_order_acquire); }
    // ignoreStabilization=true: снятие арретирования/уход в ноль допустимо
    // и в стабилизации — главное не сбросить сам режим.
    static bool commandConflict(bool ignoreStabilization = false)
    {
        quint8 f = activityFlags();
        if (ignoreStabilization)
            f &= static_cast<quint8>(~ActStabilization);
        return f != 0;
    }

    /// Диагностический снимок метрик последнего/текущего шага (только чтение).
    /// Позволяет внешнему диагностическому коду наблюдать те же числа, что пишутся
    /// в [METRIC]-строки трассировки GOEN_TRACE_PATH.
    const StepMetrics &yawMetrics() const   { return m_metricsYaw; }
    const StepMetrics &pitchMetrics() const { return m_metricsPitch; }

    // ─── Диагностика модели ГСП (только при GOEN_TRACE_PATH) ───────────────
    /// Сброс кольца записи перед новым сценарием.
    void plantLogReset();
    /// Выгрузка сжатого представления кольца в лог + сводка по всем отсчётам.
    void plantLogDumpAndSummarize(const char *reason);
    int  plantLogRecordCount() const { return m_plantLogCount; }

signals:
    void positionModeChanged( const bool zero, const bool pohod, const bool pilot, const bool park, const bool stabilization);

    void motorAngleChanged( const float z, const float x);
    void motorSpeedChanged( const float z, const float x);

    /// Диагностика контура для хвоста RESERV3 телеметрии:
    /// cmdYaw/cmdPitch — реально выданная скорость, errYaw/errPitch — ошибка рамки.
    void trackerDiag(const TrackDiag &d);

    /// Сигнал завершения калибровки. Параметры: yaw_drift, pitch_drift, success
    void calibrationCompleted( const float yawDrift, const float pitchDrift, const bool success);

public slots:
    // Видеопайплайн готов (GST_Wrapper::sig_STREAM_RDY): только после этого
    // разрешаем автоцикл идентификации. Главный поток подключает слот.
    void onVideoReady();
    void applyAutotrackParams();
    void startAutoTune();
    void stopAutoTune();
    void controlStep();
    // Внешние команды 1.1/1.2
    // 3-й float команды 0x3C — jerkScale: крутизна ФРОНТА (масштабирует
    // ТОЛЬКО maxJerk). maxAccel/maxSpeed/maxJerk берутся из config-ключей
    // SetPos.* в SettingsManager. Формат слота/сигнала (3 float) не меняется.
    void setPosition(float yawDeg, float pitchDeg, float jerkScale);
    void holdPosition();
    // Срыв захвата: сбросить прежнюю скорость, подать только компенсацию
    // дрейфа и ждать повторного захвата (без движения по старой скорости).
    void holdOnTargetLoss();
    void setDrivePositionMode( const bool zero, const bool pohod, const bool pilot, const bool park);
    void setStabilization( const bool enable);
    void publishInitialPositionMode();
    // Потокобезопасная подача внешней скорости: промежуточные значения
    // устаревающего джойстика не должны накапливаться в Qt event queue.
    void queueControlSpeed(float z, float x);
    void setControlSpeed( const float z, const float x);
    // Внешняя команда → ГСП-скорость: FOV активного канала + дрейф ВНУТРИ
    // команды (отдельный keep-alive дрейфа во время движения подавлен).
    void externalSpeedToGsp(float z, float x, float &yaw, float &pitch);
    void setControlPositionRel( const float z, const float x);
    void setControlPositionAbs( const float z, const float x);

    void turnOffMotors();
    void dispatchQueuedControlSpeed();


    void setActiveLockTracking( bool active, bool tracking);
    // Явная команда TRACKING_DIS снимает блокировку SETPOS.
    void releaseTrackingInhibit() { m_trackInhibitedByPos = false; }
    void updateTrackerObject( uint32_t cx_out, uint32_t cy_out, uint32_t w_out, uint32_t h_out);

    void setTvField( const float tvFieldWGrad, const float tvFieldHGrad);
    void setIrField(const float irFieldWGrad, const float irFieldHGrad);
    void enableCompensateGyroDrift( const bool enable);
    void setGyroDrift( const float yaw, const float pitch);
    void procSetTrackerChannel(quint8 ch_id);

    /// Запуск калибровки дрейфа гироплатформы.
    /// Платформа должна быть неподвижна (не управляется оператором).
    void startGyroDriftCalibration();
    void setSettingsFilePath(const QString &path) { m_settingsFilePath = path; }

    // Источник настроек [TrackerControl] (конфиг читается ТОЛЬКО через SettingsManager).
    // При подключении восстанавливает сохранённую Autotune.* пару в m_setposTuned —
    // SETPOS получает её через тот же ErrorStepGains путь, что и после finalize().
    void setSettingsManager(SettingsManager *sm);
    void setTraceSpeedCmd(bool enable) { m_traceSpeedCmd = enable; }

    /// Включить диагональный сценарий автонастройки: обе оси шагают
    /// одновременно одним набором Kp/Kd. Действует со следующего START.
    void setAutotuneDiagonal(bool on) { m_autotuneDiagonal = on; }

    /// Период такта автонастройки, мс. По умолчанию 20 (старое поведение).
    /// Ограничение [5, 100] — чтобы эксперимент с 10 мс не требовал патча,
    /// но и не допускало неразумно высокую частоту шага.
    void setAutotunePeriodMs(int ms);

    // ── Два гейтованных эксперимента latency/speed (ОБА default OFF) ───────
    // extrapolateFeedback: угол для m_autotuner.feed() и [PATH] actual=
    //   φ̂ = φ_status + v_status·clamp(now−t_status, 0, 100 мс). Сырой угол
    //   возвращается, если статус отсутствует/старше 200 мс/скорость NaN.
    // autotuneUseFf: в автонастройке stepWithError() не гасит FF и оценивает
    //   скорость по производной поданной ошибки (alfa == err в исправленной
    //   виртуальной конвенции кадра). FF включается принудительно только на
    //   время сценария и сбрасывается на done/stop в конфигурационный флаг.
    //   Знак/виртуальный путь не меняются.
    void setExtrapolateFeedback(bool enable) { m_extrapolateFeedback = enable; }
    void setAutotuneUseFf(bool enable)       { m_autotuneUseFf = enable; }
    bool extrapolateFeedback() const { return m_extrapolateFeedback; }
    bool autotuneUseFf() const       { return m_autotuneUseFf; }

    // Экспериментальные режимы контура (все по умолчанию false). Вызывается из
    // main_app::initGyroPlatform() до ленивого создания TrackerAdapter; флаги
    // применяются к адаптеру в initTrackerAdapter() (и сразу, если он уже есть).
    // eventDrivenStep: step() вызывается прямо из updateTrackerObject() по новой
    // рамке, периодический m_pTimerAdapter в этом режиме не стартует.
    void setTrackerControlFlags(bool useDtPid, bool useVelocityFF,
                                bool useTwoDof, bool eventDrivenStep);

    // ─── ITrackerSpeedSink ───────────────────────────────────────
    // Вызывается адаптером из step() в потоке таймера хендлера
    // (тот же поток, что updateSpeed/updateTrackerObject — гонок нет).
    void onTrackerSpeed(const float pitch, const float yaw) override;
    // ITrackerSpeedSink::onTrackerLoss(): срыв захвата. Шлём CONTROL_SPEED(0,0)
    // напрямую, без подмеса дрейфа и без трапецеидального CONTROL_TRACKING.
    void onTrackerLoss() override;

private slots:
    void updateSpeed();
    void onCalWarmupFinished();
    void onCalMeasureFinished();
    void adapterStep();

private:
    // keep-alive выключен, пока активен любой контур, который сам добавляет
    // дрейф к своей команде (onTrackerSpeed/SETPOS/AUTOTUNE/идентификация),
    // либо пока не истекло окно свежей внешней команды скорости.
    bool keepAliveBlocked() const;
    void publishActivity();
    // Единый владелец смены режима: все setMode() идут только через него.
    void requestMode(int mode, const char *reason);
    static const char *modeName(int mode);

    // Реализация Sink для PlatformIdentifier: всё возбуждение идёт через
    // TrackerAdapter::stepWithError → onTrackerSpeed, никогда не в UART напрямую.
    class PlatformIdSink final : public PlatformIdentifier::Sink
    {
    public:
        explicit PlatformIdSink(GyroPlatformHandler *h) : m_h(h) {}
        bool canExcite() const override;
        std::int64_t nowMs() const override;
        bool rxTelemetry100Hz() const override;
        void limits(PlatformIdentifier::LimitSnapshot &out) const override;
        void applyLimits(const PlatformIdentifier::LimitSnapshot &safe) override;
        void restoreLimits(const PlatformIdentifier::LimitSnapshot &baseline) override;
        void issueSpeed(float yawDegS, float pitchDegS, bool resetControl) override;
        void zeroSpeed() override;
        // ── Absolute motor zero (HOME_ZERO) ──────────────────────────────
        // Non-blocking by design: goToMotorZero() only ISSUES SETPOS(0,0,0.3),
        // motorZeroReached() is polled once per control tick and returns true
        // only on FRESH STATUS frames (never on the fact that we commanded it).
        // Declared without `override` so this file compiles both before and
        // after PlatformIdentifier::Sink declares the same virtuals.
        bool goToMotorZero() override;
        bool motorZeroReached() override;
        std::string motorZeroFailureReason() const override { return m_zeroFailReason; }
        void resetMotorZero();
        // Активное удержание нуля: true только пока HOME_ZERO реально ведёт
        // compensated SETPOS-контур к (0,0). controlStep() НЕ обнуляет ошибку
        // SETPOS в этом состоянии, а onTrackerSpeed() подмешивает дрейф-биас
        // даже при m_trackingLossActive (иначе команда — пассивный ноль).
        bool zeroHoldActive() const;
        bool motorZeroDriveActive() const override { return zeroHoldActive(); }
        void log(const char *severity, const std::string &message) override;
        bool gspStatusMode(std::uint8_t &mode, std::int64_t &tMs) const override;
        bool gspStabilizationConfirmed() const override;
        bool telemetryAngle(float &yawDeg, float &pitchDeg,
                            std::int64_t &tMs) const override;
        bool statusTiming(StatusTiming &out) const override;
        // Свежий кадр [GSP] angle raw: rawX=-pitch, rawZ=yaw.
        // Вызывается на КАЖДОМ STATUS-кадре (~16 мс), безLogging-троттля.
        // Debug-лог network.cpp [GSP] angle raw печатается раз в секунду —
        // идентификация НЕ читает лог, только этот нативный поток.
        void onGspMotorAngle(float rawX, float rawZ);
        // Лёгкие внутренние маркеры STATUS: только кольцо меток времени,
        // без qInfo/UART-трассировки и без GOEN_TRACE_PATH.
        void onGspStatusFrame(std::int64_t tMs);
        void resetStatusTiming();

        // ── Native motion ring for accel/slew/a_real ───────────────────────
        // Called from the REAL motor-status handlers with the FRESH axis angle
        // and the timestamp of THAT STATUS frame (no cached other-axis value,
        // no log throttle). axis: 0=yaw, 1=internal pitch (−rawX).
        void noteAxisAngle(int axis, std::int64_t tMs, float deg);
        // Called at the exact issueSpeed() point, so front marks are wire-time.
        void noteCommand(std::int64_t tMs, float yawDegS, float pitchDegS)
        { m_motion.addCommand(tMs, yawDegS, pitchDegS); }
        PlatformMotionEstimate motionEstimate(int axis) const
        { return m_motion.estimate(axis); }
        bool motionEstimate(PlatformMotionEstimate &yaw,
                            PlatformMotionEstimate &pitch) const
        {
            yaw = m_motion.estimate(0);
            pitch = m_motion.estimate(1);
            return yaw.valid && pitch.valid;
        }
        const PlatformMotionEstimator &motionEstimator() const { return m_motion; }
    private:
        GyroPlatformHandler *m_h;
        // ── HOME_ZERO confirmation state (STATUS frames only, no timers) ──
        // Criterion: BOTH motor angles |deg| <= 0.5° on >=10 DISTINCT fresh
        // paired STATUS frames spanning >=1000 ms, within 15000 ms of the
        // SETPOS command. A stale or out-of-band frame resets the streak.
        static constexpr double      kZeroBandDeg        = 0.5;
        static constexpr int         kZeroFrames         = 10;
        static constexpr std::int64_t kZeroDwellMs       = 1000;
        // 30 с: возврат с 160°+57° + выдержка 1 с укладывается, но 15 с
        // истекало за 2 с до подтверждения (бортовой лог 17:56). Угловые
        // критерии и 10 кадров/1000 мс не ослаблены.
        static constexpr std::int64_t kZeroTimeoutMs     = 30000;
        static constexpr std::int64_t kZeroFreshMs       = 500;
        static constexpr std::int64_t kZeroLogEveryMs    = 500;
        // Временные «быстрые» усиления только на время возврата в (0,0).
        // Измерения начинаются ПОСЛЕ восстановления штатных Kp/Kd.
        struct ZeroAxisGains { float kp=0, ki=0, kd=0, iLim=0, outLim=0; };
        ZeroAxisGains m_zeroSavedGains[2]{};
        bool          m_zeroFastGains = false;
        void applyFastZeroGains();
        void restoreFastZeroGains();

        bool         m_zeroHoldActive = false;   // compensated drive, не пассивное ожидание
        // На старте STATUS ещё нет: setPosition(0,0) видит «уже в нуле», не
        // активирует профиль и не должен вызывать abort. Ждём свежую пару
        // углов и повторяем SETPOS из noteAxisAngle().
        bool         m_zeroAwaitingTelemetry = false;
        std::int64_t m_zeroLastLogMs = 0;
        bool         m_zeroCommanded = false;
        bool         m_zeroReached   = false;   // latched: never re-armed silently
        bool         m_zeroFailed    = false;
        std::int64_t m_zeroCmdMs = 0, m_zeroBandSinceMs = 0, m_zeroLastFrameMs = 0;
        std::int64_t m_zeroAxisMs[2] = {0, 0};
        float        m_zeroAxisDeg[2] = {0.0f, 0.0f};
        float        m_zeroMaxAbsDeg[2] = {0.0f, 0.0f};
        int          m_zeroBandFrames = 0;
        std::string  m_zeroFailReason;
        // Called once on success AND on abort/timeout: releases the one-shot
        // SETPOS loop so canExcite() opens and no second controller fights
        // the identifier's stepWithError() excitation.
        void releaseMotorZeroLoop();
        void completeMotorZero();

        // Native [GSP] angle stream: one frame per STATUS callback, with the
        // timestamp of THAT frame. No qDebug/log parsing, no 1 s throttle.
        struct NativeAngleFrame
        {
            std::int64_t tMs = 0;
            float yawDeg = 0.0f, pitchDeg = 0.0f;
        };
        static constexpr int kAngleRing = 256;
        NativeAngleFrame m_angleFrames[kAngleRing] = {};
        int          m_angleFrameCount = 0, m_angleFrameHead = 0;
        static constexpr int kStatusRing = 256;
        std::int64_t m_statusRxMs[kStatusRing] = {};
        std::int64_t m_angleChgMs[kStatusRing] = {};
        int          m_statusRxCount = 0, m_statusRxHead = 0;
        int          m_angleChgCount = 0, m_angleChgHead = 0;
        // Native STATUS angle/command rings: one fresh sample per axis per
        // frame + one mark per issued setpoint. Source for accel/v estimates.
        PlatformMotionEstimator m_motion;
    };

    void initGyroPlatform();
    void saveCalibrationToFile( const float yaw, const float pitch);
    // Диагностика: зафиксировать финальный отсчёт и напечатать метрики SETPOS.
    void finishPositionMetrics(float errYaw, float errPitch);
    // Финал ДВИЖУЩЕГОСЯ SETPOS: профили уже завершены, держим КОНЕЧНУЮ цель 0x3C
    // замкнутым контуром. В отличие от holdPosition() (команда 0x3D), НЕ
    // перепланируем профиль в текущий угол — иначе бросаем недостигнутую цель.
    void finishSetPosition();
    // Двухфазный SETPOS: APPROACH → (тормозное упреждение) → SETTLE → HoldPos.
    // Обновляет остаток вдоль хорды, фазу и плавный спад FF; при перелёте
    // (d_rem < 0) подменяет уставку проекцией факта на хорду — вдоль хорды
    // ошибки нет, реверс команды не допускается.
    void updateSetPosPhase(int64_t now, float &py, float &pp, float &vy, float &vp);
    // Разрешение финализировать SETPOS: в SETTLE ждём, пока факт доедет
    // до полосы 0.4°, но не дольше kSettleMaxMs.
    bool setPosReadyToHold(int64_t now) const;
    // Период независимого контура SETPOS/HOLDPOS из Step_MS (default 20, clamp 5..200).
    int  resolveControlPeriodMs() const;

    // TrackerAdapter: ленивая инициализация (после setSettingsManager/setSettingsFilePath)
    // и конвертация настроек SettingsManager → типы адаптера.
    void initTrackerAdapter();
    void stopTrackerAdapter();
    // Передать флаги P0-1/P1-1/P1-2/P1-3 в уже созданный адаптер (если его
    // публичные сеттеры доступны). Безопасен при отсутствии сеттеров.
    void applyTrackerControlFlags();
    TrackerAdapter::ChannelsPidMultiplexors buildMultiplexors() const;
    // Старт демона: перенести сохранённую в config.ini пару Autotune.* в
    // m_setposTuned. Не трогает trackerCtl.Channel[*] — кадровый трекинг
    // продолжает работать с обычными конфигными усилениями.
    void restoreAutotuneGains();
    // Загрузить сохранённую модель платформы (config-only) и, если флаг
    // PlatformModel.Valid сброшен, запланировать автоматический цикл.
    void loadPlatformModelAndSchedule();
    void maybeAutoStartPlatformId();
    void finalizePlatformIdCycle();

private:
    Goen220GyroPlatformHost     *const  m_pHost;
    // Последняя команда, ушедшая на ГСП — для сквозной трассировки маршрута.
    float m_lastCmdYaw = 0.0f, m_lastCmdPitch = 0.0f;

    bool       	m_zero;
    bool       	m_pohod;
    bool       	m_pilot;
    bool       	m_park;
    bool       	m_stabilization;

    QMutex      m_speedMailboxMutex;
    float       m_pendingSpeedZ = 0.0f;
    float       m_pendingSpeedX = 0.0f;
    bool        m_speedDispatchScheduled = false;

    float   	m_yawAngle;
    float   	m_pitchAngle;
    // Последняя ошибка рамки для диагностики в RESERV3
    // Защита от мигания lockedOn: не сбрасываем адаптер на первом (0,0).
    int      m_lostFrames = 0;
    // Срыв захвата активен: adapters' zero НЕ должен превращаться в дрейф-биас
    // или CONTROL_TRACKING. Снимается при первом же живом кадре/перезапуске.
    bool     m_trackingLossActive = false;
    float    m_diagErrYaw = 0.0f;
    float    m_diagErrPitch = 0.0f;
    quint32  m_diagSeq = 0;

    float   	m_yawSpeed;
    float   	m_pitchSpeed;

    // Метки прибытия STATUS-кадров (epoch, мс) для оценки возраста угла/скорости.
    // Обновляются в motor status handlers КАЖДЫЙ кадр, даже если значение
    // угла/скорости не изменилось (qFuzzyCompare) — так age не «залипает».
    int64_t     m_yawStatusMs   = 0;
    int64_t     m_pitchStatusMs = 0;
    bool        m_yawStatusValid   = false;
    bool        m_pitchStatusValid = false;

    bool    	m_tracking;
    // Состояние трекера перед автонастройкой — чтобы после STOP вернуть
    // именно его, а не «включённый» по умолчанию.
    bool    	m_trackingBeforeAutotune = false;
    // FOV по каналам. Дефолты — чтобы платформа двигалась даже без подключённой
    // камеры/J200 (иначе m_irField* неинициализированы → скорость всегда 0 в ИК).
    float   	m_tvFieldWGrad = 58.1f;
    float   	m_tvFieldHGrad = 45.1f;
    float       m_irFieldWGrad = 26.99f;
    float       m_irFieldHGrad = 21.73f;

    bool        m_enableStabAfterZero;

    QMutex  	m_tvFieldMutex;

    Pid	*const	m_pPidW;
    Pid	*const	m_pPidH;

    QTimer      *m_pTimerForUpdateSpeed;

    bool        m_compensateGyroDrift;
    bool        m_lockCompensateGyroDrift;
    // Метка последней НЕНУЛЕВОЙ внешней команды движения. Нулевая команда —
    // это останов, она окно не продлевает: дрейф возвращается уже на
    // следующем такте keep-alive (≤200 мс).
    ExternalSpeedHold m_speedHold;
    // Последняя внешняя команда движения: повторяем её (с дрейфом ВНУТРИ)
    // каждый keep-alive такт, пока не придёт нуль/останов. Отдельный контур
    // дрейфа при этом подавлен m_lockCompensateGyroDrift.
    ExternalSpeedReplay m_extSpeedReplay;

    // Атомарный снимок для CMD_Parser (разные потоки). Один демон = один
    // хендлер, поэтому достаточно статического флага, а не реестра объектов.
    // inline static (C++17): определение в заголовке нужно, чтобы таргеты,
    // линкующие только cmd_parser.cpp без GyroPlatformHandler.cpp, получали
    // символ даже при inline-вызове activityFlags().
    inline static std::atomic<quint8> s_activityFlags{0};

    // Кэш последнего запроса режима — дедупликация setMode().
    ModeRequestDedup m_modeDedup;
    QString          m_lastModeReason;

    int         m_ChannelId = 0;

    // Диагностика команд скорости: логировать вызовы setControlSpeed().
    // m_traceSpeedCmd — вкл/выкл; m_traceZeroSpeedCmd — логировать и нулевые команды.
    bool        m_traceSpeedCmd      = false;
    bool        m_traceZeroSpeedCmd  = false;

    float       m_yawCorr;
    float       m_pitchCorr;
    // SETPOS (SETTLE/Hold): дрейф-биас уже вшит в команду адаптера, поэтому
    // onTrackerSpeed() на этом такте НЕ добавляет его второй раз. Флаг живёт
    // один такт; выставляется и потребляется в том же потоке, что и адаптер.
    bool        m_setposBiasFolded = false;

    // ─── Калибровка дрейфа ────────────────────────────────────────
    enum CalibrationState {
        CalIdle,
        CalWarmup,        // Ждём завершения переходного процесса
        CalMeasuring,     // Реальное измерение
    };

    CalibrationState    m_calState              = CalIdle;
    QTimer             *m_pCalWarmupTimer       = nullptr;   // Пауза 2 сек
    QTimer             *m_pCalDurationTimer     = nullptr;   // Измерение

    float               m_calStartYawAngle      = 0.0f;
    float               m_calStartPitchAngle    = 0.0f;
    float               m_calCurrentYawAngle    = 0.0f;
    float               m_calCurrentPitchAngle  = 0.0f;

    qint64              m_calStartTimeMs        = 0;

    // Скорости моторов (более устойчивая метрика)
    QVector<float>      m_yawSpeedSamples;
    QVector<float>      m_pitchSpeedSamples;

    // ── Оценка дрейфа через линейную регрессию (LS) по всем отсчётам угла ──
    // Endpoint-разность (конец−начало)/T выбрасывает всё окно и целиком наследует
    // шум двух крайних точек → остаток «сотые °/s», интегрируемый в десятки градусов.
    // LS-наклон использует все N точек окна: σ_slope ≈ σ_φ·√(12/(N·T²)) — в разы точнее.
    // Пары (tMs, развернутый угол). Разворот (unwrap) убирает скачок на ±180°.
    QVector<QPair<qint64,float>> m_calYawAngleSamples;
    QVector<QPair<qint64,float>> m_calPitchAngleSamples;
    float               m_calYawPrevRaw         = 0.0f;   // для unwrap-цепочки прогона
    float               m_calPitchPrevRaw       = 0.0f;

    int                 m_calRunIndex           = 0;      // номер текущего прогона
    QVector<float>      m_calYawDriftRuns;                // оценки дрейфа по прогонам
    QVector<float>      m_calPitchDriftRuns;

    static constexpr int CAL_WARMUP_MS       = 2000;   // Пауза для стабилизации
    static constexpr int CAL_MEASURE_MS      = 5000;   // Длительность измерения одного прогона
    static constexpr int CAL_NUM_RUNS        = 2;      // Кол-во прогонов (итог — медиана)
    static constexpr int CAL_MIN_SAMPLES     = 20;     // Минимум точек для надёжного LS
    static constexpr float CAL_MAX_VALID_DRIFT = 5.0f; // Порог «платформу сдвинули»

    // Хелперы калибровки
    void  calAddYawAngle(qint64 tMs, float angle);     // unwrap + append (yaw)
    void  calAddPitchAngle(qint64 tMs, float angle);   // unwrap + append (pitch)
    static float calSlopeDegreesPerSec(const QVector<QPair<qint64,float>> &s); // LS-наклон, °/s
    static float medianOf(QVector<float> v);

    QString             m_settingsFilePath;

    // ─── TrackerAdapter (vdb_vrt_tracker_adapter) ────────────────
    // m_useAdapter==false → старый контур m_pPidW/m_pPidH (полностью сохранён),
    // адаптер не создаётся. m_useAdapter==true → updateTrackerObject отдаёт
    // рамку в адаптер и выходит; расчёт/отправка — в adapterStep().
    SettingsManager    *m_pSettings       = nullptr;
    bool                m_useAdapter      = false;
    // SETPOS блокирует фоновый TRACK_EN до явного выключения трекера (0→1).
    bool                m_trackInhibitedByPos = false;
    // Bumpless-передача: первые 1–2 кадра после включения трекера не гоним.
    qint64              m_trackerBlankUntilMs = 0;
    int                 m_adapterStepMs   = 20;
    TrackerAdapter     *m_pTrackerAdapter = nullptr;
    QTimer             *m_pTimerAdapter   = nullptr;
    // Независимый такт для SETPOS/автонастройки (без рамки трекера).
    QTimer             *m_pControlTimer   = nullptr;
    // Watchdog event-driven шага: если sig_rdyOutObject залип, главный поток
    // не вызывает step(), и контур молчит сотни мс. Периодический таймер
    // подстраховывает, если с последнего шага прошло больше STEP_MS*3.
    std::chrono::steady_clock::time_point m_lastAdapterStep{};
    bool  m_lastAdapterStepValid{false};

    // Флаги experimental-режимов из settings_store.trackerCtl (default false).
    bool                m_useDtPid         = false;
    bool                m_useVelocityFF    = false;
    bool                m_useTwoDof        = false;
    bool                m_eventDrivenStep  = false;
    bool                m_warnedEventNoDt  = false;  // предупреждение — один раз

    // ── Диагностические метрики качества (не влияют на управление) ──────
    StepMetrics   m_metricsYaw, m_metricsPitch;
    StepMetrics  *m_metricActive = nullptr;      // шаг, метрики которого копятся сейчас
    // Команда адаптера «сырая» (до bias/трапеции) — берётся в onTrackerSpeed().
    float         m_metricCmdYaw = 0.0f, m_metricCmdPitch = 0.0f;

    // ── Диагностика модели ГСП: кольцо Structured per-tick записи ────────
    void plantLogSample(int64_t tMs, float cmdYaw, float cmdPitch,
                        float actualYaw, float actualPitch,
                        float errYaw, float errPitch, bool autotuneActive);

    PlantLogRecord  m_plantLog[PlantLogRecord::kCapacity];  // без динамических аллокаций
    int             m_plantLogCount   = 0;   // число валидных отсчётов в кольце
    int             m_plantLogHead    = 0;   // индекс следующей записи
    int             m_plantLogDropped = 0;   // перезаписанные при переполнении

    // ── Идентификация платформы (до автотюна) ──────────────────────────
    PlatformIdSink      m_platformIdSink{this};
    PlatformIdentifier  m_platformId{&m_platformIdSink,
                                     QCoreApplication::applicationDirPath()
                                         .toStdString()};
    bool                m_videoReady = false;             // GST sig_STREAM_RDY получен
    bool                m_videoWaitLogged = false;
    bool                m_platformIdAutoPending = false;  // Valid=false at load
    bool                m_platformIdAutoScheduled = false;
    bool                m_platformIdStabScheduled = false;
    // Реальное состояние ГСП из STATUS/MODE (НЕ локальный m_stabilization).
    std::uint8_t        m_gspRawMode = 0;
    std::int64_t        m_gspRawModeMs = 0;
    int                 m_gspStabStreak = 0;   // подряд идущих STATUS с 0xC1
    bool                m_gspModeAckSeen = false;
    bool                m_gspModeAckPending = false;
    PlatformModelCfg    m_platformModel{};   // зеркало PlatformModel.* из конфига
    bool                m_platformModelLoaded = false;

    Autotuner m_autotuner;
    // Устойчивый результат AUTOTUNE для SETPOS. Отличается от m_autotuner.result()
    // тем, что НЕ обнуляется новым START / досрочным STOP (auto_tuner.cpp:203,234)
    // и не зависит от m_autotuner.done(). Заполняется ТОЛЬКО успешным finalize()
    // (result.valid) — ручной подстановки Kp/Kd в коде нет.
    TrackerAdapter::ErrorStepGains m_setposTuned{};
    // Текущая пара кандидата AUTOTUNE подаётся в адаптер ЯВНО (не через
    // конфиг), чтобы кандидаты оценивались в том же контуре (+Kv damping),
    // что и последующий SETPOS. Обнуляется на START/STOP.
    TrackerAdapter::ErrorStepGains m_autotuneStepGains{};
    // Диагональный сценарий автонастройки: обе оси шагают одновременно
    // одним набором Kp/Kd (AutotuneConfig::diagonalTests).
    bool m_autotuneDiagonal = false;
    // Период такта автонастройки (по умолчанию 20 мс — прежнее поведение).
    int  m_autotunePeriodMs = 20;
    // Эксперименты latency/speed: оба выключены по умолчанию.
    bool m_extrapolateFeedback = false;
    bool m_autotuneUseFf       = false;
    // Режим позиционирования (SetPos/HoldPos). Независимый такт шагается
    // через stepWithError() в controlStep(); период берём из Step_MS.
    bool m_positionModeActive = false;
    int  m_controlPeriodMs    = 20;
    // HOLDPOS: вырожденный профиль (start == target) уже «done» с первого
    // такта — завершение по done() разрешено только для движущегося SETPOS.
    bool m_holdMode           = false;
    MotionProfile m_profYaw, m_profPitch;
    // Двухосный SETPOS: ОДИН скалярный S-профиль σ(t) (0→|D|), спланированный
    // по максимальной проекции амплитуды — общей хорде. Обе уставки строятся
    // как S + σ(t)·D_i, общий FF = D_i·σ'(t). Одноосные ходы/HoldPos идут
    // прежним путём через m_profYaw/m_profPitch.
    MotionProfile m_profSigma;
    bool   m_sharedSigma = false;
    // Интегратор поперечной коррекции С·e_n (градусы смещения эталона).
    // Обнуляется в setPosition/holdPosition/конце хода и в Hold.
    float  m_ccLateralDeg = 0.0f;
    // Двухфазный SETPOS. APPROACH — штатные усилия и FF, но с упреждением
    // торможения; SETTLE — медленный PID (Kp×0.4, Kd×2), FF плавно гасится;
    // HoldPos — прежний замкнутый контур. Переход по d_rem <= d_brake.
    enum class SetPosPhase : std::uint8_t { Approach, Settle, Hold };
    SetPosPhase m_setPosPhase = SetPosPhase::Hold;
    float   m_settleFfScale   = 1.0f;   // 1 → 0 за kSettleFfRampS в SETTLE
    float   m_setPosRemDeg    = 0.0f;   // последний остаток вдоль хорды, °
    int64_t m_settleSinceMs   = 0;      // метка входа в SETTLE (таймаут)
    PositionController m_posYaw, m_posPitch;
    // Конечная цель 0x3C в координатах КОМАНДЫ (НЕ виртуальная уставка
    // профиля). Нужна для profileError(): кламп применяется к этой цели,
    // а не к промежуточной точке S-профиля, стартующей с текущего угла.
    float m_setPosCmdYaw   = 0.0f;
    float m_setPosCmdPitch = 0.0f;
    // Начало текущего SETPOS-хода для выравнивания траектории в прямую.
    float m_moveStartYaw   = 0.0f;
    float m_moveStartPitch = 0.0f;
    int64_t m_tuneLastOnlineMs = 0;
    float   m_tuneErrAcc = 0;
    int     m_tuneErrCount = 0;
    int     m_tuneFlips = 0;
    float   m_tunePrevErr = 0;
};



#endif
