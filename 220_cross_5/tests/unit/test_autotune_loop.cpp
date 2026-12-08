// Воспроизведение проблемы на РЕАЛЬНОМ TrackerAdapter (white-box).
// Glue 1:1 как в GyroPlatformHandler::controlStep(): we build PldTrackerStatus
// из ошибки автотюнера, вызываем setTrackerStatusUpdate + step, ловим команду
// в sink и интегрируем её моделью ГСП.
//
// Если виртуальный контур едет К цели — тест проходит.
// Если уходит в ±180 и качается — тест это покажет.
#include "test_framework.h"
#include "white_box.hpp"
#include "auto_tuner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

namespace {

constexpr float kFovX = 41.7f;
constexpr float kFovY = 53.8f;
constexpr float kSize = 0.04f;

// Реальные коэффициенты демона (TrackerControl.TV.X/Y): Kp=5, Kd=0.5/0, outLim=30/20.
TrackerAdapter::ChannelsPidMultiplexors daemonMux()
{
    TrackerAdapter::ChannelsPidMultiplexors mux{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            mux.oneChannelK[ch].multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? kFovX : 10.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
                auto &m = mux.oneChannelK[ch].multiAxisK[f].oneAxisPIDFov[ax];
                m.kKp = m.kKi = m.kKd = m.kKiLim = 1.0f;
            }
        }
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
            auto &b = mux.oneChannelK[ch].basePidK[ax];
            b.Kp = 5.0f; b.Ki = 0.1f; b.Kd = (ax == 0) ? 0.5f : 0.0f;
            b.iLim = 5.0f; b.outLim = (ax == 0) ? 30.0f : 20.0f;
        }
    }
    return mux;
}

class Sink : public ITrackerSpeedSink {
public:
    float yaw = 0, pitch = 0;
    int calls = 0;
    std::vector<float> yawHistory;
    void onTrackerSpeed(float p, float y) override {
        pitch = p; yaw = y; ++calls; yawHistory.push_back(y);
    }
};

// Glue демона. applyFix=true — наша поправка rawDist = err/fov + 0.5 - size/2,
// false — старый код rawDist = err/fov.
void daemonGlue(TrackerAdapter &a, float errDeg, bool yawPhase, bool applyFix)
{
    TrackerAdapter::PldTrackerStatus st{};
    st.sizeX = st.sizeY = kSize;
    st.fov = kFovX; st.fovY = kFovY;
    st.curChannel = Channel::TV;
    if (applyFix) {
        st.distX = yawPhase ? (errDeg / kFovX + 0.5f - kSize / 2.0f) : 0.5f;
        st.distY = yawPhase ? 0.5f : (errDeg / kFovY + 0.5f - kSize / 2.0f);
    } else {
        st.distX = yawPhase ? (errDeg / kFovX) : 0.0f;
        st.distY = yawPhase ? 0.0f : (errDeg / kFovY);
    }
    a.setTrackerStatusUpdate(st);
    // Явный 20-мс такт: wall-clock dt в тесном цикле ушёл бы в 1 мс и
    // предел 10 °/с превратился бы в 0.01°/такт.
    a.stepWithPrediction(20.0f);
}

void runClosedLoop(TrackerAdapter &a, Sink &sink, bool applyFix,
                   float &outAngle, float &outMaxCmd, int ticks = 150)
{
    const float target = 5.0f;
    float angle = 0.0f;
    outMaxCmd = 0;
    for (int i = 0; i < ticks; ++i) {
        const float err = target - angle;
        daemonGlue(a, err, true, applyFix);   // шаг с явным 20-мс dt
        const float cmdToGsp = sink.yaw;   // onTrackerSpeed(yaw) → host.setControlSpeed(yaw,...)
        outMaxCmd = std::max(outMaxCmd, std::fabs(cmdToGsp));
        // ГСП: угол меняется с обратным знаком к команде (как в демоне).
        angle -= cmdToGsp * 0.02f;
    }
    outAngle = angle;
}

void test_real_adapter_old_glue_runs_away()
{
    auto mux = daemonMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    // Конфиг демона: useDtPid=true, useVelocityFF=true, eventDrivenStep=true.
    a.setUseDt(true); a.setUseVelocityFF(true); a.setEventDrivenStep(true);

    float angle = 0, maxCmd = 0;
    runClosedLoop(a, sink, false, angle, maxCmd);

    std::printf("  OLD glue: angle=%.2f maxCmd=%.2f (want ~5, bounded)\n", angle, maxCmd);
    // Старый glue едет НЕ в ту сторону: при цели +5° угол уходит в минус.
    // Именно этот знак и гонит платформу по кругу до ±180 в демоне.
    CHECK_TRUE(angle < -1.0f);
}

