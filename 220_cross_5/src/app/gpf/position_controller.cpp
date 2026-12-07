#include "position_controller.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

inline bool zoneIsValid(const AxisTransform::Range &r)
{
    return std::isfinite(r.lo) && std::isfinite(r.hi) && r.lo < r.hi;
}

} // namespace

float PositionController::legalTarget(float targetCmd, bool &clamped) const
{
    // 1) Команда → система координат PID (масштаб и инверсия оси).
    float targetRaw = m_t.transformTarget(targetCmd);

    float loLim = std::isfinite(m_t.minDeg) ? m_t.minDeg : -90.0f;
    float hiLim = std::isfinite(m_t.maxDeg) ? m_t.maxDeg :  90.0f;
    if (loLim > hiLim)
        std::swap(loLim, hiLim);

    // Защита от нефинитной уставки: уводим на ближайший предел и помечаем
    // как ограниченную, чтобы контур не получил NaN в ошибке.
    if (!std::isfinite(targetRaw)) {
        targetRaw = std::signbit(targetRaw) ? loLim : hiLim;
        clamped = true;
    } else {
        clamped = false;
    }

    // 2) Глобальные пределы.
    float targetPid = std::clamp(targetRaw, loLim, hiLim);
    if (targetPid != targetRaw)
        clamped = true;

    // Зоны нормализуем на лету (конфиг тоже проверяет, но здесь — последний рубеж):
    // границы зоны сужаются до действующих пределов оси.
    auto zoneBounds = [&](int i, float &zlo, float &zhi) -> bool {
        if (i < 0 || i >= m_t.forbiddenCount || i >= AxisTransform::kMaxForbidden)
            return false;
        const AxisTransform::Range &r = m_t.forbidden[i];
        if (!zoneIsValid(r)) return false;
        zlo = std::clamp(r.lo, loLim, hiLim);
        zhi = std::clamp(r.hi, loLim, hiLim);
        return zlo < zhi;
    };
    auto insideAny = [&](float v) -> bool {
        for (int i = 0; i < m_t.forbiddenCount && i < AxisTransform::kMaxForbidden; ++i) {
            float zlo = 0.0f, zhi = 0.0f;
            if (zoneBounds(i, zlo, zhi) && v > zlo && v < zhi)
                return true;
        }
        return false;
    };

    // 3) Запрещённые зоны: ищем ближайшую разрешённую точку. Кандидаты —
    //    пределы оси и обе границы каждой зоны; это надёжнее последовательного
    //    клампа при перекрывающихся/соседних зонах (не бывает ping-pong).
    if (insideAny(targetPid)) {
        float best = targetPid;
        float bestDist = std::numeric_limits<float>::infinity();
        auto consider = [&](float cand) {
            cand = std::clamp(cand, loLim, hiLim);
            if (insideAny(cand)) return;
            const float d = std::fabs(cand - targetPid);
            if (d < bestDist) {
                bestDist = d;
                best = cand;
            }
        };
        consider(loLim);
        consider(hiLim);
        for (int i = 0; i < m_t.forbiddenCount && i < AxisTransform::kMaxForbidden; ++i) {
            float zlo = 0.0f, zhi = 0.0f;
            if (!zoneBounds(i, zlo, zhi)) continue;
            consider(zlo);
            consider(zhi);
        }

        if (!std::isfinite(bestDist)) {
            // Патологический конфиг: зоны накрывают ВСЕ доступные точки.
            // Ограниченный проход по ближайшей границе первой найденной зоны.
            float v = targetPid;
            for (int pass = 0; pass < AxisTransform::kMaxForbidden * 2; ++pass) {
                int hit = -1;
                float zlo = 0.0f, zhi = 0.0f;
                for (int i = 0; i < m_t.forbiddenCount && i < AxisTransform::kMaxForbidden; ++i) {
                    float a = 0.0f, b = 0.0f;
                    if (zoneBounds(i, a, b) && v > a && v < b) {
                        hit = i; zlo = a; zhi = b; break;
                    }
                }
                if (hit < 0) break;
                v = (v - zlo <= zhi - v) ? zlo : zhi;
                v = std::clamp(v, loLim, hiLim);
            }
            best = v;
        }
        targetPid = best;
        clamped = true;
    }

    return targetPid;
}

float PositionController::clampTarget(float targetCmd, bool &clamped) const
{
    return legalTarget(targetCmd, clamped);
}

float PositionController::error(float targetCmd, float actualDeg, bool &clamped) const
{
    const float targetPid = legalTarget(targetCmd, clamped);
    // Ошибка уже в системе PID. Нефинитный actual не должен отравить контур.
    const float actual = std::isfinite(actualDeg) ? actualDeg : 0.0f;
    return targetPid - actual;
}

float PositionController::profileError(float finalTargetCmd, float virtualPidDeg,
                                       float actualDeg, bool &clamped) const
{
    // 1) КОНЕЧНАЯ цель команды проходит полную проверку (пределы/зоны/
    //    нефинитный ввод). Флаг clamped — диагностика: цель была ограничена.
    //    setPosition() планирует профиль именно до этого легального значения,
    //    поэтому конец профиля всегда корректен.
    const float legalPid = legalTarget(finalTargetCmd, clamped);

    // 2) Промежуточная виртуальная уставка НЕ клампится. Она идёт от текущего
    //    угла (возможно, вне диапазона оси) к законной цели; кламп её давал
    //    ложную ошибку 90−168.711=−78.711° и мгновенный HoldPos вместо движения.
    float virtualPid = std::isfinite(virtualPidDeg) ? virtualPidDeg : legalPid;

    // 3) Нефинитный фактический угол не должен отравить контур.
    const float actual = std::isfinite(actualDeg) ? actualDeg : 0.0f;
    return virtualPid - actual;
}
