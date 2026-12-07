#ifndef MOTION_PROFILE_H
#define MOTION_PROFILE_H

#include <algorithm>
#include <cstdint>
#include <cmath>

// ═══════════════════════════════════════════════════════════════════
//  1.1  SetPos: виртуальное целеуказание по S-профилю
// ═══════════════════════════════════════════════════════════════════
// Симметричный S-профиль с ОГРАНИЧЕННЫМ ДЖЕРКОМ (7 фаз):
//   jerk+  → const accel  → jerk−  → cruise  → jerk−  → const decel  → jerk+
// Частные случаи (вырождение):
//   5 фаз — нет cruise (triangle), либо нет площадки постоянного ускорения;
//   4 фазы — ускорение не достигает maxAccel (чисто «дельтообразное» a(t)).
// Ta = maxAccel / maxJerk — время выхода ускорения на предел.
// Tj <= Ta — длительность одного джерк-раза (jerk-limited).
// Tacc — полная длительность разгона = Tj + plateau + Tj.
// T = 2*Tacc + Tv (Tv — время cruise).
// Профиль ВИРТУАЛЬНЫЙ: он задаёт целевую позицию для контроллера (1.2),
// а не напрямую скорость привода. По совпадению профиля с фактом
// двигателя оценивают настройку (джерк/ускорение/скорость).
struct MotionProfileConfig {
    float maxSpeed = 20.0f;    // °/s
    float maxAccel = 200.0f;   // °/с²
    float maxJerk  = 2000.0f;  // °/с³
};

class MotionProfile
{
public:
    void plan(float start, float target, const MotionProfileConfig &cfg, int64_t nowMs);
    // Возвращает true, если профиль завершён к моменту nowMs.
    bool advance(int64_t nowMs);
    // ЧИСТАЯ функция времени: результат зависит только от nowMs и параметров
    // последнего plan(), а не от порядка вызовов и не от advance().
    bool sample(int64_t nowMs, float &pos, float &vel, float &acc) const;
    bool done(int64_t nowMs) const;
    // Сохраняет старую семантику: false для тривиального шага и после
    // завершения профиля. На sample()/done() этот флаг НЕ влияет.
    bool valid() const { return m_valid && !m_finished; }
    float target() const { return m_target; }
    double durationMs() const { return m_durationMs; }

    // Растянуть УЖЕ спланированный профиль до общей длительности осей
    // (SetPos: короткая ось растягивается до max(T_yaw,T_pitch)). Масштаб
    // времени k>1 применяется К ФАЗАМ и производным, а НЕ к конфигу:
    //   t'=k·t, v'=v/k, a'=a/k², j'=j/k³, s'=s (посадка в цель точная).
    // Все три предела только УМЕНЬШАЮТСЯ — ни один реальный лимит не
    // нарушается. Возвращает false, если профиль вырожден/уже не короче.
    bool stretchTo(double durationMs);

private:
    // Первая (разгонная) половина профиля на интервале t ∈ [0, T/2].
    // Возвращает модули: перемещение, скорость, ускорение.
    void evaluateFirstHalf(double t, double &disp, double &vel, double &acc) const;

    MotionProfileConfig m_cfg{};
    float m_start = 0.0f, m_target = 0.0f;
    int64_t m_t0 = 0;
    double m_durationMs = 0.0;      // T в миллисекундах

    // Фазовые времена (секунды) и производные константы.
    double m_jerk = 0.0;            // jmax
    double m_Tj = 0.0;              // длительность одного jerk-раза
    double m_Tacc = 0.0;            // полная длительность разгона
    double m_Tv = 0.0;              // длительность cruise
    double m_T = 0.0;               // полная длительность
    double m_aPeak = 0.0;           // jmax * Tj  (<= maxAccel)
    double m_vPeak = 0.0;           // aPeak * (Tacc - Tj) (<= maxSpeed)
    double m_v1 = 0.0, m_q1 = 0.0;  // v, s в конце первого jerk-раза
    double m_v2 = 0.0, m_q2 = 0.0;  // v, s в конце площадки ускорения
    double m_qAcc = 0.0;            // перемещение к концу разгона
    bool m_valid = false;           // профиль с ненулевым перемещением
    bool m_finished = false;        // только для valid(); не влияет на sample/done
};

