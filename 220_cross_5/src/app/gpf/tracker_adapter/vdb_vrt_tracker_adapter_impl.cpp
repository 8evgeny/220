#include "vdb_vrt_tracker_adapter_impl.hpp"
#include "math.h"
#include <cmath>        // std::isfinite
#include <algorithm>    // std::clamp

//-----------------------------------------------------------------------------------------------------------------
TrackerAdapter::TrackerAdapter(ChannelsPidMultiplexors multiplexor)
{
    // 0.85 → 0.95: меньше инерции фильтра на малых ошибках (при 0.85
    // выход за 2 кадра отставал от входа, что выглядело как «задержка»).
    m_expFiltAlfa.setAlpha(0.95);
    m_expFiltBetta.setAlpha(0.95);
    // Скорость фильтруется слабее угла: сильное сглаживание здесь съело бы
    // весь выигрыш в задержке. Фильтры создаются выключенными (alpha задан,
    // но состояние сбрасывается при первом кадре / stopTracking()).
    m_velFiltX.setAlpha(m_alphaV);
    m_velFiltY.setAlpha(m_alphaV);
    m_slewRateLimitterAlfa = std::make_unique<SlewRateLimiter>(10.0f);
    m_slewRateLimitterBetta = std::make_unique<SlewRateLimiter>(10.0f);
    setNewKoefs(multiplexor);
    // Поток из исходника убран: периодический вызов step() выполняет владелец
    // (GyroPlatformHandler) из таймера Qt в своём потоке.
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::step()
{
    // after loss the first frame already gave GSP a real zero; no stale
    // extrapolation until a live frame calls startTracking() again.
    if (m_lossMuted)
        return;

    // Все три флага выключены — ТОЧНО старый путь (никаких дополнительных
    // вызовов, Clock, экстраполяций и т.п.).
    if (!m_useDtPid && !m_useVelocityFF && !m_useTwoDof)
    {
        legacyStep();
        return;
    }

    // В расширенном режиме шаг привязан к реальному времени (Step_MS /
    // event-driven / кадры): берём время с предыдущего расчёта и передаём
    // его в PID.
    float dtMs = m_dtS * 1000.0f;
    const auto now = std::chrono::steady_clock::now();
    if (m_lastControlTimeValid)
    {
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                            now - m_lastControlTime).count();
        dtMs = std::clamp(static_cast<float>(us) / 1000.0f, 1.0f, 200.0f);
    }
    stepWithPrediction(dtMs);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::legacyStep()
{
    if (!tracking)
        return;

    if (!(m_FOVCur.newVal || m_trackerFrameCur.newValDist || m_trackerFrameCur.newValSize))
        return;

    calcAngles();

    // База — уже интерполированные по FOV коэффициенты, а не сырые basePidK:
    // slowdown не должен отбрасывать gain scheduling.
    const BasePid &pidX = m_interpPidK[int(Axis::x)];
    const BasePid &pidY = m_interpPidK[int(Axis::y)];

    // Коэффициенты программируются перед КАЖДЫМ расчётом в ОБЕИХ ветках.
    // Раньше перезапись шла только в slowdown-ветке: после выключения slowdown
    // (или смены канала без новых данных) regular-ветка работала с масштабом
    // последнего squarekoef — контур терял усиление. В обычном режиме
    // squarekoef == 1, поэтому повторный set_coefs безвреден.
    const float squarekoef = m_enableSlowdownByPrepareScore
                             ? m_trackerPrepareScoreNorm * m_trackerPrepareScoreNorm
                             : 1.0f;
    const float i_coef = squarekoef * squarekoef;

    // ═══ Подавление колебаний вблизи центра ═══
    // При малой ошибке высокий Kp вместе с задержкой привода и ограничением
    // тока даёт раскачку. Плавно снижаем P и добавляем D-демпфирование,
    // когда ошибка < 1° (у каждой оси — по своей ошибке).
    auto nearCenter = [](float e) {
        const float a = std::fabs(e);
        return std::clamp(a / 1.0f, 0.0f, 1.0f);   // 0 у центра, 1 на 1°
    };
    const float nx = nearCenter(m_angErrors.alfa);
    const float ny = nearCenter(m_angErrors.betta);
    const float kpx = pidX.Kp * squarekoef * (0.35f + 0.65f * nx);
    const float kpy = pidY.Kp * squarekoef * (0.35f + 0.65f * ny);
    // Демпфирование НЕ обнуляем на больших ошибках: раньше (1−nx)·0.45
    // давало ноль при |err|≥1°, и диагональный шаг 10–15° шёл с полным Kp
    // и нулевым D (у тангажа базовый Kd=0) — отсюда раскачка.
    // Теперь на nx=1 остаётся 0.5·0.45 = 0.225, у центра — как раньше 0.45.
    const float kdx = (pidX.Kd + (1.0f - 0.5f * nx) * 0.45f) * squarekoef;
    const float kdy = (pidY.Kd + (1.0f - 0.5f * ny) * 0.45f) * squarekoef;

    m_pidAlfa.set_coefs(kpx, pidX.Ki * i_coef, kdx,
                        pidX.outLim * squarekoef, pidX.iLim * i_coef);
    m_pidBetta.set_coefs(kpy, pidY.Ki * i_coef, kdy,
                         pidY.outLim * squarekoef, pidY.iLim * i_coef);

    // Дополнительное масштабирование команды сохраняется только в slowdown.
    const float speedScale = m_enableSlowdownByPrepareScore ? squarekoef : 1.0f;
    // Передаём реальный шаг контура: лимитер задан в °/с, поэтому при
    // Step_MS != 20 мс приращение за такт масштабируется (10 °/с → 0.2°/такт
    // при 20 мс, 0.1°/такт при 10 мс) — см. SlewRateLimiter::limit(target, dtS).
    const float speed_alpha = m_slewRateLimitterAlfa->limit(m_pidAlfa.calc(m_angErrors.alfa), m_dtS) * speedScale;
    const float speed_beta  = m_slewRateLimitterBetta->limit(m_pidBetta.calc(m_angErrors.betta), m_dtS) * speedScale;
    m_FOVCur.newVal = false;
    m_trackerFrameCur.newValDist = false;
    m_trackerFrameCur.newValSize = false;
    send_speed_to_gsp(-speed_beta, -speed_alpha);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::applyExperimentalFlags()
{
    // Сеттеры сбрасывают PID только при ИЗМЕНЕНИИ флага, поэтому вызов на
    // каждом шаге безопасен и не портит накопленный интеграл.
    m_pidAlfa.setUseDt(m_useDtPid);
    m_pidBetta.setUseDt(m_useDtPid);
    m_pidAlfa.setUseTwoDof(m_useTwoDof);
    m_pidBetta.setUseTwoDof(m_useTwoDof);
    m_pidAlfa.setDt(m_dtS);
    m_pidBetta.setDt(m_dtS);
}
//-----------------------------------------------------------------------------------------------------------------
// ═══ Общий эталон H + 2-DOF: конфигурация (default ON, только SETPOS) ═══════
void TrackerAdapter::setUseReferenceModel(bool use)
{
    if (m_useReferenceModel == use)
        return;
    m_useReferenceModel = use;
    // Включение/выключение начинает новый SETPOS-ход: старый инкремент уставки
    // и задержанный эталон не должны «подкормить» новый контур.
    m_refModel.reset();
    m_refFfX = m_refFfZ = 0.0f;
    // Переход между эталоном H и Смит-предиктором не должен переносить u/интеграл.
    m_smith.reset();
    m_lastCmdYaw = m_lastCmdPitch = 0.0f;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setReferenceTau(float tauS)
{
    // τ_H ≤ полосы медленной оси; грубые выбросы/нефинит отбрасываются.
    if (!std::isfinite(tauS))
        return;
    m_refModel.tauH = std::clamp(tauS, 0.02f, 1.0f);
}
//-----------------------------------------------------------------------------------------------------------------
float TrackerAdapter::referenceTau() const
{
    return m_refModel.tauH;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setCrossQuantum(float qDeg)
{
    if (!std::isfinite(qDeg))
        return;
    m_refModel.quantumDeg = std::clamp(qDeg, 0.0f, 1.0f);
}
//-----------------------------------------------------------------------------------------------------------------
float TrackerAdapter::crossQuantum() const
{
    return m_refModel.quantumDeg;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setUseSmithTail(bool use)
{
    if (m_useSmithTail == use)
        return;
    m_useSmithTail = use;
    // Смена режима начинает новый SETPOS-ход: старые u/интеграл модели не
    // должны «подкормить» хвост после переключения.
    m_smith.reset();
    m_lastCmdYaw = m_lastCmdPitch = 0.0f;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::SmithTailState::reset()
{
    velX = velZ = 0.0f;
    integX = integZ = 0.0f;
    corrX = corrZ = 0.0f;
    for (int i = 0; i < kDelayTicks; ++i) {
        ringX[i] = 0.0f;
        ringZ[i] = 0.0f;
    }
    head = 0;
    filled = 0;
    init = false;
}
//-----------------------------------------------------------------------------------------------------------------
// ══ Смит-предиктор хвоста: θ̂(t) − θ(t−L) по известной модели и команде u ════
void TrackerAdapter::SmithTailState::update(float uX, float uZ, float dtS,
                                            float &corrOutX, float &corrOutZ)
{
    corrOutX = corrOutZ = 0.0f;
    const float dt = std::clamp(std::isfinite(dtS) ? dtS : 0.02f, 0.001f, 0.2f);
    if (!std::isfinite(uX)) uX = 0.0f;
    if (!std::isfinite(uZ)) uZ = 0.0f;
    if (!init) {
        reset();
        init = true;
    }

    // v = G(0)·u с first-order лагом τ (forward Euler, без резонанса).
    const float a = dt / (kTauS + dt);
    velX += a * (kG0 * uX - velX);
    velZ += a * (kG0 * uZ - velZ);
    // Интеграл скорости = приращение угла платформы за такт.
    integX += velX * dt;
    integZ += velZ * dt;
    if (!std::isfinite(integX)) integX = 0.0f;
    if (!std::isfinite(integZ)) integZ = 0.0f;

    // Кольцевой буфер глубиной 5 тактов: raw = θ(t) − θ(t−L).
    ringX[head] = integX;
    ringZ[head] = integZ;
    head = (head + 1) % kDelayTicks;
    if (filled < kDelayTicks)
        ++filled;
    const int oldest = (head - filled + kDelayTicks) % kDelayTicks;
    float rawX = integX - ringX[oldest];
    float rawZ = integZ - ringZ[oldest];
    if (!std::isfinite(rawX)) rawX = 0.0f;
    if (!std::isfinite(rawZ)) rawZ = 0.0f;

    // Срез высоких частот: поправка не усиливает квант телеметрии/резонанс.
    const float ac = dt / (kCorrTauS + dt);
    corrX += ac * (rawX - corrX);
    corrZ += ac * (rawZ - corrZ);
    if (!std::isfinite(corrX)) corrX = 0.0f;
    if (!std::isfinite(corrZ)) corrZ = 0.0f;
    corrX = std::clamp(corrX * kCorrGain, -kCorrLimDeg, kCorrLimDeg);
    corrZ = std::clamp(corrZ * kCorrGain, -kCorrLimDeg, kCorrLimDeg);
    corrOutX = corrX;
    corrOutZ = corrZ;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::RefModelState::reset()
{
    rawX = rawZ = filtX = filtZ = 0.0f;
    midX = midZ = 0.0f;
    prevFiltX = prevFiltZ = 0.0f;
    filtVX = filtVZ = 0.0f;
    crossX = crossZ = 0.0f;
    for (int i = 0; i < kDelayTicks; ++i) {
        delayX[i] = 0.0f;
        delayZ[i] = 0.0f;
    }
    head = 0;
    filled = 0;
    init = false;
}
//-----------------------------------------------------------------------------------------------------------------
// ══ 2-DOF: сглаживание уставки эталоном H + задержанное сравнение с фактом ═══
//   u_i = G_i⁻¹(s)·y_ref,i + C_i·(y_ref,i(t−τ_i) − y_i,meas)
//
// Кросс-поправка вводится В ЭТАЛОН (не в ошибку, не дифференцируется):
//   e_n = n̂ᵀ(y_meas − y_ref(t−τ)),  c = −(k_i/s)·e_n,  y_ref += n·c.
// Знак/коэффициент k_i задаёт вызывающий код; адаптер отвечает за мёртвую
// зону кванта |e_n|<q (заморозка интегратора), anti-windup по выходу c и
// защиту от нефинита. Гейты безопасности при нечисловых входах — ниже.
TrackerAdapter::anglesErrors TrackerAdapter::RefModelState::update(
    float errX, float errZ, float feedX, float feedZ,
    float ccX, float ccZ, float crossRefX, float crossRefZ,
    float dtS, float &ffX, float &ffZ, bool useSmoothRef2,
    float ffOffsetScale)
{
    ffX = ffZ = 0.0f;
    const float dt = std::clamp(std::isfinite(dtS) ? dtS : 0.02f, 0.001f, 0.2f);
    const float eX = std::isfinite(errX) ? errX : 0.0f;
    const float eZ = std::isfinite(errZ) ? errZ : 0.0f;
    const float fX = std::isfinite(feedX) ? feedX : 0.0f;
    const float fZ = std::isfinite(feedZ) ? feedZ : 0.0f;
    if (!init) {
        reset();
        init = true;
    }

    // Инкрементальная уставка: ∫ dy_ref/dt · dt. Абсолютную уставку адаптер
    // не видит, но в разности с задержанным эталоном константа сокращается.
    rawX += fX * dt;
    rawZ += fZ * dt;
    if (!std::isfinite(rawX)) rawX = 0.0f;
    if (!std::isfinite(rawZ)) rawZ = 0.0f;

    // Эталон 2-го порядка (два каскада 1-го порядка, ζ≈1): убирает излом
    // ускорения на стыке «круиз → торможение», из-за которого FF бился в slew.
    // τ_H защищён сеттером, но перестраховка.
    const float tau = std::clamp(std::isfinite(tauH) ? tauH : kTauHDefault, 0.01f, 1.0f);
    const float a = dt / (tau + dt);
    if (useSmoothRef2) {
        // Второй каскад вдвое быстрее: суммарная полоса остаётся близкой к
        // исходному эталону 1-го порядка с τ, но ускорение уже непрерывно.
        const float a2 = dt / (0.5f * tau + dt);
        midX += a * (rawX - midX);
        midZ += a * (rawZ - midZ);
        filtX += a2 * (midX - filtX);
        filtZ += a2 * (midZ - filtZ);
        if (!std::isfinite(midX))  midX  = rawX;
        if (!std::isfinite(midZ))  midZ  = rawZ;
        if (!std::isfinite(filtX)) filtX = midX;
        if (!std::isfinite(filtZ)) filtZ = midZ;
        // Скорость эталона — из того же сглаженного эталона, что и уставка.
        const float vx = (filtX - prevFiltX) / dt;
        const float vz = (filtZ - prevFiltZ) / dt;
        filtVX = std::isfinite(vx) ? vx : 0.0f;
        filtVZ = std::isfinite(vz) ? vz : 0.0f;
    } else {
        // Прежний эталон 1-го порядка (по умолчанию): байт-в-байт старый путь.
        filtX += a * (rawX - filtX);
        filtZ += a * (rawZ - filtZ);
        if (!std::isfinite(filtX)) filtX = rawX;
        if (!std::isfinite(filtZ)) filtZ = rawZ;
        filtVX = fX;
        filtVZ = fZ;
    }
    prevFiltX = filtX;
    prevFiltZ = filtZ;

    // ══ e_n = n̂ᵀ(y_meas − y_ref(t−τ)): n̂ ⟂ направлению движения уставки.
    // При неподвижной уставке направление не определено ⇒ e_n = 0 ⇒ мёртвая
    // зона замораживает fallback-интегратор (анти-windup по кванту).
    float nx = 0.0f, nz = 0.0f;
    const float fn = std::sqrt(fX * fX + fZ * fZ);
    if (fn > 1e-3f) {
        nx = -fZ / fn;
        nz =  fX / fn;
    }
    const float en = eX * nx + eZ * nz;
    const bool  frozen = !std::isfinite(en) || std::fabs(en) < quantumDeg;
    auto integrate = [&](float c, float ccVel) {
        if (!std::isfinite(ccVel)) ccVel = 0.0f;
        if (!std::isfinite(c)) c = 0.0f;
        if (frozen)
            return c;                       // |e_n| < q — интегратор заморожен
        c += ccVel * dt;                    // c = −(k_i/s)·e_n (знак от вызывающего кода)
        return std::clamp(c, -kCrossLimDeg, kCrossLimDeg); // anti-windup на выходе
    };

    // Новый путь: crossRef уже проинтегрирован вызывающим кодом — только
    // анти-windup и защита от нефинита; НЕ дифференцируем, НЕ в ошибку.
    // Fallback: старые ccYaw/ccPitch (°/с) интегрируются в эталон здесь.
    const bool refFinite = std::isfinite(crossRefX) && std::isfinite(crossRefZ);
    const bool refNonZero = (crossRefX != 0.0f || crossRefZ != 0.0f);
    if (refNonZero && refFinite) {
        crossX = std::clamp(crossRefX, -kCrossLimDeg, kCrossLimDeg);
        crossZ = std::clamp(crossRefZ, -kCrossLimDeg, kCrossLimDeg);
    } else if (refNonZero) {
        // Один канал нефинит — обнуляем оба, чтобы не уйти в упоры.
        crossX = crossZ = 0.0f;
    } else {
        crossX = integrate(crossX, ccX);
        crossZ = integrate(crossZ, ccZ);
    }

    // Буфер эталона глубиной 5 тактов (100 мс при Step_MS=20): в контур идёт
    // ЗАДЕРЖАННЫЙ эталон для сравнения с фактом, а не абсолютная уставка.
    const float effX = filtX + crossX;
    const float effZ = filtZ + crossZ;
    delayX[head] = effX;
    delayZ[head] = effZ;
    head = (head + 1) % kDelayTicks;
    if (filled < kDelayTicks)
        ++filled;
    const int oldest = (head - filled + kDelayTicks) % kDelayTicks;
    const float backX = delayX[oldest];
    const float backZ = delayZ[oldest];

    anglesErrors e;
    // err = y_meas − y_ref_raw; прибавляем y_ref_raw − y_ref(t−τ) ⇒
    // e = y_meas − y_ref(t−τ), как в 2-DOF. backX — уже H-сглаженный эталон
    // с кросс-поправкой, поэтому rawX−backX содержит и структуру H, и τ.
    e.alfa  = eX + (rawX - backX);
    e.betta = eZ + (rawZ - backZ);
    if (!std::isfinite(e.alfa))  e.alfa  = eX;
    if (!std::isfinite(e.betta)) e.betta = eZ;

    // 2-DOF FF: cmd_ff = (dy_ref/dt·τ_plant + y_ref_offset)/G(0).
    // dy_ref/dt даёт аналитическая уставка; τ_plant превращает смещение
    // y_ref_offset (кросс-поправка + задержанная H-составляющая) в скорость.
    // G(0) = kPlantVelocityGain = 2 уже измерен из STATUS.
    // По разбору Gemini: при 100 % тормозном упрежении профиль уже учитывает
    // инерционность объекта, поэтому форсирующий член (raw−H) в FF дублирует
    // её и протаскивает ось за цель. В SETTLE он плавно сходит в ноль.
    const float offScale = std::clamp(ffOffsetScale, 0.0f, 1.0f);
    const float offX = crossX + (rawX - filtX) * offScale;
    const float offZ = crossZ + (rawZ - filtZ) * offScale;
    // Скорость берём из гладкого эталона 2-го порядка (не из сырого feed),
    // иначе разрыв ускорения профиля снова упирается в slew.
    ffX = (filtVX + offX / kTauPlant) / kPlantVelocityGain;
    ffZ = (filtVZ + offZ / kTauPlant) / kPlantVelocityGain;
    if (!std::isfinite(ffX)) ffX = 0.0f;
    if (!std::isfinite(ffZ)) ffZ = 0.0f;
    ffX = std::clamp(ffX, -100.0f, 100.0f);
    ffZ = std::clamp(ffZ, -100.0f, 100.0f);
    return e;
}
//-----------------------------------------------------------------------------------------------------------------
// ══ Кросс-связь (Koren): notch 12.5 Гц на УРОВНЕ СКОРОСТИ ═══════════════════
// k·(1 − 2cos(ω0·dt)·z⁻¹ + z⁻²) / (1 − 2r·cos(ω0·dt)·z⁻¹ + r²·z⁻²),
// ω0 = 2π·12.5, r = exp(−0.7·ω0·dt). Нуль на резонансе закреплённой оптики;
// DC-усиление = 1 (медленная поправка e_c проходит без искажений).
void TrackerAdapter::CcNotch::reset()
{
    x1 = x2 = y1 = y2 = 0.0f;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::CcNotch::design(float dtS)
{
    const double omega = 2.0 * 3.14159265358979323846 * 12.5;  // 78.54 рад/с
    const double zeta  = 0.7;
    const double t     = std::clamp(static_cast<double>(dtS), 0.001, 0.2);
    const double cw    = std::cos(omega * t);
    const double r     = std::exp(-zeta * omega * t);
    const double a1d   = -2.0 * r * cw;
    const double a2d   = r * r;
    // Нормировка: H(z=1) = 1, чтобы статическая поправка не теряла усиление.
    const double k = (1.0 + a1d + a2d) / std::max(2.0 - 2.0 * cw, 1e-9);
    b0 = static_cast<float>(k);
    b1 = static_cast<float>(-2.0 * cw * k);
    b2 = b0;
    a1 = static_cast<float>(a1d);
    a2 = static_cast<float>(a2d);
    dt = static_cast<float>(t);
}
//-----------------------------------------------------------------------------------------------------------------
float TrackerAdapter::CcNotch::update(float x, float dtS)
{
    if (!std::isfinite(x)) x = 0.0f;
    if (!std::isfinite(dtS) || dtS < 0.001f)
        dtS = (dt > 0.0f) ? dt : 0.02f;
    if (dt <= 0.0f || std::fabs(dtS - dt) > 1e-4f)
        design(dtS);
    const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x;
    y2 = y1; y1 = y;
    if (!std::isfinite(y)) {
        reset();
        return 0.0f;
    }
    // Защита от нефинита/разбегания: поправка не должна «пробить»
    // slew-лимитер и hardware-предел даже при некорректном C от вызывающего кода.
    return std::clamp(y, -100.0f, 100.0f);
}
//-----------------------------------------------------------------------------------------------------------------
TrackerAdapter::anglesErrors TrackerAdapter::rawAngles() const
{
    // Источник оценки скорости — СЫРОЙ dist*FOV (как в ALGORITHM.md §TOP-2):
    // выход alpha=0.85 фильтра здесь дал бы двойное запаздывание.
    anglesErrors r;
    r.alfa  = m_trackerFrameCur.distX * m_FOVCur.x;
    r.betta = m_trackerFrameCur.distY * m_FOVCur.y;
    if (!std::isfinite(r.alfa))  r.alfa  = m_velX.err;
    if (!std::isfinite(r.betta)) r.betta = m_velY.err;
    return r;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::updateVelocity(const anglesErrors &raw, float dtS)
{
    const float dt = std::clamp(std::isfinite(dtS) ? dtS : m_dtS, 0.001f, 0.2f);
    if (!m_velX.init || !m_velY.init)
    {
        m_velX.err = raw.alfa;
        m_velY.err = raw.betta;
        m_velX.v = 0.0f;
        m_velY.v = 0.0f;
        m_velX.init = true;
        m_velY.init = true;
        m_velFiltX.reset();
        m_velFiltY.reset();
        m_tSinceMeasS = 0.0f;
        return;
    }

    // Время между свежими кадрами: в event-driven режиме его даёт таймер
    // вызова, в обычном — оно копится в m_tSinceMeasS пустыми тиками step().
    const float dtVel = std::max((m_tSinceMeasS > 0.001f) ? m_tSinceMeasS : dt, 0.001f);
    const float vRawX = std::clamp((raw.alfa  - m_velX.err) / dtVel, -100.0f, 100.0f);
    const float vRawY = std::clamp((raw.betta - m_velY.err) / dtVel, -100.0f, 100.0f);
    m_velX.v = m_velFiltX.update(vRawX);
    m_velY.v = m_velFiltY.update(vRawY);
    m_velX.err = raw.alfa;
    m_velY.err = raw.betta;
    m_tSinceMeasS = 0.0f;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::sendControl(const anglesErrors &err, float dtS,
                                 const ErrorStepGains *gains,
                                 const anglesErrors *diagErr,
                                 const anglesErrors *observerErr)
{
    // Config SetPos.Use_Legacy_PID=TRUE: SETPOS обходит новый маршрут
    // (эталон/2-DOF/FF G(0)=2/Смит/conditional integration/демпфирование/
    // кросс-поправку) и идёт через обычный трёхкомпонентный P+I+D из HEAD.
    // Новый код остаётся на месте и возвращается сбросом флага.
    if (m_useLegacyPid && gains != nullptr) {
        sendControlLegacy(err, dtS, gains);
        return;
    }
    applyExperimentalFlags();
    // Новые указатели по умолчанию nullptr → все старые вызовы байт-в-байт.
    const bool refModelActive = m_refModelActive;
    const anglesErrors &obs = observerErr ? *observerErr : err;

    // База — уже интерполированные по FOV коэффициенты, а не сырые basePidK.
    const BasePid &pidX = m_interpPidK[int(Axis::x)];
    const BasePid &pidY = m_interpPidK[int(Axis::y)];

    // SETPOS: базовые P/D приходят ЯВНО из результата AUTOTUNE. Раньше шаг
    // брал Kp/Kd из m_interpPidK (конфиг TV + интерполяция по FOV), поэтому
    // найденная пара 2/6 в SETPOS не участвовала: вертикаль оставалась с
    // конфижным Kd=0 и OutLim=20 и раскачивалась на больших ходах.
    // Ki/iLim/outLim НЕ трогаем — они по-прежнему из конфига; меняем только
    // базовые Kp/Kd. Кадровый трекинг/автотюнер передают nullptr и работают
    // байт-в-байт прежним путём. Нечисловые значения → fallback на конфиг.
    const bool useGains = (gains != nullptr) && gains->valid;
    auto gainOrConfig = [useGains](float tuned, float config) {
        return (useGains && std::isfinite(tuned)) ? tuned : config;
    };
    const float baseKpX = gainOrConfig(gains ? gains->kpX : 0.0f, pidX.Kp);
    const float baseKdX = gainOrConfig(gains ? gains->kdX : 0.0f, pidX.Kd);
    const float baseKpY = gainOrConfig(gains ? gains->kpY : 0.0f, pidY.Kp);
    const float baseKdY = gainOrConfig(gains ? gains->kdY : 0.0f, pidY.Kd);

    // Обычный SETPOS и кадровый трекинг: slowdown работает КАК ПРЕЖДЕ.
    // Исключение — только служебный HOME_ZERO/Return-to-zero, который хендлер
    // помечает setFastZeroReturn(true). Там трекер снят, score из старого
    // кадра ≈0.07 давал squarekoef≈0.005 и гасил всю команду (≈0.1 °/с при
    // Kp=20/err=13.86°), хотя конфиг уже содержал быстрые усилия.
    const bool virtualStep = m_setposVirtual || (gains != nullptr);
    const bool fastReturn = m_fastZeroReturn && virtualStep;
    const bool allowSlowdown = m_enableSlowdownByPrepareScore && !fastReturn;
    const float squarekoef = allowSlowdown
                             ? m_trackerPrepareScoreNorm * m_trackerPrepareScoreNorm
                             : 1.0f;
    const float i_coef = squarekoef * squarekoef;
    const float nx2 = std::clamp(std::fabs(err.alfa) / 1.0f, 0.0f, 1.0f);
    const float ny2 = std::clamp(std::fabs(err.betta) / 1.0f, 0.0f, 1.0f);
    // nearCenter («0.35 + 0.65·|err|») был введён как защита от раскачки
    // ИНТЕГРАЛОМ у центра. Когда Ki=0 (типичная конфигурация платы и все
    // кандидаты автотюнера), интегрировать нечего, а масштаб 0.35…1 только
    // растягивает хвост в полосе сходимости: остаток висит на границе 0.4°.
    // Поэтому в контуре с ЯВНЫМИ усилениями автотюнера (useGains) при Ki=0
    // Kp НЕ уменьшаем. Кадровый трекинг (legacyStep), старые вызовы без
    // gains и контуры с Ki>0 остаются байт-в-байт прежними.
    const bool  noIntegralX = useGains && !(pidX.Ki * i_coef > 0.0f);
    const bool  noIntegralY = useGains && !(pidY.Ki * i_coef > 0.0f);
    const float kpScaleX = noIntegralX ? 1.0f : (0.35f + 0.65f * nx2);
    const float kpScaleY = noIntegralY ? 1.0f : (0.35f + 0.65f * ny2);

    // ═══ SETPOS: conditional integration с ФАЗОВОЙ ПРИВЯЗКОЙ ═══════════════
    // Интеграл НЕ накапливается в быстрой фазе (активен профильный FF) и
    // пока ошибка вне полосы сходимости; проход по Ki открывается ТОЛЬКО
    // в хвосте (|err| ≤ band, FF снят). Усиления Kp/Kd, outLim, iLim, порог
    // полосы и диагностическая ошибка НЕ меняются — режется лишь проход Ki.
    // Кадровый трекинг/автотюнер приходят с gains=nullptr → старый путь.
    const bool setposPhase = (gains != nullptr);
    const float integralBand = setposPhase ? std::fabs(gains->integralBandDeg) : 0.0f;
    const bool feedActiveX = (m_profileFeedYaw   != 0.0f);
    const bool feedActiveZ = (m_profileFeedPitch != 0.0f);
    const bool freezeIntX = setposPhase && (feedActiveX ||
                              (integralBand > 0.0f && std::fabs(obs.alfa)  > integralBand));
    const bool freezeIntZ = setposPhase && (feedActiveZ ||
                              (integralBand > 0.0f && std::fabs(obs.betta) > integralBand));
    // Ранжир по расстоянию до центра (только кадровый трекинг): у центра
    // полные Kp/Ki/ILim, на большом шаге Ki и ILim подавлены, Kp снижен.
    float schedKpX = baseKpX, schedKpY = baseKpY;
    float schedKiX = pidX.Ki,  schedKiY = pidY.Ki;
    float schedILimX = pidX.iLim, schedILimY = pidY.iLim;
    if (m_useGainSched && gains == nullptr) {
        auto nearAlpha = [](float eDeg) {
            constexpr float eNear = 1.5f, eFar = 5.0f;
            return std::clamp((eFar - std::fabs(eDeg)) / (eFar - eNear), 0.0f, 1.0f);
        };
        const float ax = nearAlpha(err.alfa);
        const float az = nearAlpha(err.betta);
        schedKpX *= 0.60f + 0.40f * ax;   schedKiX *= ax;   schedILimX *= ax;
        schedKpY *= 0.60f + 0.40f * az;   schedKiY *= az;   schedILimY *= az;
    }
    m_pidAlfa.set_coefs(schedKpX * squarekoef * kpScaleX,
                        (freezeIntX ? 0.0f : schedKiX) * i_coef,
                        (baseKdX + (1.0f - 0.5f * nx2) * 0.45f) * squarekoef,
                        pidX.outLim * squarekoef,
                        schedILimX * i_coef);
    m_pidBetta.set_coefs(schedKpY * squarekoef * kpScaleY,
                         (freezeIntZ ? 0.0f : schedKiY) * i_coef,
                         (baseKdY + (1.0f - 0.5f * ny2) * 0.45f) * squarekoef,
                         pidY.outLim * squarekoef,
                         schedILimY * i_coef);

    // Старая заморозка «внутри полосы» заменена фазовой: проход Ki открыт
    // только в хвосте. Поэтому для SETPOS снимаем старый deadband (иначе
    // интеграл в хвосте всё равно гасился бы прежним механизмом). Для всех
    // вызовов без gains deadband остаётся 0 — байт-в-байт прежний путь.
    m_pidAlfa.setIntegralDeadband(0.0f);
    m_pidBetta.setIntegralDeadband(0.0f);

    // Байт-в-байт старое поведение: scale = squarekoef при включённом
    // slowdown. Только HOME_ZERO принудительно имеет scale = 1.
    const float speedScale = m_enableSlowdownByPrepareScore
                             ? (fastReturn ? 1.0f : squarekoef)
                             : 1.0f;

    // ═══ Демпфирование по скорости факта — ТОЛЬКО SETPOS-шаг ════════════════
    // Кадровый трекинг и автотюнер приходят без уставки профиля и без явных
    // Kp/Kd (gains == nullptr) — их путь остаётся байт-в-байт прежним.
    // SETPOS получает ошибку (факт − виртуальная цель) и аналитическую
    // скорость цели; из них восстанавливается скорость самого ГСП:
    //     v_факта = (err − err_prev)/dt + v_уставки.
    // В legacy-формуле D = (err−prev)*Kd при Kd=0 (и даже при конфижном
    // Kd=0.225) даёт в единицах °/с вклад Kd*dt*dv/dt ≈ 0.0045·v —
    // практический нуль. Ниже D-член переведён в °/с и работает ПО ИЗМЕРЕНИЮ:
    //     Td = 0.75·dt + m_tLead,  Kv = Kp·Td
    // m_tLead — уже существующее время опережения адаптера (0.04 с по
    // умолчанию), НОВЫХ «ручных» усилений не вводится. 0.75·dt — прежний
    // unit-gain член; добавление m_tLead даёт физическое демпфирование
    // скорости факта и убирает перелёт/реверсы виртуальной уставки.
    // Знак: u = Kp·(факт−цель) + Kv·v_факта;
    // после инверсии send_speed_to_gsp() это cmd = Kp·(цель−факт) − Kv·v_факта.
    // Режим — часть результата автотюнера (AutotuneResult::useVelocityDamping),
    // поэтому AUTOTUNE и SETPOS оценивают ОДИН И ТОТ ЖЕ контур.
    // Выключение флага возвращает прежний Kv = 0.75·Kp·dt байт-в-байт.
    // FF уставки берём с задержкой одного такта: ошибка от STATUS на шаге
    // уже на один такт старше команды, и синхронный (не задержанный) FF
    // подталкивает ось вперёд и создаёт +4…6° перелёта перед done().
    const bool setposStep = m_setposVirtual || gains != nullptr;
    float rateX = 0.0f, rateZ = 0.0f;
    if (setposStep) {
        // Оценщик скорости использует ИСХОДНУЮ ошибку вызова (obs), чтобы
        // добавка эталона H/задержки не была продифференцирована в Kv. При
        // observerErr==nullptr это тот же err → байт-в-байт прежний путь.
        rateX = (obs.alfa  - m_prevSetposErrX) / dtS + m_profileFeedYaw;
        rateZ = (obs.betta - m_prevSetposErrZ) / dtS + m_profileFeedPitch;
        m_prevSetposErrX = obs.alfa;
        m_prevSetposErrZ = obs.betta;
    }

    float uAlpha = m_pidAlfa.calc(err.alfa, dtS);
    float uBetta = m_pidBetta.calc(err.betta, dtS);
    if (setposStep) {
        // Опция из AutotuneResult. Передаётся в SETPOS и в AUTOTUNE-шаге
        // (оба шагают с явными gains). Вызовы без gains — прежний Kv=0.75·Kp·dt.
        const bool damping = useGains && gains->useVelocityDamping;
        const float td = 0.75f * dtS + (damping ? m_tLead : 0.0f);
        const float kvX = td * std::fabs(baseKpX);
        const float kvZ = td * std::fabs(baseKpY);
        uAlpha += kvX * rateX;
        uBetta += kvZ * rateZ;

        // ═══ Структурное демпфирование ВЕРТИКАЛИ (Axis::y → pidBetta) ═══════
        // На вертикали закреплены камеры: большая инерция, низкие скорости
        // и ПОЛНОЕ отсутствие механического демпфера (ζ≈0.02 по модели).
        // Существующий Kv = 0.75·Kp·dt (без autotune) слишком мал, а сырая
        // разность ошибок усиливает квант STATUS (0.00067…0.0014°) и 100-мс
        // задержку. Берём ТОТ ЖЕ факт-скорость, но сглаженный адаптивным ФНЧ;
        // отдельный целевой Kv задаётся для каждой оси (только у тангажа >0).
        // v̂ = v̂ + α·(v_факта − v̂), α = dt/(dt+τv);
        // τv у центра больше (подавляем шум кванта), на ходе — меньше
        // (скорость нужна без дополнительного запаздывания).
        const float nearPitch = std::clamp(1.0f - std::fabs(err.betta), 0.0f, 1.0f);
        const float nearYaw   = std::clamp(1.0f - std::fabs(err.alfa),  0.0f, 1.0f);
        const float tauPitch  = m_tLead * (1.5f + nearPitch);
        const float tauYaw    = m_tLead * (1.5f + nearYaw);
        const float aPitch    = dtS / (dtS + tauPitch);
        const float aYaw      = dtS / (dtS + tauYaw);
        m_dampVelPitch += aPitch * (rateZ - m_dampVelPitch);
        m_dampVelYaw   += aYaw   * (rateX - m_dampVelYaw);
        // Производная err = v_факта − v_уставки; прибавление v_уставки
        // убирает её вклад, поэтому m_dampVel — скорость САМОЙ платформы.
        // Команда после инверсии в send_speed_to_gsp() получит
        // −Kp·Td·v̂, т.е. классическое демпфирование по измерению.
        // Суммарное время демпфирования НЕ превышает целевое: если автотюнер
        // уже включил lead (0.04 с), добавляем только недостаток до цели.
        // Явный Autotune.UseVelocityDamping=false отключает ВСЁ дополнительное
        // демпфирование (включая структурное); контур без явной пары AUTOTUNE
        // (gains==nullptr, конфигные Kp/Kd) получает его по умолчанию.
        const bool dampingDisabled = useGains && !gains->useVelocityDamping;
        const float targetYaw   = dampingDisabled ? td : m_targetTdYaw;
        const float targetPitch = dampingDisabled ? td : m_targetTdPitch;
        const float extraYaw   = std::max(0.0f, targetYaw   - td);
        const float extraPitch = std::max(0.0f, targetPitch - td);
        uAlpha += std::fabs(baseKpX) * extraYaw   * m_dampVelYaw;
        uBetta += std::fabs(baseKpY) * extraPitch * m_dampVelPitch;
    }

    // Снимаем флаг сразу после расчёта: следующий кадр/автотюнер не должен
    // унаследовать SETPOS-полосу (усиления и Ki при этом не трогаем).
    m_pidAlfa.setIntegralDeadband(0.0f);
    m_pidBetta.setIntegralDeadband(0.0f);

    // Lead-feedforward добавляется ДО slew limiter и ДО инверсии знака:
    // u = Kp*e + Kff*v̂*Tlead. При выключенном флаге добавки нет.
    // FF включаем только при заметной ошибке: вблизи центра оценка скорости
    // шумит из-за пиксельного квантования рамки, и FF раскачивает контур.
    // FF ТОЛЬКО по той оси, где ошибка заметна. Общий gate (сумма осей)
    // включал FF и для уже с-centрированной оси, когда другая ещё ведёт цель:
    // шум оценки скорости давал скачок команды при err≈0 (автоколебания).
    // FF gate РАЗДЕЛЬНО по осям. Тангаж чувствительнее (упоры, Kd=0 в
    // конфиге), поэтому порог выше — иначе FF подхватывает шум оценки
    // скорости при err≈1° и раскачивает ось.
    // МЯГКИЙ gate вместо жёсткого порога. Жёсткий (bool) вызывает
    // самовозбуждение: при переходе ошибки через порог FF добавляется/
    // убирается рывком (±десятки °/с). Плавный множитель 0→1 убирает
    // разрыв и сохраняет FF на больших ошибках.
    const float ffSoftYaw   = 0.5f;   // ° — начало плавного ввода FF
    const float ffFullYaw   = 3.0f;   // ° — FF на полную
    const float ffSoftPitch = 1.0f;
    const float ffFullPitch = 4.0f;
    auto ffWeight = [](float e, float soft, float full) {
        const float a = std::fabs(e);
        const float u = std::clamp((a - soft) / std::max(0.01f, full - soft),
                                   0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);   // smoothstep
    };
    if (m_useVelocityFF && m_velX.init)
        uAlpha += m_kff * m_velX.v * m_tLead * ffWeight(err.alfa, ffSoftYaw, ffFullYaw);
    if (m_useVelocityFF && m_velY.init)
        uBetta += m_kff * m_velY.v * m_tLead * ffWeight(err.betta, ffSoftPitch, ffFullPitch);

    // ═══ Кросс-связь (Koren): поправка ВВОДИТСЯ НА УРОВНЕ СКОРОСТИ ══════════
    // После PID, D-демпфирования по измерению и FF, но ДО slew-лимитера.
    // Вызывающий код передаёт УЖЕ C·e_c (°/с) — знак/коэффициент (C ≤ 0.2·k_n)
    // и обнуление в HoldPos — его ответственность. Здесь только notch 12.5 Гц
    // и защита от нефинита. Поправку НЕЛЬЗЯ подмешать в err: оценщик скорости
    // vz = Δerr/dt + v_ref продифференцировал бы её и ударил по Kv → спираль.
    // При cc==0 (кадровый трекинг, автотюнер, обычный SETPOS, HoldPos) блок
    // не выполняется ни одним тактом: поведение байт-в-байт прежнее.
    if (setposStep && (m_ccX != 0.0f || m_ccZ != 0.0f)) {
        uAlpha += m_notchX.update(m_ccX, dtS);
        uBetta += m_notchZ.update(m_ccZ, dtS);
    }

    // Ограничение в °/с умножается на ФАКТИЧЕСКИЙ dt шага: команда не зависёт
    // от частоты вызова (старый лимитер был «макс. дельта за кадр»).
    // БАМПЛЕСС-ПЕРЕХОД «виртуальная уставка → HoldPos» (только при SETPOS).
    // ОБЫЧНЫЙ SETPOS: прежняя схема байт-в-байт (reset лимитера + обнуление
    // ФНЧ на кадре с нулевым vp/vy) — на ней построен fitted-plant контур и
    // integration large_move.
    // HOME_ZERO (fastReturn): там же схема «залипала» — при мигании vp команда
    // тангажа падала до slew·dt (0.1 °/с при 10 мс, Slew_Limit=10) независимо
    // от Kp/outLim. Для служебного возврата FF снимаем только через уже
    // существующий ФНЧ (α=0.35), лимитер продолжает двигаться к u.
    const bool feedYaw   = (m_profileFeedYaw   != 0.0f);
    const bool feedPitch = (m_profileFeedPitch != 0.0f);
    if (m_feedActiveYaw && !feedYaw) {
        if (fastReturn) {
            if (std::fabs(m_ffFilteredX) <= 1e-3f)
                m_prevSetposErrX = err.alfa;
        } else {
            m_slewRateLimitterAlfa->reset();
            m_prevSetposErrX = err.alfa;
            m_ffFilteredX = 0.0f;
        }
    }
    if (m_feedActivePitch && !feedPitch) {
        if (fastReturn) {
            if (std::fabs(m_ffFilteredZ) <= 1e-3f)
                m_prevSetposErrZ = err.betta;
        } else {
            m_slewRateLimitterBetta->reset();
            m_prevSetposErrZ = err.betta;
            m_ffFilteredZ = 0.0f;
        }
    }
    m_feedActiveYaw = feedYaw; m_feedActivePitch = feedPitch;
    if (m_useFastBrake && gains == nullptr) {
        // При подходе к центру запрос ПИД становится меньше уже выданной
        // скорости — сбрасываем память лимитера сразу, без медленной рампы.
        auto fastDrop = [](auto &lim, float target) {
            const float last = lim.value();
            if (last == 0.0f)
                return;
            if (target * last < 0.0f) {
                // Смена знака — тоже торможение: быстро в ноль, и только
                // затем медленный разгон в противоположную сторону.
                lim.reset(0.0f);
            } else if (std::fabs(target) < std::fabs(last)) {
                lim.reset(target);
            }
        };
        fastDrop(*m_slewRateLimitterAlfa, uAlpha);
        fastDrop(*m_slewRateLimitterBetta, uBetta);
    }
    float speed_alpha = m_slewRateLimitterAlfa->limit(uAlpha, dtS) * speedScale;
    float speed_beta  = m_slewRateLimitterBetta->limit(uBetta, dtS) * speedScale;

    // SETPOS: feedforward по аналитической скорости виртуальной уставки.
    // Ставится ПОСЛЕ slew: лимитер ограничивает скорость изменения
    // корректирующей (error-driven) команды, а сама уставка уже ограничена
    // джерком/ускорением S-профиля. Если бы FF шёл ДО лимитера, его
    // «съедала» бы команда ПИД, упирающаяся в outLim, и ось отставала бы
    // на 16–19° на больших ходах, а затем перелетала.
    // Знак минус: send_speed_to_gsp() инвертирует команду, а входная ошибка
    // подаётся в адаптер тоже с инверсией (motor-angle → оптическая конвенция).
    if (m_profileFeedYaw != 0.0f || m_profileFeedPitch != 0.0f ||
        m_ffFilteredX != 0.0f || m_ffFilteredZ != 0.0f ||
        (refModelActive && (m_refFfX != 0.0f || m_refFfZ != 0.0f))) {
        const float limA = std::fabs(pidX.outLim) * speedScale;
        const float limB = std::fabs(pidY.outLim) * speedScale;
        // FF с задержкой ~1.5 такта (возраст кадра STATUS + slew-задержка):
        // α = 0.35 ⇒ τ = dt·(1−α)/α ≈ 0.037 с, сглаживает ступени S-профиля.
        if (setposStep) {
            const float alpha = 0.35f;
            // DC-масштаб скорости ГСП ИЗМЕРЕН из STATUS: v_факта ≈ 2·cmd.
            // Обычный путь: command-FF = v_уставки / G(0) (сырая уставка
            // m_profileFeed* остаётся эталоном скорости для наблюдателя).
            // 2-DOF путь: m_refFf* уже содержит (dy_ref/dt·τ_plant +
            // y_ref_offset)/G(0), посчитанное эталоном H. Оба варианта
            // проходят один и тот же ФНЧ и bumpless-сброс.
            const float ffX = refModelActive ? m_refFfX
                                             : m_profileFeedYaw   / kPlantVelocityGain;
            const float ffZ = refModelActive ? m_refFfZ
                                             : m_profileFeedPitch / kPlantVelocityGain;
            m_ffFilteredX += alpha * (ffX - m_ffFilteredX);
            m_ffFilteredZ += alpha * (ffZ - m_ffFilteredZ);
        }
        speed_alpha = std::clamp(speed_alpha - m_ffFilteredX * speedScale, -limA, limA);
        speed_beta  = std::clamp(speed_beta  - m_ffFilteredZ * speedScale, -limB, limB);
    }

    // ═══ SETPOS: гашение command oscillation БЕЗ повышения порогов ═══════════
    // Интеграл теперь замораживается ФАЗОВО (за пределами полосы и при FF,
    // см. set_coefs выше), а не старым deadband внутри полосы. Здесь ТОЙ ЖЕ
    // полосой запирается РЕВЕРС команды: пока |err| внутри полосы, знак
    // последней выданной скорости не меняется, а команда мягко гасится в ноль.
    // Убирает знакопеременные «пинки» в удержании (cmdFlip), не трогая
    // усиления, slew-лимит и порог метрики (0.05 °/с). D-член уже сглажен
    // ФНЧ по измерению (m_dampVel*/CcNotch) — нового фильтра НЕ вводим.
    // Полоса реверса — ровно 0.4° (StepMetrics::kBandDeg), НЕ шире;
    // integralBandDeg=0 в старых вызовах просто снимает замораживание
    // интеграла, но не отменяет этот защитный гейт SETPOS.
    constexpr float kReverseBandDeg = 0.4f;
    if (setposStep && useGains && gains->enableReverseGuard) {
        constexpr float kSignDb = 0.05f;   // та же мёртвая зона, что у cmdFlip
        auto blockReversal = [&](float &u, float &lastSign, float e) {
            if (!std::isfinite(u) || !std::isfinite(e))
                return;
            const int s = (u > kSignDb) ? 1 : ((u < -kSignDb) ? -1 : 0);
            if (s == 0)
                return;
            if (std::fabs(e) < kReverseBandDeg && lastSign != 0 && s != lastSign)
                u = 0.0f;                  // реверс в полосе запрещён
            else
                lastSign = static_cast<float>(s);
        };
        blockReversal(speed_alpha, m_lastSetposCmdYaw,   err.alfa);
        blockReversal(speed_beta,  m_lastSetposCmdPitch, err.betta);
    }

    // Калибровочный дрейф-биас вшит В КОМАНДУ SETPOS (SETTLE/Hold), а не в
    // отдельный контур. Знак тот же, что раньше применял onTrackerSpeed():
    // cmd + m_yawCorr / cmd + m_pitchCorr; гейт — trackerDriftBiasAllowed()
    // в хендлере, который на этом такте НЕ добавляет биас второй раз.
    // Инверсия в send_speed_to_gsp() работает с уже скомпенсированной командой.
    if (setposStep && useGains) {
        const float biasYaw   = gains->driftBiasYawDegS;
        const float biasPitch = gains->driftBiasPitchDegS;
        const float limA = std::fabs(pidX.outLim) * speedScale;
        const float limB = std::fabs(pidY.outLim) * speedScale;
        if (std::isfinite(biasYaw))   speed_alpha = std::clamp(speed_alpha + biasYaw,   -limA, limA);
        if (std::isfinite(biasPitch)) speed_beta  = std::clamp(speed_beta  + biasPitch, -limB, limB);
    }

    // Диагностика/метрики видят ИСХОДНУЮ ошибку вызова: сглаживание эталона
    // H, поправка Смита и задержанная поправка в PID их не подменяют.
    // diagErr==nullptr → err.
    const anglesErrors &de = diagErr ? *diagErr : err;
    m_diag.errYaw = de.alfa;   m_diag.errPitch = de.betta;
    const anglesErrors raw = rawAngles();
    m_diag.rawYaw = raw.alfa;  m_diag.rawPitch = raw.betta;
    m_diag.pidYaw = uAlpha;    m_diag.pidPitch = uBetta;
    m_diag.slewYaw = speed_alpha; m_diag.slewPitch = speed_beta;
    m_diag.velYaw = m_velX.v;  m_diag.velPitch = m_velY.v;
    ++m_diag.steps;

    // Смит-предиктор хвоста: запоминаем РЕАЛЬНО выданную команду (°/с) —
    // это и есть известный u модели ГСП на следующем такте (причинность).
    if (setposStep) {
        m_lastCmdYaw   = std::isfinite(speed_alpha) ? -speed_alpha : 0.0f;
        m_lastCmdPitch = std::isfinite(speed_beta)  ? -speed_beta  : 0.0f;
    }

    send_speed_to_gsp(-speed_beta, -speed_alpha);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::sendControlLegacy(const anglesErrors &err, float dtS,
                                       const ErrorStepGains *gains)
{
    applyExperimentalFlags();

    // База — уже интерполированные по FOV коэффициенты, а не сырые basePidK.
    const BasePid &pidX = m_interpPidK[int(Axis::x)];
    const BasePid &pidY = m_interpPidK[int(Axis::y)];

    // SETPOS: базовые P/D приходят ЯВНО из результата AUTOTUNE. Раньше шаг
    // брал Kp/Kd из m_interpPidK (конфиг TV + интерполяция по FOV), поэтому
    // найденная пара 2/6 в SETPOS не участвовала: вертикаль оставалась с
    // конфижным Kd=0 и OutLim=20 и раскачивалась на больших ходах.
    // Ki/iLim/outLim НЕ трогаем — они по-прежнему из конфига; меняем только
    // базовые Kp/Kd. Кадровый трекинг/автотюнер передают nullptr и работают
    // байт-в-байт прежним путём. Нечисловые значения → fallback на конфиг.
    const bool useGains = (gains != nullptr) && gains->valid;
    auto gainOrConfig = [useGains](float tuned, float config) {
        return (useGains && std::isfinite(tuned)) ? tuned : config;
    };
    const float baseKpX = gainOrConfig(gains ? gains->kpX : 0.0f, pidX.Kp);
    const float baseKdX = gainOrConfig(gains ? gains->kdX : 0.0f, pidX.Kd);
    const float baseKpY = gainOrConfig(gains ? gains->kpY : 0.0f, pidY.Kp);
    const float baseKdY = gainOrConfig(gains ? gains->kdY : 0.0f, pidY.Kd);

    const float squarekoef = m_enableSlowdownByPrepareScore
                             ? m_trackerPrepareScoreNorm * m_trackerPrepareScoreNorm
                             : 1.0f;
    const float i_coef = squarekoef * squarekoef;
    const float nx2 = std::clamp(std::fabs(err.alfa) / 1.0f, 0.0f, 1.0f);
    const float ny2 = std::clamp(std::fabs(err.betta) / 1.0f, 0.0f, 1.0f);
    m_pidAlfa.set_coefs(baseKpX * squarekoef * (0.35f + 0.65f * nx2),
                        pidX.Ki * i_coef,
                        (baseKdX + (1.0f - 0.5f * nx2) * 0.45f) * squarekoef,
                        pidX.outLim * squarekoef,
                        pidX.iLim * i_coef);
    m_pidBetta.set_coefs(baseKpY * squarekoef * (0.35f + 0.65f * ny2),
                         pidY.Ki * i_coef,
                         (baseKdY + (1.0f - 0.5f * ny2) * 0.45f) * squarekoef,
                         pidY.outLim * squarekoef,
                         pidY.iLim * i_coef);

    const float speedScale = m_enableSlowdownByPrepareScore ? squarekoef : 1.0f;
    float uAlpha = m_pidAlfa.calc(err.alfa, dtS);
    float uBetta = m_pidBetta.calc(err.betta, dtS);

    // Lead-feedforward добавляется ДО slew limiter и ДО инверсии знака:
    // u = Kp*e + Kff*v̂*Tlead. При выключенном флаге добавки нет.
    // FF включаем только при заметной ошибке: вблизи центра оценка скорости
    // шумит из-за пиксельного квантования рамки, и FF раскачивает контур.
    // FF ТОЛЬКО по той оси, где ошибка заметна. Общий gate (сумма осей)
    // включал FF и для уже с-centрированной оси, когда другая ещё ведёт цель:
    // шум оценки скорости давал скачок команды при err≈0 (автоколебания).
    // FF gate РАЗДЕЛЬНО по осям. Тангаж чувствительнее (упоры, Kd=0 в
    // конфиге), поэтому порог выше — иначе FF подхватывает шум оценки
    // скорости при err≈1° и раскачивает ось.
    // МЯГКИЙ gate вместо жёсткого порога. Жёсткий (bool) вызывает
    // самовозбуждение: при переходе ошибки через порог FF добавляется/
    // убирается рывком (±десятки °/с). Плавный множитель 0→1 убирает
    // разрыв и сохраняет FF на больших ошибках.
    const float ffSoftYaw   = 0.5f;   // ° — начало плавного ввода FF
    const float ffFullYaw   = 3.0f;   // ° — FF на полную
    const float ffSoftPitch = 1.0f;
    const float ffFullPitch = 4.0f;
    auto ffWeight = [](float e, float soft, float full) {
        const float a = std::fabs(e);
        const float u = std::clamp((a - soft) / std::max(0.01f, full - soft),
                                   0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);   // smoothstep
    };
    if (m_useVelocityFF && m_velX.init)
        uAlpha += m_kff * m_velX.v * m_tLead * ffWeight(err.alfa, ffSoftYaw, ffFullYaw);
    if (m_useVelocityFF && m_velY.init)
        uBetta += m_kff * m_velY.v * m_tLead * ffWeight(err.betta, ffSoftPitch, ffFullPitch);

    if (m_useTrackLeadBrake && gains == nullptr) {
        // По разбору Gemini: в активном слежении запрос скорости не должен
        // разгоняться выше тормозной огибающей — иначе slew не успевает
        // сбросить команду и ось улетает за цель.
        constexpr float kVisionLagS = 0.35f;
        auto brakeCap = [&](float e, float lastCmd) {
            // Одностороннее отсечение: когда упреждение уже выбрано, rem
            // обязан обратиться в ноль. Модуль разности отражал бы отрицатель
            // обратно в потолок скорости и ось пролетала бы цель.
            const float lag = std::copysign(lastCmd * kVisionLagS, e);
            const float rem = std::max(0.0f, std::fabs(e) - lag);
            // 0.25 · slew — запас на спуск команды и на резонанс/error-пики.
            const float aEff = std::max(0.5f, 0.25f * m_slewRate);
            return std::sqrt(2.0f * aEff * rem);
        };
        const float capY = brakeCap(err.alfa,  m_lastCmdYaw);
        const float capZ = brakeCap(err.betta, m_lastCmdPitch);
        uAlpha = std::clamp(uAlpha, -capY, capY);
        uBetta = std::clamp(uBetta, -capZ, capZ);
    }

    // Ограничение в °/с умножается на ФАКТИЧЕСКИЙ dt шага: команда не зависёт
    // от частоты вызова (старый лимитер был «макс. дельта за кадр»).
    // БАМПЛЕСС-ПЕРЕХОД «виртуальная уставка → HoldPos» (только при SETPOS).
    // Пока внешний FF активен, он вычитается ПОСЛЕ slew, поэтому состояние
    // лимитера равно uAlpha≈±outLim (компенсация FF), а реально уходившая
    // команда ≈0. На финале профиля FF снимается, uAlpha меняет знак, и
    // лимитер ещё outLim/slew = 20/30 ≈ 0.67 с (при Slew_Limit=10 — 2 с)
    // «разворачивается» от старого значения: команда идёт НЕВЕРНОГО знака,
    // а с 100 мс задержкой и 4 Гц резонансом ГСП это даёт незатухающие колебания.
    // В момент снятия FF виртуальная скорость профиля УЖЕ нулевая — обнуляем
    // состояние лимитера (bumpless transfer; без смены Kp/Kd/порогов/модели).
    const bool feedYaw   = (m_profileFeedYaw   != 0.0f);
    const bool feedPitch = (m_profileFeedPitch != 0.0f);
    if (m_feedActiveYaw   && !feedYaw)   m_slewRateLimitterAlfa->reset();
    if (m_feedActivePitch && !feedPitch) m_slewRateLimitterBetta->reset();
    m_feedActiveYaw = feedYaw; m_feedActivePitch = feedPitch;
    float speed_alpha = m_slewRateLimitterAlfa->limit(uAlpha, dtS) * speedScale;
    float speed_beta  = m_slewRateLimitterBetta->limit(uBetta, dtS) * speedScale;

    // SETPOS: feedforward по аналитической скорости виртуальной уставки.
    // Ставится ПОСЛЕ slew: лимитер ограничивает скорость изменения
    // корректирующей (error-driven) команды, а сама уставка уже ограничена
    // джерком/ускорением S-профиля. Если бы FF шёл ДО лимитера, его
    // «съедала» бы команда ПИД, упирающаяся в outLim, и ось отставала бы
    // на 16–19° на больших ходах, а затем перелетала.
    // Знак минус: send_speed_to_gsp() инвертирует команду, а входная ошибка
    // подаётся в адаптер тоже с инверсией (motor-angle → оптическая конвенция).
    if (m_profileFeedYaw != 0.0f || m_profileFeedPitch != 0.0f) {
        const float limA = std::fabs(pidX.outLim) * speedScale;
        const float limB = std::fabs(pidY.outLim) * speedScale;
        speed_alpha = std::clamp(speed_alpha - m_profileFeedYaw * speedScale, -limA, limA);
        speed_beta  = std::clamp(speed_beta  - m_profileFeedPitch * speedScale, -limB, limB);
    }

    m_diag.errYaw = err.alfa;   m_diag.errPitch = err.betta;
    const anglesErrors raw = rawAngles();
    m_diag.rawYaw = raw.alfa;  m_diag.rawPitch = raw.betta;
    m_diag.pidYaw = uAlpha;    m_diag.pidPitch = uBetta;
    m_diag.slewYaw = speed_alpha; m_diag.slewPitch = speed_beta;
    m_diag.velYaw = m_velX.v;  m_diag.velPitch = m_velY.v;
    ++m_diag.steps;

    send_speed_to_gsp(-speed_beta, -speed_alpha);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::stepWithPrediction(float dtMs)
{
    if (!tracking)
        return;

    const bool fresh = m_FOVCur.newVal || m_trackerFrameCur.newValDist
                       || m_trackerFrameCur.newValSize;
    const float dtS = std::clamp((std::isfinite(dtMs) ? dtMs : m_dtS * 1000.0f) / 1000.0f,
                                 0.001f, 0.2f);
    const auto now = std::chrono::steady_clock::now();

    if (!fresh)
    {
        ++m_diag.extrapolate;
        // Гейт newVal* сохранён: без Use_Velocity_FF между кадрами молчим.
        if (!m_useVelocityFF || !m_velX.init || !m_velY.init)
            return;

        // Экстраполяция на момент шага: ê = e_meas + v̂·Δt, Δt ≤ 100 мс.
        m_tSinceMeasS = std::min(m_tSinceMeasS + dtS, 0.1f);
        m_angErrors.alfa  = std::clamp(m_velX.err + m_velX.v * m_tSinceMeasS,
                                       -m_FOVCur.x, m_FOVCur.x);
        m_angErrors.betta = std::clamp(m_velY.err + m_velY.v * m_tSinceMeasS,
                                       -m_FOVCur.y, m_FOVCur.y);
        sendControl(m_angErrors, dtS);
        m_lastControlTime = now;
        m_lastControlTimeValid = true;
        return;
    }

    ++m_diag.fresh;
    calcAngles();
    if (m_useVelocityFF)
        updateVelocity(rawAngles(), dtS);
    sendControl(m_angErrors, dtS);

    m_FOVCur.newVal = false;
    m_trackerFrameCur.newValDist = false;
    m_trackerFrameCur.newValSize = false;
    m_lastControlTime = now;
    m_lastControlTimeValid = true;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::calcAngles()
{
    m_angErrors.alfa = m_trackerFrameCur.distX * m_FOVCur.x;
    m_angErrors.betta = m_trackerFrameCur.distY * m_FOVCur.y;
    m_angErrors.alfa = m_expFiltAlfa.update(m_angErrors.alfa);
    m_angErrors.betta = m_expFiltBetta.update(m_angErrors.betta);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setTrackerStatusUpdate(PldTrackerStatus v_params)
{
    if(m_curChannel != v_params.curChannel){
        m_pidAlfa.reset();
        m_pidBetta.reset();
        // Скорость оценена в масштабе старого канала/FOV — сбрасываем её,
        // чтобы скачок масштаба не выглядел как движение цели.
        m_velX = VelocityState{};
        m_velY = VelocityState{};
        m_velFiltX.reset();
        m_velFiltY.reset();
        m_dampVelYaw = m_dampVelPitch = 0.0f;
        m_tSinceMeasS = 0.0f;
        m_lastControlTimeValid = false;
        m_curChannel = v_params.curChannel;
        // Канал влияет на таблицу коэффициентов даже при неизменном FOV:
        // setCurFOV() ниже пересчитает только при фактической смене FOV.
        interpolateAndpreparePIDKoefs();
    }
    setCurFOV(v_params.fov,
              (v_params.fovY > 0.0f) ? v_params.fovY : v_params.fov);
    setCurTrackerFrameSize(v_params.sizeX, v_params.sizeY);
    setCurTrackerFrameDist(v_params.distX, v_params.distY);
    m_trackerPrepareScoreNorm = v_params.trackerPrepareScoreNorm;
    m_enableSlowdownByPrepareScore = v_params.enableSlowdownByPrepareScore != 0;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setCurFOV(float v_xFov, float v_yFOV)
{
    // Одно нечисловое значение от телеметрии не должно испортить таблицу
    // коэффициентов (std::clamp(NaN, ...) возвращает NaN).
    if (!std::isfinite(v_xFov) || !std::isfinite(v_yFOV))
        return;
    if(m_FOVCur.x != v_xFov || m_FOVCur.y != v_yFOV) {
        m_FOVCur.x = v_xFov;
        m_FOVCur.y = v_yFOV;
        interpolateAndpreparePIDKoefs();
        m_FOVCur.newVal = true;
    }
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::recalcFrameDist()
{
    // dist = смещение ЦЕНТРА рамки от центра кадра; зависит и от сырой
    // координаты левого верхнего угла, и от размера рамки.
    m_trackerFrameCur.distX = m_trackerFrameCur.sizeX/2 + m_trackerFrameCur.rawDistX - 0.5f;
    m_trackerFrameCur.distY = m_trackerFrameCur.sizeY/2 + m_trackerFrameCur.rawDistY - 0.5f;
    m_trackerFrameCur.distTotal = sqrt((m_trackerFrameCur.distX*m_trackerFrameCur.distX)+
                                      (m_trackerFrameCur.distY*m_trackerFrameCur.distY));
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setCurTrackerFrameSize(float v_sizeX,float v_sizeY)
{
    if (!std::isfinite(v_sizeX) || !std::isfinite(v_sizeY))
        return;
    if( m_trackerFrameCur.sizeX != v_sizeX ||  m_trackerFrameCur.sizeY != v_sizeY){
    m_trackerFrameCur.sizeX = v_sizeX;
    m_trackerFrameCur.sizeY = v_sizeY;
    m_trackerFrameCur.area = m_trackerFrameCur.sizeX*m_trackerFrameCur.sizeY;
    // Размер входит в distX/distY через sizeX/2, sizeY/2 — пересчитываем их
    // даже если сырые координаты рамки не менялись.
    recalcFrameDist();
    m_trackerFrameCur.newValSize = true;
    }
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setCurTrackerFrameDist(float v_distX, float v_distY)
{
    if (!std::isfinite(v_distX) || !std::isfinite(v_distY))
        return;
    // Конвенция: v_distX/v_distY — ЛЕВЫЙ ВЕРХНИЙ угол рамки в [0;1];
    // внутри dist = смещение ЦЕНТРА рамки от центра кадра.
    // Исправление исходника: сравнение сырого входа с сырым (исходник сравнивал
    // сырое значение с уже преобразованным sizeX/2+v-0.5 — флаг взводился хаотично).
    if( m_trackerFrameCur.rawDistX != v_distX ||  m_trackerFrameCur.rawDistY != v_distY){
    m_trackerFrameCur.rawDistX = v_distX;
    m_trackerFrameCur.rawDistY = v_distY;
    recalcFrameDist();
    m_trackerFrameCur.newValDist = true;
    }
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::stepWithError(float errYaw, float errPitch, float dtMs,
                                   bool suppressFf, float feedYawDegS,
                                   float feedPitchDegS,
                                   const ErrorStepGains *gains,
                                   float ccYaw, float ccPitch,
                                   float ccRefYaw, float ccRefPitch,
                                   float ffOffsetScale)
{
    if (!tracking)
        return;
    // Виртуальный контур: ошибка ДАЁТСЯ в градусах, как её видит PID.
    // Не трогаем m_trackerFrameCur/raw — иначе FF оценит смещённую скорость.
    m_angErrors.alfa = errYaw;
    m_angErrors.betta = errPitch;
    const float dtS = std::clamp((std::isfinite(dtMs) ? dtMs : m_dtS * 1000.0f) / 1000.0f,
                                 0.001f, 0.2f);
    // В старом пути FF на синтетической ошибке вызывал ложную оценку
    // скорости — выключаем его только на время шага, не меняя флаг контура.
    // Эксперимент (default OFF): в исправленной виртуальной конвенции
    // rawDist = err/fov + 0.5 − size/2 даёт alfa == err. Значит производная
    // поданной ошибки — ИСТИННАЯ оценка скорости (±скорость платформы), и FF
    // можно кормить ею напрямую, без подмены m_trackerFrameCur. При
    // suppressFf=true (все старые вызовы) этот блок не выполняется — прежнее
    // поведение байт-в-байт, включая подавление FF.
    if (m_useVelocityFF && !suppressFf) {
        // ВАЖНО: anglesErrors объявлен как {betta, alfa} — инициализируем
        // по полям, а не агрегатом, чтобы ось курса не поменялась с тангажом.
        anglesErrors raw;
        raw.alfa  = errYaw;
        raw.betta = errPitch;
        updateVelocity(raw, dtS);
    }

    const bool ffWas = m_useVelocityFF;
    if (suppressFf)
        m_useVelocityFF = false;
    // Feedforward устанавливается ТОЛЬКО на этот шаг: остальные пути
    // (рамка/автотюнер) обязаны остаться байт-в-байт прежними.
    // Профильная скорость остаётся в градусах ФАКТА (это опорная скорость
    // для наблюдателя v_факта = Δerr/dt + v_уставки — делить её НЕЛЬЗЯ:
    // наблюдатель стал бы видеть v/2 и тангаж начал бы качаться в HoldPos).
    // Деление на измеренное DC-усиление ГСП kPlantVelocityGain=2.0 происходит
    // ТОЛЬКО в команде FF (cmdf = v_target/G(0)), до ФНЧ и bumpless-сброса.
    m_profileFeedYaw   = std::isfinite(feedYawDegS)   ? feedYawDegS   : 0.0f;
    m_profileFeedPitch = std::isfinite(feedPitchDegS) ? feedPitchDegS : 0.0f;
    // Кросс-связь живёт один такт: НЕ трогаем m_angErrors (иначе оценщик
    // скорости продифференцирует поправку). Старые вызовы дают 0/0 → точное
    // старое поведение без единого изменённого бита.
    m_ccX = std::isfinite(ccYaw)   ? ccYaw   : 0.0f;
    m_ccZ = std::isfinite(ccPitch) ? ccPitch : 0.0f;
    // Явная метка виртуального SETPOS-контура: демпфирование по скорости
    // факта работает только на этом пути. Автотюнер/кадры приходят с
    // gains=nullptr и без уставки профиля — их поведение не меняется.
    if (!m_setposVirtual &&
        (gains != nullptr || m_profileFeedYaw != 0.0f || m_profileFeedPitch != 0.0f)) {
        // Первый шаг SETPOS: производной ещё нет, начинаем с чистого состояния.
        m_prevSetposErrX = errYaw;
        m_prevSetposErrZ = errPitch;
        // Первый FF-такт уже с масштабом команды ГСП (v/G(0)), чтобы не было
        // всплеска на первом такте; наблюдатель при этом видит сырую уставку.
        m_ffFilteredX = m_profileFeedYaw   / kPlantVelocityGain;
        m_ffFilteredZ = m_profileFeedPitch / kPlantVelocityGain;
        // Смит-предиктор хвоста начинает новый ход с чистого состояния.
        m_smith.reset();
        m_lastCmdYaw = m_lastCmdPitch = 0.0f;
        m_setposVirtual = true;
    }
    // ═══ Общий эталон H + 2-DOF (default ON, только SETPOS) ═════════════════
    // Действует ТОЛЬКО на SETPOS-шаге (gains != nullptr). Диагностическая
    // ошибка и оценщик скорости продолжают видеть ИСХОДНУЮ err вызова:
    // сглаживание уставки и задержанное сравнение уходят только в PID.
    // При выключенном флаге этот блок не выполняется ни одним тактом.
    anglesErrors diagErr;   diagErr.alfa = errYaw;   diagErr.betta = errPitch;
    anglesErrors obsErr;    obsErr.alfa  = errYaw;   obsErr.betta  = errPitch;
    // SetPos.Use_Legacy_PID: новый контур обходится НЕ только на уровне
    // sendControl() — эталон H и Смит меняют саму ошибку ДО PID. В legacy-режиме
    // они обязаны быть выключены, иначе обычный P+I+D видит задержанную/
    // сглаженную ошибку и раскачивает ось.
    const bool refActive = m_useReferenceModel && !m_useLegacyPid && (gains != nullptr);
    m_refModelActive = refActive;
    if (refActive) {
        m_angErrors = m_refModel.update(errYaw, errPitch,
                                        m_profileFeedYaw, m_profileFeedPitch,
                                        m_ccX, m_ccZ,
                                        ccRefYaw, ccRefPitch, dtS,
                                        m_refFfX, m_refFfZ, m_useSmoothRef2,
                                        ffOffsetScale);
    }
    // ═══ Смит-предиктор ХВОСТА (только SETPOS, когда эталон H выключен) ═════
    // Задержанное измерение заменяется оценкой беззадержанного состояния по
    // известной модели G(0)=2, τ=0.06, задержке 5 тактов и известной команде
    // u (с предыдущего такта). Поправка уходит ТОЛЬКО в управление: diagErr
    // и obsErr остаются исходной err вызова — диагностика и оценщик скорости
    // её не видят. Эталон H и Смит НЕ складываются (иначе двойная компенсация
    // задержки), калибровка/пороги не меняются.
    const bool smithActive = m_useSmithTail && !m_useLegacyPid &&
                             (gains != nullptr) && !refActive;
    if (smithActive) {
        float cX = 0.0f, cZ = 0.0f;
        m_smith.update(m_lastCmdYaw, m_lastCmdPitch, dtS, cX, cZ);
        m_angErrors.alfa  += cX;
        m_angErrors.betta += cZ;
        if (!std::isfinite(m_angErrors.alfa))  m_angErrors.alfa  = errYaw;
        if (!std::isfinite(m_angErrors.betta)) m_angErrors.betta = errPitch;
    }
    // Явные Kp/Kd существуют только внутри ЭТОГО шага: все остальные пути
    // (рамка/автотюнер) обязаны остаться байт-в-байт прежними.
    if (refActive || smithActive)
        sendControl(m_angErrors, dtS, gains, &diagErr, &obsErr);
    else
        sendControl(m_angErrors, dtS, gains);
    m_profileFeedYaw = m_profileFeedPitch = 0.0f;
    m_ccX = m_ccZ = 0.0f;   // HoldPos/кадры не наследуют кросс-связь
    m_refFfX = m_refFfZ = 0.0f;
    m_refModelActive = false;
    m_useVelocityFF = ffWas;
}

void TrackerAdapter::startTracking()
{
    tracking = true;
    m_lossMuted = false;   // живой кадр: экстраполяция после потери разрешена
} /* handle_f_start_wr_norsp */
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::onTrackingLossFrame()
{
    // По наблюдению оператора: если кадр пропадает перед самым прибытием,
    // платформа сразу стоит — значит всё накопленное в контуре нужно сбросить
    // и зафиксировать честный ноль, а не только убрать экстраполяцию.
    m_pidAlfa.reset();
    m_pidBetta.reset();
    m_expFiltAlfa.reset();
    m_expFiltBetta.reset();
    m_ffFilteredX = m_ffFilteredZ = 0.0f;
    m_refModel.reset();
    m_refFfX = m_refFfZ = 0.0f;
    m_smith.reset();
    m_lastCmdYaw = m_lastCmdPitch = 0.0f;
    m_lastSetposCmdYaw = m_lastSetposCmdPitch = 0.0f;
    // Сохраняем опорную точку лимитера; физический ноль уже ушёл в ГСП.
    m_slewRateLimitterAlfa->reset(m_slewRateLimitterAlfa->value());
    m_slewRateLimitterBetta->reset(m_slewRateLimitterBetta->value());
    m_lossMuted = true;
    m_tSinceMeasS = 0.0f;
    m_velX = VelocityState{};
    m_velY = VelocityState{};
    m_velFiltX.reset();
    m_velFiltY.reset();
    m_dampVelYaw = m_dampVelPitch = 0.0f;
    m_FOVCur.newVal = false;
    m_trackerFrameCur.newValDist = false;
    m_trackerFrameCur.newValSize = false;
    m_lastControlTimeValid = false;
    if (m_useLossDrift && m_pSpeedSink) {
        // Скорость догоняния уже сброшена выше; остаётся только дрейф.
        m_pSpeedSink->onTrackerSpeed(m_lossDriftPitch, m_lossDriftYaw);
    } else {
        send_tracking_loss_to_gsp();
    }
} /* onTrackingLossFrame */

void TrackerAdapter::resetControlState()
{
    m_pidAlfa.reset();
    m_pidBetta.reset();
    m_expFiltAlfa.reset();
    m_expFiltBetta.reset();
    // Сохраняем уже выданную скорость как новую опорную точку лимитера.
    // reset() (→ 0) на каждой смене кандидата автотюнера заставлял лимитер
    // заново «разгоняться» с нуля до текущей команды: при 10 °/с = 0.2°/такт
    // и упоре команды ±20 °/с это 100 тактов = 2 с после КАЖДОЙ смены Kp/Kd
    // (при старой ошибочной трактовке «10 ед/кадр» это было 2 такта = 40 мс).
    // PID/фильтры/оценка скорости сбрасываются, а уже выданная скорость
    // остаётся преемственной — следующий шаг сразу выдаёт команду.
    // stopTracking() по-прежнему обнуляет лимитер (нужен ноль на ГСП).
    m_slewRateLimitterAlfa->reset(m_slewRateLimitterAlfa->value());
    m_slewRateLimitterBetta->reset(m_slewRateLimitterBetta->value());
    m_velX = VelocityState{};
    m_velY = VelocityState{};
    m_velFiltX.reset();
    m_velFiltY.reset();
    m_dampVelYaw = m_dampVelPitch = 0.0f;
    m_tSinceMeasS = 0.0f;
    m_lastControlTimeValid = false;
    // SETPOS мог быть прерван до снятия FF — не переносим его флаг в следующий контур.
    m_feedActiveYaw = m_feedActivePitch = false;
    m_profileFeedYaw = m_profileFeedPitch = 0.0f;
    m_ccX = m_ccZ = 0.0f;
    m_notchX.reset();
    m_notchZ.reset();
    m_setposVirtual = false;
    m_prevSetposErrX = m_prevSetposErrZ = 0.0f;
    m_ffFilteredX = m_ffFilteredZ = 0.0f;
    // Общий эталон H: новый SETPOS-ход начинается с чистого инкремента,
    // задержанный эталон и кросс-поправка не переживают сброс контура.
    m_refModel.reset();
    m_refFfX = m_refFfZ = 0.0f;
    m_refModelActive = false;
    // Смит-предиктор хвоста: старый u/интеграл модели тоже не переживают сброс.
    m_smith.reset();
    m_lastCmdYaw = m_lastCmdPitch = 0.0f;
    m_lastSetposCmdYaw = m_lastSetposCmdPitch = 0.0f;
}

void TrackerAdapter::clearStaleFrame()
{
    // Старый кадр, пришедший во время позиционного хода, не должен
    // сформировать первую команду трекера после bumpless-передачи.
    m_trackerFrameCur.newValDist = false;
    m_trackerFrameCur.newValSize = false;
    m_FOVCur.newVal = false;
    m_angErrors = anglesErrors{};
    m_velX = VelocityState{};
    m_velY = VelocityState{};
    m_velFiltX.reset();
    m_velFiltY.reset();
    m_tSinceMeasS = 0.0f;
    m_lastControlTimeValid = false;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::stopTracking()
{
    tracking = false;
    m_lossMuted = true;   // до явного startTracking() шагов быть не должно
    m_pidAlfa.reset();
    m_pidBetta.reset();
    // Исправление исходника: сброс экспоненциальных фильтров и slew-лимитеров,
    // иначе при повторном захвате в контур попадает «протухшее» состояние.
    m_expFiltAlfa.reset();
    m_expFiltBetta.reset();
    m_slewRateLimitterAlfa->reset();
    m_slewRateLimitterBetta->reset();
    m_feedActiveYaw = m_feedActivePitch = false;
    m_profileFeedYaw = m_profileFeedPitch = 0.0f;
    m_ccX = m_ccZ = 0.0f;
    m_notchX.reset();
    m_notchZ.reset();
    m_setposVirtual = false;
    m_prevSetposErrX = m_prevSetposErrZ = 0.0f;
    m_ffFilteredX = m_ffFilteredZ = 0.0f;
    m_refModel.reset();
    m_refFfX = m_refFfZ = 0.0f;
    m_refModelActive = false;
    m_smith.reset();
    m_lastCmdYaw = m_lastCmdPitch = 0.0f;
    m_lastSetposCmdYaw = m_lastSetposCmdPitch = 0.0f;
    // Экстраполяция и оценка скорости не должны пережить потерю захвата.
    m_velX = VelocityState{};
    m_velY = VelocityState{};
    m_velFiltX.reset();
    m_velFiltY.reset();
    m_dampVelYaw = m_dampVelPitch = 0.0f;
    m_tSinceMeasS = 0.0f;
    m_lastControlTimeValid = false;
    // Старый кадр/ошибка не должны «подкормить» контур на первом кадре после
    // потери (экстраполяция по скорости уже сброшена выше).
    m_FOVCur.newVal = false;
    m_trackerFrameCur.newValDist = false;
    m_trackerFrameCur.newValSize = false;
    m_angErrors = anglesErrors{};
    // НЕ onTrackerSpeed(0,0): тот путь подмешивает дрейф-биас и может уйти
    // в CONTROL_TRACKING. Срыв захвата — честный ноль скорости на ГСП.
    send_tracking_loss_to_gsp();
} /* handle_f_stop_wr_norsp */
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::interpolateAndpreparePIDKoefs()
{
        //FOV
        float fovMaxX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].fovVal;
        float fovMinX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].fovVal;
        float fovMaxY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].fovVal;
        float fovMinY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].fovVal;
        // Защита от деления на ноль при совпадении wide/tele FOV в конфиге
        if (std::fabs(fovMaxX - fovMinX) < 1e-6f) fovMinX = fovMaxX - 1e-6f;
        if (std::fabs(fovMaxY - fovMinY) < 1e-6f) fovMinY = fovMaxY - 1e-6f;
        // Нормированная позиция FOV в диапазоне Tele(0)..Wide(1), кламп в [0;1]
        // (исходник экстраполировал за пределы опорных точек, k мог стать <0)
        const float tx = std::clamp((m_FOVCur.x - fovMinX) / (fovMaxX - fovMinX), 0.0f, 1.0f);
        const float ty = std::clamp((m_FOVCur.y - fovMinY) / (fovMaxY - fovMinY), 0.0f, 1.0f);
        //KKp
        float kMaxKKpX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::x)].kKp;
        float kMinKKpX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::x)].kKp;
        float kMaxKKpY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::y)].kKp;
        float kMinKKpY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::y)].kKp;
        float baseKpX  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::x)].Kp;
        float baseKpY  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::y)].Kp;
        float newKpX   = baseKpX * (kMinKKpX + (kMaxKKpX - kMinKKpX)*tx);
        float newKpY   = baseKpY * (kMinKKpY + (kMaxKKpY - kMinKKpY)*ty);
        //KKD
        float kMaxKKdX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::x)].kKd;
        float kMinKKdX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::x)].kKd;
        float kMaxKKdY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::y)].kKd;
        float kMinKKdY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::y)].kKd;
        float baseKdX  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::x)].Kd;
        float baseKdY  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::y)].Kd;
        float newKdX   = baseKdX * (kMinKKdX + (kMaxKKdX - kMinKKdX)*tx);
        float newKdY   = baseKdY * (kMinKKdY + (kMaxKKdY - kMinKKdY)*ty);
        //KKI
        float kMaxKKiX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::x)].kKi;
        float kMinKKiX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::x)].kKi;
        float kMaxKKiY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::y)].kKi;
        float kMinKKiY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::y)].kKi;
        float baseKiX  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::x)].Ki;
        float baseKiY  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::y)].Ki;
        float newKiX   = baseKiX * (kMinKKiX + (kMaxKKiX - kMinKKiX)*tx);
        float newKiY   = baseKiY * (kMinKKiY + (kMaxKKiY - kMinKKiY)*ty);
        //KiLim
        float kMaxKKilimX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::x)].kKiLim;
        float kMinKKilimX = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::x)].kKiLim;
        float kMaxKKilimY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::wide)].oneAxisPIDFov[int(Axis::y)].kKiLim;
        float kMinKKilimY = m_pidKoefs.oneChannelK[int(m_curChannel)].multiAxisK[int(FOVType::tele)].oneAxisPIDFov[int(Axis::y)].kKiLim;
        float baseKilimX  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::x)].iLim;
        float baseKilimY  = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::y)].iLim;
        float newilimX   = baseKilimX * (kMinKKilimX + (kMaxKKilimX - kMinKKilimX)*tx);
        float newilimY   = baseKilimY * (kMinKKilimY + (kMaxKKilimY - kMinKKilimY)*ty);

        // Сохраняем проинтерполированные коэффициенты: slowdown в step()
        // масштабирует именно их, а не сырые basePidK.
        BasePid &interpX = m_interpPidK[int(Axis::x)];
        interpX.Kp = newKpX;
        interpX.Ki = newKiX;
        interpX.Kd = newKdX;
        interpX.iLim = newilimX;
        interpX.outLim = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::x)].outLim;

        BasePid &interpY = m_interpPidK[int(Axis::y)];
        interpY.Kp = newKpY;
        interpY.Ki = newKiY;
        interpY.Kd = newKdY;
        interpY.iLim = newilimY;
        interpY.outLim = m_pidKoefs.oneChannelK[int(m_curChannel)].basePidK[int(Axis::y)].outLim;

        m_pidAlfa.set_coefs(interpX.Kp, interpX.Ki, interpX.Kd, interpX.outLim, interpX.iLim);
        m_pidBetta.set_coefs(interpY.Kp, interpY.Ki, interpY.Kd, interpY.outLim, interpY.iLim);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setNewKoefs(ChannelsPidMultiplexors multiplexor)
{
    m_pidKoefs = multiplexor;
    interpolateAndpreparePIDKoefs();
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setUseDtPid(bool use)
{
    if (m_useDtPid == use)
        return;
    m_useDtPid = use;
    m_pidAlfa.setUseDt(use);
    m_pidBetta.setUseDt(use);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setUseVelocityFF(bool use)
{
    if (m_useVelocityFF == use)
        return;
    m_useVelocityFF = use;
    if (!use)
    {
        m_velX = VelocityState{};
        m_velY = VelocityState{};
        m_velFiltX.reset();
        m_velFiltY.reset();
        m_tSinceMeasS = 0.0f;
    }
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setUseTwoDof(bool use)
{
    if (m_useTwoDof == use)
        return;
    m_useTwoDof = use;
    m_pidAlfa.setUseTwoDof(use);
    m_pidBetta.setUseTwoDof(use);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setDt(float dtS)
{
    m_dtS = std::clamp(std::isfinite(dtS) ? std::fabs(dtS) : 0.02f, 0.001f, 0.2f);
    m_pidAlfa.setDt(m_dtS);
    m_pidBetta.setDt(m_dtS);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setKff(float kff)
{
    m_kff = std::clamp(std::isfinite(kff) ? kff : 1.0f, 0.0f, 100.0f);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setTLead(float leadS)
{
    // Tlead = 0 разрешает чистую оценку скорости без опережения.
    m_tLead = std::clamp(std::isfinite(leadS) ? std::fabs(leadS) : 0.08f, 0.0f, 1.0f);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setVelocityAlpha(float alpha)
{
    m_alphaV = std::clamp(std::isfinite(alpha) ? alpha : 0.5f, 0.0f, 1.0f);
    m_velFiltX.setAlpha(std::clamp(m_alphaV, 0.001f, 1.0f));
    m_velFiltY.setAlpha(std::clamp(m_alphaV, 0.001f, 1.0f));
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setVelocityDampingTds(float yawTdS, float pitchTdS)
{
    // Целевое время Kv/Kp, с; нечисловое/отрицательное значение = 0 (выкл.).
    m_targetTdYaw   = (std::isfinite(yawTdS)   && yawTdS   > 0.0f) ? std::min(yawTdS,   0.4f) : 0.0f;
    m_targetTdPitch = (std::isfinite(pitchTdS) && pitchTdS > 0.0f) ? std::min(pitchTdS, 0.4f) : 0.0f;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setSpeedSink(ITrackerSpeedSink *sink)
{
    m_pSpeedSink = sink;
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::setSlewLimit(float limit)
{
    if (!std::isfinite(limit)) return;
    const float v = std::clamp(std::fabs(limit), 1.0f, 200.0f);
    m_slewRate = v;
    // SlewRateLimiter не имеет сеттера — пересоздаём с новым лимитом.
    // Вызывается один раз при создании адаптера, так что состояние нулевое.
    // limit уже в °/с (конфиг TrackerControl.Slew_Limit); лимитер умножает
    // его на фактический dt в limit(target, dtS): 30 °/с → 0.6° за 20 мс.
    m_slewRateLimitterAlfa = std::make_unique<SlewRateLimiter>(v);
    m_slewRateLimitterBetta = std::make_unique<SlewRateLimiter>(v);
}
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::send_speed_to_gsp(float pitch, float yaw)
{
    //отправка скоростей на гироплатформу — через sink (GyroPlatformHandler)
    if (m_pSpeedSink)
        m_pSpeedSink->onTrackerSpeed(pitch, yaw);
} /* send_speed_to_gsp */
//-----------------------------------------------------------------------------------------------------------------
void TrackerAdapter::send_tracking_loss_to_gsp()
{
    // Отдельный канал: даже если sink применяет bias к обычной скорости,
    // на срыве захвата ГСП обязана получить 0/0 без всяких добавок.
    if (m_pSpeedSink)
        m_pSpeedSink->onTrackerLoss();
} /* send_tracking_loss_to_gsp */