void test_real_adapter_fixed_glue_reaches_target()
{
    auto mux = daemonMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true); a.setUseVelocityFF(true); a.setEventDrivenStep(true);

    float angle = 0, maxCmd = 0;
    runClosedLoop(a, sink, true, angle, maxCmd);

    std::printf("  FIXED glue: angle=%.2f maxCmd=%.2f (want ~5)\n", angle, maxCmd);
    CHECK_NEAR(angle, 5.0, 1.5f);
    CHECK_TRUE(maxCmd <= 30.1f);
}

// Прямой шаг по ошибке (как в новом демоне) — тоже должен доезжать до цели.
void test_real_adapter_stepWithError_reaches_target()
{
    auto mux = daemonMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true); a.setUseVelocityFF(true); a.setEventDrivenStep(true);

    const float target = 5.0f;
    float angle = 0, maxCmd = 0;
    for (int i = 0; i < 150; ++i) {
        a.stepWithError(target - angle, 0.0f, 20.0f);
        maxCmd = std::max(maxCmd, std::fabs(sink.yaw));
        angle -= sink.yaw * 0.02f;
    }
    std::printf("  stepWithError: angle=%.2f maxCmd=%.2f (want ~5)\n", angle, maxCmd);
    CHECK_NEAR(angle, 5.0, 1.5f);
    CHECK_TRUE(maxCmd <= 30.1f);
}

// Точный порядок демона на КАЖДОМ такте autotune:
//   feed() → (gainsChanged?) resetControlState + setNewKoefs → stepWithError
void test_daemon_order()
{
    auto mux = daemonMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true); a.setUseVelocityFF(true); a.setEventDrivenStep(true);

    // Демон применяет Kp из settings: base 5, кандидат Kp 3/5/6.
    const float target = 5.0f;
    float angle = 0;
    bool resetOnce = false;
    for (int i = 0; i < 150; ++i) {
        // Как в controlStep: на первом такте нового шага — reset + новые Kp.
        if (!resetOnce) {
            a.resetControlState();
            auto m = mux;
            for (int ch = 0; ch < 2; ++ch)
                for (int ax = 0; ax < 2; ++ax)
                    m.oneChannelK[ch].basePidK[ax].Kp = 3.0f;
            a.setNewKoefs(m);
            resetOnce = true;
        }
        a.stepWithError(target - angle, 0.0f, 20.0f);
        angle -= sink.yaw * 0.02f;
    }
    std::printf("  daemon order: angle=%.2f cmd=%.2f (want ~5)\n", angle, sink.yaw);
    CHECK_NEAR(angle, 5.0, 1.5f);
}

// Воспроизведение старта с уже ушедшего угла (center=149, как в демоне).
void test_start_from_drifted_center()
{
    auto mux = daemonMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true); a.setUseVelocityFF(true); a.setEventDrivenStep(true);

    const float center = 149.0f;
    const float target = center + 5.0f;
    float angle = center;
    for (int i = 0; i < 150; ++i) {
        a.stepWithError(target - angle, 0.0f, 20.0f);
        angle -= sink.yaw * 0.02f;
    }
    std::printf("  drifted center: angle=%.2f (want %.2f) cmd=%.2f\n", angle, target, sink.yaw);
    CHECK_NEAR(angle, target, 2.0f);
}

// ═══════════════════════════════════════════════════════════════════════════
//  Оставшиеся расхождения контуров: stepWithError (старый автотюн) против
//  РЕАЛЬНОГО кадрового пути setTrackerStatusUpdate + step (как в трекинге).
//
//  При ВЫКЛЮЧЕННЫХ experimental-флагах (умолчание config.ini: Use_Dt_PID=false,
//  Use_Velocity_FF=false, Use_TwoDOF=false) step() идёт в legacyStep(), а
//  sendControl() и legacyStep() считают одинаковые коэффициенты и команду
//  (−PID(err) через slew). calc(err, dt) игнорирует dt при !useDt && !useTwoDof,
//  поэтому единственное расхождение — exp-фильтр 0.95 в calcAngles(), которого
//  нет у stepWithError (он ставит m_angErrors напрямую).
//  ★ На СВЕЖЕМ адаптере первый отсчёт фильтра проходит без сглаживания
//    (SimpleExponentialFilter::update: !initialized_ → measurement), поэтому
//    команды ОБОИХ путей должны совпадать с точностью до float.
//  ★ На ТЁПЛОМ фильтре difference = (1−0.95)·(prev−new) — чисто переходный
//    эффект, который и должен теперь видеть автотюнер (как рабочий контур).
// ═══════════════════════════════════════════════════════════════════════════

