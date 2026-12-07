#ifndef PID_REGULATOR_HPP
#define PID_REGULATOR_HPP


class PIDRegulator
{
public:
    PIDRegulator();
    PIDRegulator(float kp, float ki, float kd, float output_lim);

    // Старый путь: dt не используется, формулы точно повторяют исходник.
    float calc(float err);
    // Новый путь: dt в секундах. Если оба флага выключены — результат
    // идентичен calc(err) (dt игнорируется).
    float calc(float err, float dt);

    void set_coefs(float kp, float ki, float kd, float output_lim, float integral_lim);
    void reset();

    // Зона нечувствительности ИНТЕГРАЛА, ° (0 — старое поведение байт-в-байт).
    // Используется ТОЛЬКО SETPOS-шагом: пока |err| внутри полосы сходимости,
    // интеграл не накапливается, а мягко сбрасывается с постоянной m_tt.
    // Иначе при застывшем остатке (квантование
    // телеметрии / мёртвая зона привода) Ki=0.1 без dt копит err*Ki КАЖДЫЙ
    // такт до iLim, и команда медленно сползает, раскачивая ось.
    // Интегратор НЕ отключается: вне полосы он работает как прежде,
    // плюс conditional integration при насыщении выхода.
    void setIntegralDeadband(float deg);
    float integralDeadband() const { return m_integral_deadband; }

    // ── Экспериментальные режимы (все выключены по умолчанию) ─────────────
    // use_dt: I += err*Ki*dt, D = (err-prev)*Kd/dt + ФНЧ производной,
    //         условное интегрирование (anti-windup).
    void setUseDt(bool use);
    bool useDt() const { return m_use_dt; }

    // dt, используемый calc(err) и как fallback для некорректного dt в calc(err,dt).
    // Значение в секундах; по умолчанию 0.02 (шаг Step_MS=20).
    void setDt(float dt);

    // use_two_dof: P полный, D по измерению с весом beta
    //              (-beta*d(measurement)/dt, measurement = -err),
    //              back-calculation anti-windup. При выключенном флаге —
    //              точная старая формула (D по ошибке, без beta).
    void setUseTwoDof(bool use);
    bool useTwoDof() const { return m_use_two_dof; }

    // Параметры новых режимов (все имеют разумные значения по умолчанию).
    void setDerivativeFilterTau(float tau);   // Tf производной, с (по умолч. 0.05)
    void setTwoDofBeta(float beta);           // вес D по измерению (по умолч. 0.6)
    void setBackCalcTt(float tt);             // постоянная back-calculation, с (0.2)

private:
    float sanitizeDt(float dt) const;
    float calcDtAware(float err, float dt);

    float m_ki = 0, m_kp = 0, m_kd = 0;
    float m_err_prev = 0;
    float m_integ = 0;
    float m_output_lim = 0.02;
    float m_integ_lim = 0.01;

    bool m_use_dt = false;
    bool m_use_two_dof = false;
    float m_dt = 0.02f;       // с
    float m_tau_d = 0.05f;    // с, фильтр производной
    float m_beta = 0.6f;      // 2-DOF: вес D по измерению
    float m_tt = 0.2f;        // с, back-calculation
    float m_d_filt = 0;       // отфильтрованная производная
    float m_integral_deadband = 0.0f;  // °, зона замораживания интеграла (default OFF)
}; /* PIDRegulator */

#endif /* PID_REGULATOR_HPP */
