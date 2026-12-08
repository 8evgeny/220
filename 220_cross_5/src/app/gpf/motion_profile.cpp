#include "motion_profile.h"

#include <algorithm>
#include <cmath>

// ═══════════════════════════════════════════════════════════════════
//  Детерминированный S-профиль с ограниченным джерком (виртуальное
//  целеуказание).  Позиция/скорость/ускорение считаются АНАЛИТИЧЕСКИ
//  из времени; никакого численного интегрирования и кэша состояния.
//
//  Обозначения (d = |target-start|, s = sign(target-start)):
//      Ta = amax / jmax          — выход ускорения на предел
//      Tj <= Ta                  — один джерк-раз
//      A  = jmax * Tj            — пиковое ускорение  (|a| <= amax)
//      Tacc = Tj + plateau + Tj  — разгон целиком
//      V  = A * (Tacc - Tj)      — пиковая скорость   (|v| <= vmax)
//      Tv — cruise, T = 2*Tacc + Tv
//      d  = V * (Tacc + Tv)
//
//  Выбор фаз (все три предела реально участвуют):
//    v_a = amax*Ta = amax²/jmax — пиковая скорость при Tj=Ta, plateau=0.
//    Tj_cap = min(Ta, sqrt(vmax/jmax));
//    plateau_cap = (vmax >= v_a) ? vmax/amax - Ta : 0;
//    d_crit = vmax * (2*Tj_cap + plateau_cap).
//    • d >= d_crit          → cruise; Tj=Tj_cap, plateau=plateau_cap (7 фаз,
//                             либо 5, если plateau_cap==0).
//    • d < d_crit и vmax>v_a → без cruise, Tj=Ta:
//                             d = amax*(Tacc-Ta)*Tacc ⇒
//                             Tacc = (Ta + sqrt(Ta² + 4d/amax))/2  (5 фаз).
//                             Если Tacc < 2*Ta → Tj = cbrt(d/(2*jmax)),
//                             Tacc = 2*Tj (4 фазы, A < amax).
//    • d < d_crit и vmax<=v_a → A < amax всегда:
//                             Tj = cbrt(d/(2*jmax)), Tacc = 2*Tj (4 фазы).
//
//  Симметрия: для t > T/2 берём u = T-t из первой половины и отображаем
//      p(t) = target - s*p_fwd(u),  v(t) = s*v_fwd(u),  a(t) = -s*a_fwd(u).
//  Отсюда p(T)=target, v(T)=0, a(T)=0 ТОЧНО, а cruise и обе площадки
//  согласованы в стыках без накопления ошибки.
// ═══════════════════════════════════════════════════════════════════

namespace {

// Некорректные (нефинитные/неположительные) значения → предел по умолчанию.
double sanitizeLimit(double value, double fallback, double floorValue)
{
    const double mag = std::fabs(value);
    if (!std::isfinite(mag) || mag <= 0.0) return fallback;
    return std::max(mag, floorValue);
}

} // namespace

void MotionProfile::plan(float start, float target,
                         const MotionProfileConfig &cfg, int64_t nowMs)
{
    m_cfg = cfg;
    m_start = start;
    m_target = target;
    m_t0 = nowMs;
    m_finished = false;

    const double d = std::fabs(static_cast<double>(target) -
                               static_cast<double>(start));
    m_valid = std::isfinite(d) && d > 1e-4;

    // Тривиальный/некорректный шаг: мгновенный, завершённый профиль.
    if (!m_valid) {
        m_durationMs = 0.0;
        m_jerk = m_Tj = m_Tacc = m_Tv = m_T = 0.0;
        m_aPeak = m_vPeak = 0.0;
        m_v1 = m_q1 = m_v2 = m_q2 = m_qAcc = 0.0;
        return;
    }

    const double vmax = sanitizeLimit(cfg.maxSpeed,  20.0,   0.1);
    const double amax = sanitizeLimit(cfg.maxAccel, 200.0,   1.0);
    const double jmax = sanitizeLimit(cfg.maxJerk,  2000.0,  1.0);

    m_jerk = jmax;
    const double Ta = amax / jmax;
    const double vAtFullAccel = amax * Ta;             // amax² / jmax
    const double TjForVmax = std::sqrt(vmax / jmax);  // без площадки a=const
    const double TjCap = std::min(Ta, TjForVmax);
    const double plateauCap = (vmax >= vAtFullAccel)
                            ? std::max(0.0, vmax / amax - Ta) : 0.0;
    const double TaccCap = 2.0 * TjCap + plateauCap;
    const double dCrit = vmax * TaccCap;

    double Tj, Tacc, Tv;
    if (d >= dCrit) {
        // Cruise: оба предела достигаются ровно в точке перехода.
        Tj = TjCap;
        Tacc = TaccCap;
        Tv = d / vmax - Tacc;
        if (Tv < 0.0) Tv = 0.0;             // защита от округления
    } else if (plateauCap > 0.0) {
        // Нет cruise, но ускорение доходит до amax.
        Tj = Ta;
        Tacc = 0.5 * (Ta + std::sqrt(Ta * Ta + 4.0 * d / amax));
        if (Tacc < 2.0 * Ta) {
            // Ускорение не успевает выйти на предел: Tj < Ta.
            Tj = std::cbrt(d / (2.0 * jmax));
            Tacc = 2.0 * Tj;
        }
        Tv = 0.0;
    } else {
        // vmax < amax²/jmax: скорость ограничивает раньше ускорения.
        Tj = std::cbrt(d / (2.0 * jmax));
        Tacc = 2.0 * Tj;
        Tv = 0.0;
    }

    // Защита от вычислительного выхода за границы при d ≈ d_crit.
    Tj = std::min(Tj, Ta);
    Tacc = std::max(Tacc, 2.0 * Tj);

    m_Tj = Tj;
    m_Tacc = Tacc;
    m_Tv = Tv;
    m_T = 2.0 * Tacc + Tv;
    m_durationMs = 1000.0 * m_T;

    const double plateau = Tacc - 2.0 * Tj;
    m_aPeak = jmax * Tj;
    m_vPeak = m_aPeak * (Tacc - Tj);
    m_v1 = 0.5 * jmax * Tj * Tj;
    m_q1 = jmax * Tj * Tj * Tj / 6.0;
    m_v2 = m_v1 + m_aPeak * plateau;
    m_q2 = m_q1 + m_v1 * plateau + 0.5 * m_aPeak * plateau * plateau;
    m_qAcc = 0.5 * m_vPeak * Tacc;
}