// Исправленная виртуальная конвенция кадра (та же, что в controlStep):
// rawDist = err/fov + 0.5 − size/2 ⇒ alfa = err (без −0.48·fov).
void frameStep(TrackerAdapter &a, float errYaw, float errPitch)
{
    TrackerAdapter::PldTrackerStatus st{};
    st.sizeX = st.sizeY = kSize;
    st.fov = kFovX; st.fovY = kFovY;
    st.curChannel = Channel::TV;
    st.distX = errYaw / kFovX + 0.5f - kSize / 2.0f;
    st.distY = errPitch / kFovY + 0.5f - kSize / 2.0f;
    a.setTrackerStatusUpdate(st);
    a.step();
}

void test_old_stepWithError_matches_real_frame_when_filter_fresh()
{
    auto mux = daemonMux();
    TrackerAdapter oldPath(mux), framePath(mux);   // флаги ВСЕ выключены (дефолт платы)
    Sink oldSink, frameSink;
    oldPath.setSpeedSink(&oldSink);
    framePath.setSpeedSink(&frameSink);
    oldPath.startTracking();
    framePath.startTracking();
    // Slew-лимит 10 °/с зажал бы обе команды до одного значения и спрятал
    // расхождение — ставим широкий, чтобы сравнивать именно выход PID.
    oldPath.setSlewLimit(100.0f);
    framePath.setSlewLimit(100.0f);
    oldPath.resetControlState();                    // сброс фильтра 0.95 (первый отсчёт пройдёт)
    framePath.resetControlState();

    // err = target − actual из motor-angle; инверсия знака сохранена как в демоне.
    const float errToYaw = -5.0f, errToPitch = -2.0f;
    oldPath.stepWithError(errToYaw, errToPitch, 20.0f);
    frameStep(framePath, errToYaw, errToPitch);

    std::printf("  fresh filter: old cmd=%.6f/%.6f frame cmd=%.6f/%.6f\n",
                oldSink.yaw, oldSink.pitch, frameSink.yaw, frameSink.pitch);
    CHECK_NEAR(frameSink.yaw,   oldSink.yaw,   1e-4f);
    CHECK_NEAR(frameSink.pitch, oldSink.pitch, 1e-4f);
    // Знак команды не изменился: err<0 → PID<0 → cmd = −PID > 0.
    CHECK_TRUE(oldSink.yaw > 0.0f);
    CHECK_TRUE(frameSink.yaw > 0.0f);
    // Нет смещения −0.48·fov: адаптер видит ровно инвертированную ошибку.
    // (legacyStep не заполняет diag — смотрим вход PID напрямую через white_box.)
    CHECK_NEAR(oldPath.m_angErrors.alfa,   errToYaw,   1e-4f);
    CHECK_NEAR(oldPath.m_angErrors.betta,  errToPitch, 1e-4f);
    CHECK_NEAR(framePath.m_angErrors.alfa, errToYaw,   1e-4f);
    CHECK_NEAR(framePath.m_angErrors.betta, errToPitch, 1e-4f);
}

