#ifndef SLEW_RATE_LIMITER_HPP
#define SLEW_RATE_LIMITER_HPP

#include <algorithm>
#include <cmath>

// Ограничитель скорости изменения команды.
//
// ЕДИНИЦЫ: аргумент конструктора — МАКСИМАЛЬНАЯ СКОРОСТЬ в °/с (не приращение
// за кадр!). За шаг dt команда может измениться не более чем на
// m_max_delta * dt. Например SlewRateLimiter(30) при dt=0.02 с даёт не более
// 0.6° за такт; 30° за один 20-мс кадр (=1500 °/с) физически недостижимо —
// аппаратный предел ГСП составляет 30 °/с.
//
// Исторически конструктор получал «дельту за 20 мс» и делил аргумент на
// kDefaultDtS. Это было ОШИБКОЙ единиц: setSlewLimit(30) означало 30° за кадр
// = 1500 °/с вместо 30 °/с. Теперь деления нет, и конфигурационные значения
// (10 / 30) означают ровно 10 / 30 °/с.
class SlewRateLimiter
{
public:
    // Базовый шаг контура, с: 20 мс (Step_MS по умолчанию).
    // Используется только вызовом limit(target) без явного dt.
    static constexpr float kDefaultDtS = 0.02f;

    // maxDeltaDegS — предел скорости изменения команды, °/с.
    // Внутри хранится как есть: maxDeltaPerTick = m_max_delta * dtS.
    explicit SlewRateLimiter(float maxDeltaDegS)
        : m_max_delta(std::isfinite(maxDeltaDegS) ? std::fabs(maxDeltaDegS) : 0.0f) {}

    void reset(float value = 0.0f)
    {
        m_prev = std::isfinite(value) ? value : 0.0f;
    }

    // Старый вызов без dt: шаг считается равным kDefaultDtS (20 мс),
    // т.е. приращение равно m_max_delta * 0.02.
    float limit(float target)
    {
        return limit(target, kDefaultDtS);
    }

    // Вызов с фактическим межкадровым интервалом: Δ = m_max_delta * dtS.
    // Некорректный dt (NaN/Inf/≤0) fallback-ится на базовый шаг, чтобы одно
    // некорректное значение времени не сняло ограничение и не дало рывок команды.
    float limit(float target, float dtS)
    {
        // Одно нечисловое значение не должно навсегда отравить состояние:
        // держим последний корректный выход вместо NaN/Inf.
        if (!std::isfinite(target))
            return m_prev;
        if (!std::isfinite(m_prev))
            m_prev = 0.0f;
        const float dt = (std::isfinite(dtS) && dtS > 0.0f) ? dtS : kDefaultDtS;
        const float maxDelta = m_max_delta * dt;
        const float delta = std::clamp(target - m_prev, -maxDelta, maxDelta);
        m_prev += delta;
        return m_prev;
    }

    // Последняя выданная команда (°/с): используется, чтобы сохранить её
    // через resetControlState() вместо обнуления лимитера на границе шага.
    float value() const { return m_prev; }

private:
    float m_max_delta;  // °/с; приращение за такт = m_max_delta * dtS
    float m_prev = 0.0f;
};

#endif // SLEW_RATE_LIMITER_HPP