// ═══════════════════════════════════════════════════════════════════
//  1.1b  Прямолинейность хода: поправка поперечного отклонения от хорды
// ═══════════════════════════════════════════════════════════════════
// Профили X/Z растянуты до общей длительности, но реальные оси с разной
// динамикой отстают по-разному — траектория X-Z изгибается «спиралью».
// Функция чистая и header-only: доступна и production, и тесту без линковки.
//
//   S = (startYaw, startPitch)     — начало хода (фактические углы)
//   T = (targetYaw, targetPitch)   — конечная цель хода
//   P = (actualYaw, actualPitch)   — текущая фактическая точка
//   D = T − S,  |D| = len
//   e = ((P − S) × D) / |D|        — ЗНАКОВОЕ отклонение от хорды, °
//       (cross2(u,v) = u.x*v.z − u.z*v.x; ось yaw = X, pitch = Z)
//
// Возвращаемые поправки к ОШИБКЕ оси тянут точку к прямой по нормали n:
//   n = (−Dz, Dx)/|D|,  corr = k*e*n
//   corrYaw   = −k*e*Dz/|D|
//   corrPitch = +k*e*Dx/|D|
// k — консервативный коэффициент (порядка 0.2–0.5); профиль, пределы и
// пороги не изменяются. Защита: |D| < 1e-3, нефинитные входы, k <= 0
// дают нулевые поправки (вырожденный ход / нулевая или бесконечная цель).
inline void straightPathCorrection(float startYaw, float startPitch,
                                   float targetYaw, float targetPitch,
                                   float actualYaw, float actualPitch,
                                   float k,
                                   float &corrYaw, float &corrPitch)
{
    corrYaw = 0.0f;
    corrPitch = 0.0f;
    if (!(k > 0.0f) || !std::isfinite(k))
        return;
    if (!std::isfinite(startYaw) || !std::isfinite(startPitch) ||
        !std::isfinite(targetYaw) || !std::isfinite(targetPitch) ||
        !std::isfinite(actualYaw) || !std::isfinite(actualPitch))
        return;

    const float dx = targetYaw   - startYaw;
    const float dz = targetPitch - startPitch;
    const float len = std::sqrt(dx * dx + dz * dz);
    if (!std::isfinite(len) || len < 1e-3f)
        return;

    const float ex = actualYaw   - startYaw;
    const float ez = actualPitch - startPitch;
    // SIGNED поперечное отклонение: cross2(P−S, D) / |D|.
    const float e = (ex * dz - ez * dx) / len;
    if (!std::isfinite(e))
        return;

    corrYaw   = -k * e * dz / len;
    corrPitch =  k * e * dx / len;
    if (!std::isfinite(corrYaw) || !std::isfinite(corrPitch)) {
        corrYaw = 0.0f;
        corrPitch = 0.0f;
    }
}

// ═══════════════════════════════════════════════════════════════════
//  1.1c  Прямолинейность хода (подход 2): единая параметрическая прямая
// ═══════════════════════════════════════════════════════════════════
// Вместо прибавки поперечной поправки к профильной ошибке виртуальной
// уставкой становится БЛИЖАЙШАЯ ТОЧКА ХОРДЫ Q к фактической точке:
//   D = T − S,  s = clamp(dot(A−S, D) / |D|², 0, 1)
//   Q = S + s·D,   progress = s
// Ошибка оси Q−A тогда чисто поперечная (перпендикулярна D) и не конфликтует
// с профильным feedforward, который продолжает вести вдоль хорды.
// progress — координата точки на хорде [0;1]. При нефинитных
// входах или |D| < 1e-3 возвращается progress = −1 (невалидный результат):
// вызывающий обязан в этом случае остаться на обычной profileError().
inline void straightPathTargets(float sx, float sz, float tx, float tz,
                                float ax, float az,
                                float &qx, float &qz, float &progress)
{
    qx = 0.0f;
    qz = 0.0f;
    progress = -1.0f;           // sentinel: прямой ход недоступен
    if (!std::isfinite(sx) || !std::isfinite(sz) ||
        !std::isfinite(tx) || !std::isfinite(tz) ||
        !std::isfinite(ax) || !std::isfinite(az))
        return;

    const float dx = tx - sx;
    const float dz = tz - sz;
    const float len = std::sqrt(dx * dx + dz * dz);
    if (!std::isfinite(len) || len < 1e-3f)
        return;
    const float len2 = len * len;

    const float ex = ax - sx;
    const float ez = az - sz;
    float s = (ex * dx + ez * dz) / len2;
    if (!std::isfinite(s))
        return;
    if (s < 0.0f) s = 0.0f;
    else if (s > 1.0f) s = 1.0f;

    qx = sx + s * dx;
    qz = sz + s * dz;
    if (!std::isfinite(qx) || !std::isfinite(qz)) {
        qx = 0.0f;
        qz = 0.0f;
        progress = -1.0f;
        return;
    }
    progress = s;
}

