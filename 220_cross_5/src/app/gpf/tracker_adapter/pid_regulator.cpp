#include "pid_regulator.hpp"
#include <cmath>
#include <math.h>
#include <algorithm>


PIDRegulator::PIDRegulator(float kp, float ki, float kd, float output_lim)
    : m_ki(ki), m_kp(kp), m_kd(kd), m_output_lim(std::fabs(output_lim)),
      // Интегральный лимит должен быть осмысленным и неотрицательным.
      // У конструктора нет отдельного параметра для него — используем
      // предел выхода как разумный верхний предел накопления интеграла.
      m_integ_lim(std::fabs(output_lim))
{

} /* PIDRegulator(...) */

PIDRegulator::PIDRegulator()
{

} /* PIDRegulator */

void PIDRegulator::set_coefs(float kp, float ki, float kd, float output_lim, float integral_lim)
{
    m_ki = ki;
    m_kp = kp;
    m_kd = kd;
    // Оба лимита — модули. Отрицательный предел в конфиге раньше инвертировал
    // знак команды: fabs(output) > (-lim) всегда истинно, и positively
    // направленный выход возвращался отрицательным (положительная обратная
    // связь в контуре сопровождения).
    m_output_lim = std::fabs(output_lim);
    m_integ_lim = std::fabs(integral_lim);
} /* set_coefs */

void PIDRegulator::reset()
{
    m_integ = 0;
    m_err_prev = 0;
    m_d_filt = 0;
} /* reset */

void PIDRegulator::setIntegralDeadband(float deg)
{
    // Полоса задаётся в градусах; нечисловое значение = выключено.
    // Сеттер НЕ сбрасывает состояние: его можно вызывать на каждом шаге.
    m_integral_deadband = std::isfinite(deg) ? std::fabs(deg) : 0.0f;
}

void PIDRegulator::setUseDt(bool use)
{
    if (m_use_dt == use)
        return;
    m_use_dt = use;
    // Переход между формулами меняет смысл m_err_prev/m_d_filt — начинаем
    // с чистого состояния, чтобы не получить однокадровый скачок D.
    reset();
}

void PIDRegulator::setDt(float dt)
{
    const float v = std::isfinite(dt) ? std::fabs(dt) : 0.02f;
    m_dt = std::clamp(v, 0.001f, 0.2f);
}

void PIDRegulator::setUseTwoDof(bool use)
{
    if (m_use_two_dof == use)
        return;
    m_use_two_dof = use;
    reset();
}

void PIDRegulator::setDerivativeFilterTau(float tau)
{
    // tau <= 0 → фильтр выключается (a = 1, берём сырую производную).
    m_tau_d = (std::isfinite(tau) && tau > 0.0f) ? tau : 0.0f;
}

void PIDRegulator::setTwoDofBeta(float beta)
{
    m_beta = std::clamp(std::isfinite(beta) ? beta : 0.6f, 0.0f, 1.0f);
}

void PIDRegulator::setBackCalcTt(float tt)
{
    m_tt = (std::isfinite(tt) && tt > 0.0f) ? tt : 0.2f;
}

float PIDRegulator::sanitizeDt(float dt) const
{
    if (!std::isfinite(dt) || dt <= 0.0f)
        return m_dt;
    return std::clamp(dt, 0.001f, 0.2f);
}

float PIDRegulator::calc(float err)
{
    return calc(err, m_dt);
} /* calc */