void MotionProfile::evaluateFirstHalf(double t, double &disp,
                                      double &vel, double &acc) const
{
    const double Tj = m_Tj;
    const double j = m_jerk;

    if (t <= Tj) {
        // jerk+: a = j*t, v = j*t²/2, s = j*t³/6
        acc = j * t;
        vel = 0.5 * j * t * t;
        disp = j * t * t * t / 6.0;
    } else if (t <= m_Tacc - Tj) {
        // const accel: a = A
        const double tau = t - Tj;
        acc = m_aPeak;
        vel = m_v1 + m_aPeak * tau;
        disp = m_q1 + m_v1 * tau + 0.5 * m_aPeak * tau * tau;
    } else if (t <= m_Tacc) {
        // jerk−: a = A - j*x
        const double x = t - (m_Tacc - Tj);
        acc = m_aPeak - j * x;
        vel = m_v2 + m_aPeak * x - 0.5 * j * x * x;
        disp = m_q2 + m_v2 * x + 0.5 * m_aPeak * x * x - j * x * x * x / 6.0;
    } else {
        // cruise: a = 0, v = V
        acc = 0.0;
        vel = m_vPeak;
        disp = m_qAcc + m_vPeak * (t - m_Tacc);
    }
}

bool MotionProfile::stretchTo(double durationMs)
{
    if (!m_valid || !std::isfinite(durationMs) || !(m_durationMs > 0.0))
        return false;
    const double k = durationMs / m_durationMs;
    if (!(k > 1.0 + 1e-9)) return false;          // только растяжение

    // Одинаковый масштаб для ВСЕХ фаз: стыки остаются непрерывными.
    m_Tj   *= k;
    m_Tacc *= k;
    m_Tv   *= k;
    m_T        = durationMs * 0.001;   // без накопления ошибки округления
    m_durationMs = durationMs;

    // Производные по новому времени (перемещения m_q* не меняются):
    //   s(t) = q(t/k) ⇒ v'=v/k, a'=a/k², j'=j/k³.
    m_jerk  /= k * k * k;
    m_aPeak /= k * k;
    m_vPeak /= k;
    m_v1    /= k;
    m_v2    /= k;
    return true;
}

bool MotionProfile::advance(int64_t nowMs)
{
    const bool finished = done(nowMs);
    if (finished) m_finished = true;
    return finished;
}

bool MotionProfile::sample(int64_t nowMs, float &pos, float &vel, float &acc) const
{
    pos = m_start;
    vel = 0.0f;
    acc = 0.0f;
    if (!m_valid) return false;

    const double t = static_cast<double>(nowMs - m_t0) * 0.001;
    if (!(t > 0.0)) return true;              // до начала профиля
    if (t + 1e-12 >= m_T) {                   // включая t >= T
        pos = m_target;
        return true;
    }

    const bool mirror = (t > 0.5 * m_T);
    double disp = 0.0, speed = 0.0, magnitude = 0.0;
    evaluateFirstHalf(mirror ? (m_T - t) : t, disp, speed, magnitude);

    const double dir = (m_target > m_start) ? 1.0 : -1.0;
    const double p = mirror ? static_cast<double>(m_target) - dir * disp
                            : static_cast<double>(m_start) + dir * disp;
    pos = static_cast<float>(p);
    vel = static_cast<float>(dir * speed);
    acc = static_cast<float>(mirror ? -dir * magnitude : dir * magnitude);
    return true;
}

bool MotionProfile::done(int64_t nowMs) const
{
    if (!m_valid) return true;
    const double t = static_cast<double>(nowMs - m_t0) * 0.001;
    return t + 1e-12 >= m_T;
}