// ═══════════════════════════════════════════════════════════════════════════
//  ЭКСПЕРИМЕНТ A (default OFF): экстраполяция STATUS-угла на момент такта.
//
//  Синтетика повторяет плату: STATUS-кадр каждые 16 мс приносит угол+скорость,
//  контур шагает каждые 20 мс. feed() видит либо сырой угол кадра (было), либо
//  φ̂ = φ_status + v·(now−t_status). На отрезке постоянной скорости оценка не
//  должна обгонять истинный угол (никакого «перелёта» от экстраполяции).
// ═══════════════════════════════════════════════════════════════════════════
void test_extrapolation_reduces_feed_error_on_16ms_stream()
{
    const int statusPeriodMs = 16;
    const int stepMs         = 20;
    const int ticks          = 60;              // 1.2 с
    const float speed        = 30.0f;           // °/с, постоянная
    const float leadDeg      = 0.2f;            // цель = текущий угол + 0.2°

    int64_t lastStatusMs = 0;
    bool statusValid = false;
    float rawAngle = 0.0f;
    int nextStatusMs = 0;
    double sumRaw = 0.0, sumExtrap = 0.0;
    double maxRaw = 0.0, maxExtrap = 0.0;
    double maxOvershoot = 0.0;

    for (int k = 1; k <= ticks; ++k) {
        const int64_t nowMs = static_cast<int64_t>(k) * stepMs;
        while (nextStatusMs <= nowMs) {
            rawAngle = speed * nextStatusMs / 1000.0f;
            lastStatusMs = nextStatusMs;
            statusValid = true;
            nextStatusMs += statusPeriodMs;
        }
        const float est = FeedbackAngleEstimator::at(
                    rawAngle, speed, lastStatusMs, nowMs, statusValid);
        const float trueAngle = speed * nowMs / 1000.0f;
        const float target = trueAngle + leadDeg;  // цель движется вместе с платформой
        const float errRaw  = target - rawAngle;
        const float errFeed = target - est;     // то, что увидит m_autotuner.feed()
        sumRaw    += std::fabs(errRaw);
        sumExtrap += std::fabs(errFeed);
        maxRaw    = std::max(maxRaw, static_cast<double>(std::fabs(errRaw)));
        maxExtrap = std::max(maxExtrap, static_cast<double>(std::fabs(errFeed)));
        maxOvershoot = std::max(maxOvershoot, static_cast<double>(est - trueAngle));
        // На постоянной скорости оценка лежит между сырым отсчётом и
        // истинным углом — экстраполяция НЕ перелетает цель сама по себе.
        CHECK_TRUE(est >= rawAngle - 1e-5f && est <= trueAngle + 1e-5f);
    }
    const double avgRaw = sumRaw / ticks, avgExtrap = sumExtrap / ticks;
    std::printf("  extrapolation: avg|err| raw=%.5f° extrap=%.5f° "
                "(−%.1f%%), max raw=%.5f° extrap=%.5f°, overshoot=%.6f°\n",
                avgRaw, avgExtrap, 100.0 * (1.0 - avgExtrap / avgRaw),
                maxRaw, maxExtrap, maxOvershoot);
    CHECK_TRUE(avgExtrap < avgRaw * 0.6);   // >40% меньше ошибки фидбека
    CHECK_TRUE(maxExtrap < maxRaw * 0.5);
    CHECK_TRUE(maxOvershoot <= 1e-5);
}

void test_extrapolation_guards_stale_and_nonfinite()
{
    const float raw = 3.0f, v = 10.0f;
    const int64_t now = 10000;
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now - 16, now, true), 3.16, 1e-4);
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now, now, true), raw, 1e-9);
    // Скорость из того же STATUS-кадра: старше 200 мс → сырой угол.
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now - 250, now, true), raw, 1e-9);
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now - 16, now, false), raw, 1e-9);
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now + 16, now, true), raw, 1e-9);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, nan, now - 16, now, true), raw, 1e-9);
    CHECK_TRUE(std::isnan(FeedbackAngleEstimator::at(nan, v, now - 16, now, true)));
    // 160 мс < 200 мс — гейт пропускает, но горизонт ограничен 100 мс.
    CHECK_NEAR(FeedbackAngleEstimator::at(raw, v, now - 160, now, true), 4.0, 1e-4);
}

// ═══════════════════════════════════════════════════════════════════════════
//  ЭКСПЕРИМЕНТ B (default OFF): FF на исправленном виртуальном кадре.
//  stepWithError(..., suppressFf=false) кормит оценку скорости производной
//  поданной ошибки (alfa == err), не трогая знаковую логику кадра.
// ═══════════════════════════════════════════════════════════════════════════
struct FfLoopRes
{
    float finalErr = 0.0f;
    double iae = 0.0;
    int settleTick = -1;      // первый из 10 тактов в полосе 0.4°
    std::vector<float> cmd;
};

TrackerAdapter::ChannelsPidMultiplexors candidateMux()
{
    auto m = daemonMux();
    // Кандидат из sweeps: Kp=3, Kd=0.5 по курсу (не «чинить» чatter Kp=5).
    for (int ch = 0; ch < 2; ++ch)
        m.oneChannelK[ch].basePidK[0].Kp = 3.0f;
    return m;
}

