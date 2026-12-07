#ifndef POSITION_CONTROLLER_H
#define POSITION_CONTROLLER_H

// ═══════════════════════════════════════════════════════════════════
//  1.2  HoldPos / позиционный контроллер
// ═══════════════════════════════════════════════════════════════════
// Принимает целевую позицию (из 1.1 или HoldPos) и фактический угол,
// выдаёт ошибку в СИСТЕМЕ КООРДИНАТ PID. Преобразование задаётся
// масштабом и знаком — системы координат команд и PID могут не совпадать.
// Здесь же обрабатываются запрещённые положения и пределы.
//
// ВАЖНО: дефолты объекта — тождественное преобразование (scale=1,
// invert=false, границы ±90°, запрещённых зон нет), поэтому старые
// вызывающие кодом setTransform() не меняют своё поведение. ПРАКТИЧЕСКИЕ
// пределы оси задаёт SettingsManager: для X (курс, без остановов) по
// умолчанию ±359° (совпадает с валидацией 0x3C), для Z (тангаж, с
// остановами) ±90°.
struct AxisTransform {
    // Запрещённый диапазон задаётся УЖЕ в системе координат PID
    // (после scale/invert). Границы включаются в разрешённую область:
    // запрещено строгое попадание внутрь (lo < value < hi).
    struct Range {
        float lo = 0.0f;
        float hi = 0.0f;
    };

    // Фиксированный массив вместо std::vector: AxisTransform остаётся
    // POD-подобным (никаких аллокаций в горячем контуре контура).
    static constexpr int kMaxForbidden = 4;

    float scale = 1.0f;     // коэффициент перевода команды в градусы PID
    bool  invert = false;   // инверсия оси
    float minDeg = -90.0f;
    float maxDeg =  90.0f;
    int   forbiddenCount = 0;              // активные записи [0; forbiddenCount)
    Range forbidden[kMaxForbidden] = {};   // неактивные записи не используются

    // Команда → градусы PID (без клампа). Удобно для логов/диагностики.
    float transformTarget(float targetCmd) const
    {
        float v = targetCmd * scale;
        if (invert)
            v = -v;
        return v;
    }

    // Безопасная установка зон: отбрасывает невалидные (нефинитные,
    // нулевой/обратный диапазон) и ограничивает число зон kMaxForbidden.
    void setZones(const Range *zones, int count)
    {
        forbiddenCount = 0;
        if (!zones) return;
        for (int i = 0; i < count && i < kMaxForbidden; ++i) {
            const Range &r = zones[i];
            if (!(r.lo < r.hi)) continue;                    // уже отфильтровано конфигом
            forbidden[forbiddenCount++] = r;
        }
    }
};

class PositionController
{
public:
    void setTransform(const AxisTransform &t) { m_t = t; }
    const AxisTransform &transform() const { return m_t; }

    // Конечная команда (система координат КОМАНДЫ) → легальное значение в
    // системе PID: пределы оси + запрещённые зоны + защита от нефинитного
    // ввода. clamped=true, если значение реально ограничивалось.
    // Используется при ПРИЁМЕ команды (явный лог клампа) и в profileError().
    float clampTarget(float targetCmd, bool &clamped) const;

    // Обычная (непрофильная) ошибка: targetCmd — в координатах КОМАНДЫ,
    // actualDeg — в системе PID. clamped=false, если уставка не ограничена
    // ни пределами, ни зоной. Поведение НЕ изменено (обратная совместимость).
    float error(float targetCmd, float actualDeg, bool &clamped) const;

    // Профильная ошибка SETPOS. finalTargetCmd — КОНЕЧНАЯ цель 0x3C в
    // координатах команды; virtualPidDeg — промежуточная виртуальная уставка
    // S-профиля УЖЕ в системе PID; actualDeg — фактический угол в системе PID.
    //
    // Кламп/зоны применяются ТОЛЬКО к конечной цели (clamped — diagnostics).
    // Виртуальная уставка НЕ клампится: профиль начинается с ТЕКУЩЕГО угла,
    // который может находиться вне диапазона оси (напр. 168.7° при X=±90°).
    // Кламп виртуальной точки давал ложную ошибку 90−168.7=−78.7°, контур
    // сразу уходил в HoldPos и платформа не двигалась (лог: cmd=−30 °/с).
    float profileError(float finalTargetCmd, float virtualPidDeg,
                       float actualDeg, bool &clamped) const;

private:
    // Единственная реализация клампа: используется error() и profileError().
    float legalTarget(float targetCmd, bool &clamped) const;
    AxisTransform m_t;
};

#endif // POSITION_CONTROLLER_H
