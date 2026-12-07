#ifndef SIMPLE_EXPONENTIAL_FILTER_H
#define SIMPLE_EXPONENTIAL_FILTER_H

#include <cmath>

/**
 * Простой экспоненциальный фильтр для сглаживания значений
 */
class SimpleExponentialFilter {
private:
    float alpha_;           // Коэффициент сглаживания (0 < alpha <= 1)
    float filtered_value_;  // Текущее отфильтрованное значение
    bool initialized_;       // Флаг инициализации

public:
    /**
     * Конструктор
     * @param alpha Коэффициент сглаживания (0 < alpha <= 1)
     *              alpha близко к 1 - быстрая реакция, слабое сглаживание
     *              alpha близко к 0 - медленная реакция, сильное сглаживание
     * Некорректные значения (включая NaN/Inf) заменяются на 0.1.
     */
    SimpleExponentialFilter(float alpha = 0.1)
        : alpha_(0.1f), filtered_value_(0.0), initialized_(false) {
        setAlpha(alpha);
    }

    /**
     * Обновление фильтра новым измерением
     * @param measurement Новое измерение
     * @return Отфильтрованное значение
     */
    float update(float measurement) {
        // Нечисловое измерение игнорируется: иначе NaN/Inf навсегда
        // «залипнет» в filtered_value_ и уйдёт в PID-контур.
        if (!std::isfinite(measurement))
            return filtered_value_;
        if (!initialized_) {
            filtered_value_ = measurement;
            initialized_ = true;
        } else {
            filtered_value_ = alpha_ * measurement + (1.0 - alpha_) * filtered_value_;
        }
        return filtered_value_;
    }

    /**
     * Получить текущее отфильтрованное значение
     */
    double getValue() const {
        return filtered_value_;
    }

    /**
     * Сбросить фильтр
     */
    void reset() {
        initialized_ = false;
        filtered_value_ = 0.0;
    }

    /**
     * Установить новый коэффициент сглаживания.
     * Некорректные значения (включая NaN/Inf) игнорируются.
     */
    void setAlpha(float alpha) {
        if (std::isfinite(alpha) && alpha > 0.0f && alpha <= 1.0f) {
            alpha_ = alpha;
        }
    }

    /**
     * Получить коэффициент сглаживания
     */
    double getAlpha() const {
        return alpha_;
    }

    /**
     * Проверить, инициализирован ли фильтр
     */
    bool isInitialized() const {
        return initialized_;
    }
};

#endif // SIMPLE_EXPONENTIAL_FILTER_H