// ═══════════════════════════════════════════════════════════════════
//  1.1d  SIGNED поперечная ошибка хорды и её нормаль (без коэффициента)
// ═══════════════════════════════════════════════════════════════════
// Чистая header-only функция; старые хелперы 1.1b/1.1c НЕ изменяются.
// В отличие от straightPathCorrection() здесь НЕТ k: возвращается сама
// ЗНАКОВАЯ поперечная ошибка и единичная нормаль, чтобы вызывающий код
// мог применить свой консервативный коэффициент C и передать готовую
// поправку отдельным входом контроллера (НЕ прибавляя её к profileError).
//
//   S = (sx, sz) — начало хода (фактические углы)
//   T = (tx, tz) — конечная цель хода
//   P = (ax, az) — текущая фактическая точка
//   D = T − S,  |D| = len
//   e_c = cross2(P−S, D) / |D| = (ex·Dz − ez·Dx) / |D|   [°]
//   n   = (−Dz, Dx) / |D|                     (нормаль хорды)
//
// Возвращает false и нули на выходе при нефинитных входах или |D| < 1e-3
// (вырожденный ход). Знак e_c: >0 — точка слева от направления D в
// координатах (yaw=X, pitch=Z).
inline bool straightPathLateralError(float sx, float sz, float tx, float tz,
                                     float ax, float az,
                                     float &eCross, float &nx, float &nz)
{
    eCross = 0.0f;
    nx = 0.0f;
    nz = 0.0f;
    if (!std::isfinite(sx) || !std::isfinite(sz) ||
        !std::isfinite(tx) || !std::isfinite(tz) ||
        !std::isfinite(ax) || !std::isfinite(az))
        return false;

    const float dx = tx - sx;   // Dx
    const float dz = tz - sz;   // Dz
    const float len = std::sqrt(dx * dx + dz * dz);
    if (!std::isfinite(len) || len < 1e-3f)
        return false;

    const float ex = ax - sx;
    const float ez = az - sz;
    eCross = (ex * dz - ez * dx) / len;
    nx = -dz / len;
    nz =  dx / len;
    if (!std::isfinite(eCross) || !std::isfinite(nx) || !std::isfinite(nz)) {
        eCross = 0.0f;
        nx = 0.0f;
        nz = 0.0f;
        return false;
    }
    return true;
}