FfLoopRes runFfStep(bool useFf, float tLeadS)
{
    const auto mux = candidateMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true);
    a.setUseVelocityFF(useFf);
    a.setKff(1.0f);
    a.setTLead(tLeadS);
    // Проверяем опережение FF, а не предел ГСП: при 10 °/с (0.2°/такт)
    // обе команды упираются в slew и добавка не видна.
    a.setSlewLimit(200.0f);
    a.resetControlState();

    const float target = 5.0f;
    float angle = 0.0f;
    int dwell = 0;
    FfLoopRes r;
    for (int k = 0; k < 150; ++k) {
        const float err = target - angle;   // исправленный виртуальный кадр
        a.stepWithError(err, 0.0f, 20.0f, !useFf);
        r.cmd.push_back(sink.yaw);
        r.iae += std::fabs(err) * 0.02;
        angle -= sink.yaw * 0.02f;          // знак модели ГСП как в демоне
        if (std::fabs(target - angle) <= 0.4f) {
            if (++dwell == 10 && r.settleTick < 0)
                r.settleTick = k - 9;
        } else {
            dwell = 0;
        }
    }
    r.finalErr = target - angle;
    return r;
}

void test_autotune_ff_leads_and_settles_no_worse()
{
    const FfLoopRes noFf = runFfStep(false, 0.04f);
    const FfLoopRes withFf = runFfStep(true, 0.04f);
    std::printf("  FF step: cmd@4 no=%.4f ff=%.4f (lead %+.4f); "
                "final|e| no=%.4f ff=%.4f; settle no=%d ff=%d; "
                "IAE no=%.4f ff=%.4f\n",
                noFf.cmd[4], withFf.cmd[4], withFf.cmd[4] - noFf.cmd[4],
                std::fabs(noFf.finalErr), std::fabs(withFf.finalErr),
                noFf.settleTick, withFf.settleTick, noFf.iae, withFf.iae);
    // Во время движения к цели ошибка убывает → v̂ < 0 → FF заблаговременно
    // меняет команду в сторону движения (в знаковой конвенции теста — больше).
    // Per-apparatus 30 °/s slew (here 200 for visibility) saturates the first
    // ticks; the FF lead is measured at tick 4 once the ramp is over (~+0.29 °/s).
    CHECK_TRUE(withFf.cmd[4] > noFf.cmd[4] + 0.1f);
    // Сходимость не ухудшается: тот же момент входа в полосу (±1 такт) и
    // конечная ошибка в пределах 0.02°; IAE не растёт более чем на 5%.
    CHECK_TRUE(std::fabs(withFf.finalErr) <= std::fabs(noFf.finalErr) + 0.02f);
    CHECK_TRUE(withFf.settleTick <= noFf.settleTick + 1);
    CHECK_TRUE(withFf.iae <= noFf.iae * 1.05);
}

// Подвижная цель (синус 5°, 0.5 Гц) — там FF традиционно опережает ошибку:
// avg/max|err| с FF должны быть НЕ ХУЖЕ, чем без FF, на одной и той же цели.
struct FfSinRes { double avgAbsErr = 0.0, maxAbsErr = 0.0; };

FfSinRes runFfSine(bool useFf)
{
    const auto mux = candidateMux();
    TrackerAdapter a(mux);
    Sink sink; a.setSpeedSink(&sink);
    a.startTracking();
    a.setUseDt(true);
    a.setUseVelocityFF(useFf);
    a.setKff(1.0f);
    a.setTLead(0.08f);
    a.setSlewLimit(100.0f);
    a.resetControlState();

    float angle = 0.0f, rate = 0.0f;
    const float aGsp = std::exp(-0.02f / 0.02f);
    FfSinRes r;
    int steady = 0;
    for (int k = 0; k < 400; ++k) {
        const float target = 5.0f * std::sin(2.0f * 3.14159265f * 0.5f * (k * 0.02f));
        const float err = target - angle;
        a.stepWithError(err, 0.0f, 20.0f, !useFf);
        rate = -sink.yaw + (rate + sink.yaw) * aGsp;
        angle += rate * 0.02f;
        if (k >= 100) {
            r.avgAbsErr += std::fabs(target - angle);
            r.maxAbsErr = std::max(r.maxAbsErr, static_cast<double>(std::fabs(target - angle)));
            ++steady;
        }
    }
    r.avgAbsErr /= steady;
    return r;
}