float PIDRegulator::calc(float err, float dt)
{
    // Нечисловая ошибка (например, NaN из телеметрии FOV) не должна
    // безвозвратно портить интеграл и err_prev — держим состояние и выдаём 0.
    if (!std::isfinite(err))
        return 0.0f;

    // ══════════════════════════════════════════════════════════════════════
    //  ТОЧНО старая формула: ни один новый флаг не включён. Работает
    //  в том числе при вызове calc(err, dt) — dt сознательно игнорируется.
    // ══════════════════════════════════════════════════════════════════════
    if (!m_use_dt && !m_use_two_dof)
    {
        float p_gain = err * m_kp;
        float d_gain = (err - m_err_prev) * m_kd;
        if (m_integral_deadband > 0.0f)
        {
            // SETPOS: в полосе сходимости остаток считается закрытым —
            // интеграл НЕ копим и МЯГКО сбрасываем накопленное. Без сброса
            // m_integ=iLim (накопленный на подходе) держал бы постоянную
            // команду и переезжал через цель → новый реверс. Постоянная
            // времени берётся из уже существующего m_tt (back-calculation),
            // НОВЫХ «ручных» усилений/констант не вводится.
            if (std::fabs(err) <= m_integral_deadband)
            {
                const float tau = (m_tt > 0.0f) ? m_tt : 0.2f;
                m_integ *= std::exp(-sanitizeDt(dt) / tau);
            }
            else
            {
                // Вне полосы — conditional integration: при насыщении выхода
                // не добавляем интеграл, если он толкает в ту же сторону.
                const float u_pre = p_gain + d_gain + m_integ;
                const float lim_pre = std::fabs(m_output_lim);
                if (std::fabs(u_pre) < lim_pre || (err * u_pre) <= 0.0f)
                    m_integ = err * m_ki + m_integ;
            }
        }
        else
        {
            // ТОЧНО старая формула (ветка по умолчанию, все остальные контуры).
            m_integ = err * m_ki + m_integ;
        }
        // Симметричный clamp по модулю: знак m_integ сохраняется независимо
        // от знака переданного лимита (раньше формула инвертировала знак).
        if(std::fabs(m_integ) > std::fabs(m_integ_lim))
        {
            m_integ = std::copysign(std::fabs(m_integ_lim), m_integ);
        }

        m_err_prev = err;
        float output = p_gain + d_gain + m_integ;
        const float lim = std::fabs(m_output_lim);   // защита и от прямого white-box присваивания
        if(std::fabs(output) > lim)
        {
            return std::copysign(lim, output);
        }
        return output;
    }

    return calcDtAware(err, sanitizeDt(dt));
} /* calc */

float PIDRegulator::calcDtAware(float err, float dt)
{
    // ══════════════════════════════════════════════════════════════════════
    //  dt-корректный ПИД (M3) + опционально 2-DOF (M4).
    //  Интеграл: m_integ += err*Ki*dt (Ki — в единицах «выход/с»).
    //  Дифференциал: D = Kd*(err-prev)/dt, с ФНЧ tau (по умолч. 50 мс).
    //  Условное интегрирование: не копим при насыщении, если err и u
    //  одного знака. 2-DOF добавляет back-calculation и D ПО ИЗМЕРЕНИЮ
    //  с весом beta: D = -beta*Kd*de/dt (измерение — сама ошибка; знак
    //  минус убирает удар по уставке и гасит перелёт). P остаётся ПОЛНЫМ —
    //  ровно как в control_analysis/sim/loop_sim.py, где beta входит только
    //  в D-член (p_term = KP*filt). При beta=1.0 D совпадает с обычным
    //  dt-ПИД с инвертированным знаком.
    // ══════════════════════════════════════════════════════════════════════
    const float p_gain = m_kp * err;

    const float d_raw = (err - m_err_prev) / dt;
    const float a_d = (m_tau_d > 0.0f) ? (dt / (m_tau_d + dt)) : 1.0f;
    m_d_filt += a_d * (m_kd * d_raw - m_d_filt);
    // Обычный PID: D по ошибке (без beta). 2-DOF: D по измерению с весом
    // beta = -beta*d(measurement)/dt (симуляция: beta только в D-члене).
    const float d_gain = m_use_two_dof ? (-m_beta * m_d_filt) : m_d_filt;

    // I, доступный в этом шаге — ещё не обновлённый.
    const float u0 = p_gain + m_integ + d_gain;
    const float lim = std::fabs(m_output_lim);
    const float u_sat = (lim > 0.0f && std::fabs(u0) > lim)
                        ? std::copysign(lim, u0) : u0;

    // Условное интегрирование: при насыщении и совпадающем знаке ошибки
    // интеграл не растёт (классический anti-windup). В 2-DOF порог заранее
    // сдвинут до 0.8*outLim — так интеграл не «разгоняет» перелёт, который
    // потом не успевает гасить ослабленный beta-ом D (см. sim/RESULTS.md).
    const float awLim = m_use_two_dof ? 0.8f * lim : lim;
    float i_new = m_integ;
    if (std::fabs(err) <= m_integral_deadband)
    {
        // SETPOS в полосе: мягкий сброс интеграла с той же постоянной m_tt.
        const float tau = (m_tt > 0.0f) ? m_tt : 0.2f;
        i_new *= std::exp(-dt / tau);
    }
    else if (std::fabs(u0) < awLim || (err * u0) <= 0.0f)
        i_new += m_ki * err * dt;
    if (m_use_two_dof && m_tt > 0.0f)
        i_new += (dt / m_tt) * (u_sat - u0);   // back-calculation

    if (std::fabs(i_new) > std::fabs(m_integ_lim))
        i_new = std::copysign(std::fabs(m_integ_lim), i_new);
    m_integ = i_new;
    m_err_prev = err;

    return u_sat;
} /* calcDtAware */