// ═══════════════════════════════════════════════════════════════════
//  1.1d-bis  Поперечная ошибка ОТНОСИТЕЛЬНО ЗАДЕРЖАННОЙ ЭТАЛОННОЙ ТОЧКИ
// ═══════════════════════════════════════════════════════════════════
// Хорда фиксируется ОДИН раз в setPosition() по углам на момент команды:
//   S = (sx, sz), T = (tx, tz), D = T − S, n = (−Dz, Dx)/|D|.
// Экспертная формула поперечной коррекции (В ЭТАЛОН, не в ошибку):
//   e_n = nᵀ( y_meas − y_ref(t−τ) )
//   c   = −(k_i/s)·e_n      (интегратор с anti-windup и мёртвой зоной кванта)
//   ccRef = c·n             (адаптер ПРИБАВЛЯET ccRef к эталону, не к ошибке)
// y_ref(t−τ) — точка S-профиля, взятого с задержкой τ (по умолчанию 0.1 с).
// Для неизменной прямой хорды y_ref лежит на ней, поэтому nᵀ(P−R) = −e_c и
// не зависит от τ; явная подстановка R(t−τ) сохранена для точности формулы
// и на случай неидеально прямолинейной уставки.
//
// Возвращает false и нули при вырожденной хорде/нефинитных входах.
inline bool straightPathNormalError(float sx, float sz, float tx, float tz,
                                    float measuredYaw, float measuredPitch,
                                    float refYawDelayed, float refPitchDelayed,
                                    float &en, float &nx, float &nz)
{
    float unusedCross = 0.0f;
    if (!straightPathLateralError(sx, sz, tx, tz, measuredYaw, measuredPitch,
                                  unusedCross, nx, nz))
        return false;
    en = nx * (measuredYaw   - refYawDelayed) +
         nz * (measuredPitch - refPitchDelayed);
    if (!std::isfinite(en)) {
        en = 0.0f;
        return false;
    }
    return true;
}

// ═══════════════════════════════════════════════════════════════════
//  1.1e  Тормозное упреждение SETPOS: остаток пути вдоль хорды
// ═══════════════════════════════════════════════════════════════════
// D = T − S, |D| = len, u = D/|D|, P — факт, V — скорость факта из STATUS.
//   d_rem    = |D| − (P−S)·u     [°]   >0 — ещё не доехали, <0 — перелёт
//   v_along  = V·u               [°/с] проекция скорости факта на хорду
//   d_brake  = |v_along|·(τ_brake + L_delay) + margin
// Переход APPROACH → SETTLE ровно при d_rem <= d_brake: тормозим ЗАРАНЕЕ,
// пока есть запас по пути. τ_brake — инерция привода из модели (~0.06 с),
// L_delay — задержка STATUS/команды (~0.1 с), margin 0.3–0.5°.
// Чистая header-only функция; при вырожденной хорде/нефинитных входах
// возвращает false и нули.
inline bool chordBrakeState(float sx, float sz, float tx, float tz,
                            float ax, float az, float vYaw, float vPitch,
                            float tauBrakeS, float delayS, float marginDeg,
                            float &remDeg, float &vAlongDegS, float &brakeDeg)
{
    remDeg = 0.0f;
    vAlongDegS = 0.0f;
    brakeDeg = 0.0f;
    if (!std::isfinite(sx) || !std::isfinite(sz) ||
        !std::isfinite(tx) || !std::isfinite(tz) ||
        !std::isfinite(ax) || !std::isfinite(az) ||
        !std::isfinite(vYaw) || !std::isfinite(vPitch) ||
        !std::isfinite(tauBrakeS) || !std::isfinite(delayS) ||
        !std::isfinite(marginDeg))
        return false;

    const double dx = static_cast<double>(tx) - static_cast<double>(sx);
    const double dz = static_cast<double>(tz) - static_cast<double>(sz);
    const double len = std::sqrt(dx * dx + dz * dz);
    if (!std::isfinite(len) || len < 1e-3)
        return false;

    const double ex = static_cast<double>(ax) - static_cast<double>(sx);
    const double ez = static_cast<double>(az) - static_cast<double>(sz);
    const double along = (ex * dx + ez * dz) / len;
    const double vAlong = (static_cast<double>(vYaw) * dx +
                           static_cast<double>(vPitch) * dz) / len;
    remDeg = static_cast<float>(len - along);
    vAlongDegS = static_cast<float>(vAlong);
    const double tau = std::max(0.0, static_cast<double>(tauBrakeS));
    const double delay = std::max(0.0, static_cast<double>(delayS));
    const double margin = std::max(0.0, static_cast<double>(marginDeg));
    brakeDeg = static_cast<float>(std::fabs(vAlong) * (tau + delay) + margin);
    return std::isfinite(remDeg) && std::isfinite(vAlongDegS) &&
           std::isfinite(brakeDeg);
}

#endif // MOTION_PROFILE_H