void test_autotune_ff_no_worse_on_moving_target()
{
    const FfSinRes noFf = runFfSine(false);
    const FfSinRes withFf = runFfSine(true);
    std::printf("  FF sine: avg|e| no=%.4f ff=%.4f (%.1f%%), "
                "max|e| no=%.4f ff=%.4f (%.1f%%)\n",
                noFf.avgAbsErr, withFf.avgAbsErr,
                100.0 * (withFf.avgAbsErr / noFf.avgAbsErr - 1.0),
                noFf.maxAbsErr, withFf.maxAbsErr,
                100.0 * (withFf.maxAbsErr / noFf.maxAbsErr - 1.0));
    CHECK_TRUE(withFf.avgAbsErr <= noFf.avgAbsErr);
    CHECK_TRUE(withFf.maxAbsErr <= noFf.maxAbsErr);
}

void test_warm_filter_difference_is_transient_only()
{
    auto mux = daemonMux();
    TrackerAdapter oldPath(mux), framePath(mux);
    Sink oldSink, frameSink;
    oldPath.setSpeedSink(&oldSink);
    framePath.setSpeedSink(&frameSink);
    oldPath.startTracking();
    framePath.startTracking();
    // 100 °/с = 2°/такт всё ещё обрезает команды; максимум сеттера
    // 200 °/с = 4°/такт оставляет переходный член фильтра видимым.
    oldPath.setSlewLimit(200.0f);
    framePath.setSlewLimit(200.0f);
    oldPath.resetControlState();
    framePath.resetControlState();

    // Такт 1: первый отсчёт — фильтр ещё не инициализирован, команды равны.
    const float firstYaw = 0.3f;
    oldPath.stepWithError(firstYaw, 0.0f, 20.0f);
    frameStep(framePath, firstYaw, 0.0f);
    const float cmd1old = oldSink.yaw, cmd1frame = frameSink.yaw;
    std::printf("  warm filter tick1: old=%.4f frame=%.4f\n", cmd1old, cmd1frame);
    CHECK_NEAR(cmd1frame, cmd1old, 1e-4f);

    // Такт 2: ошибка сменилась. stepWithError видит −1 сразу; кадровый путь
    // видит 0.95·(−1) + 0.05·(+2) = −0.85 → команда отличается ровно на
    // переходный член фильтра. Знак команды при этом тот же.
    // (Ошибки малые: ни PID, ни лимит 4°/такт не срезают эту разницу.)
    const float secondYaw = -0.3f;
    oldPath.stepWithError(secondYaw, 0.0f, 20.0f);
    frameStep(framePath, secondYaw, 0.0f);
    const float cmd2old = oldSink.yaw, cmd2frame = frameSink.yaw;
    std::printf("  warm filter tick2: old=%.4f frame=%.4f (filtered err %.4f)\n",
                cmd2old, cmd2frame, framePath.m_angErrors.alfa);
    CHECK_NEAR(oldPath.m_angErrors.alfa, secondYaw, 1e-4f);
    CHECK_NEAR(framePath.m_angErrors.alfa, 0.95f * secondYaw + 0.05f * firstYaw, 1e-3f);
    CHECK_TRUE(std::fabs(cmd2old - cmd2frame) > 0.1f);   // расхождение есть
    CHECK_TRUE(cmd2old > 0.0f && cmd2frame > 0.0f);      // но знак тот же

    // Такты 3..14: ошибка меняется на ~−1 (лёгкий dither, чтобы кадр был fresh).
    // Вклад прежнего отсчёта убывает как 0.05^n → команды снова совпадают.
    for (int i = 0; i < 12; ++i) {
        const float e = secondYaw - 0.001f * (i + 1);
        oldPath.stepWithError(e, 0.0f, 20.0f);
        frameStep(framePath, e, 0.0f);
    }
    std::printf("  warm filter settled: old=%.4f frame=%.4f\n", oldSink.yaw, frameSink.yaw);
    CHECK_NEAR(frameSink.yaw, oldSink.yaw, 0.5f);
}

} // namespace

int main()
{
    RUN(test_real_adapter_old_glue_runs_away);
    RUN(test_real_adapter_fixed_glue_reaches_target);
    RUN(test_real_adapter_stepWithError_reaches_target);
    RUN(test_daemon_order);
    RUN(test_start_from_drifted_center);
    RUN(test_old_stepWithError_matches_real_frame_when_filter_fresh);
    RUN(test_warm_filter_difference_is_transient_only);
    // Гейтованные эксперименты (по умолчанию ВЫКЛЮЧЕНЫ в проде).
    RUN(test_extrapolation_reduces_feed_error_on_16ms_stream);
    RUN(test_extrapolation_guards_stale_and_nonfinite);
    RUN(test_autotune_ff_leads_and_settles_no_worse);
    RUN(test_autotune_ff_no_worse_on_moving_target);
    REPORT_AND_RETURN();
}
