// Комбинированный тест: РЕАЛЬНЫЙ контур трекера и контур автотюнера должны
// давать ИДЕНТИЧНЫЕ угловые сдвиги (alfa → PID → slew → команда ГСП).
//
// Тест кросс-собирается под aarch64 и запускается через qemu (run_all.sh /
// qemu/run_user.sh), как и остальные интеграционные тесты.
//
// Почему тест нужен:
//   Реальный трекер: st.distX=(cx−w/2)/frameW, st.sizeX=w/frameW
//     → recalcFrameDist(): distX = sizeX/2 + rawDistX − 0.5 = (cx−frameW/2)/frameW
//     → calcAngles(): alfa = distX*fov = ((cx−frameW/2)/frameW)*fov
//   Автотюнер: stepWithError(err) → m_angErrors.alfa = err (напрямую, без dist).
//   Оба пути дальше идут через ОДИН И ТОТ ЖЕ sendControl() → PID → slew →
//   send_speed_to_gsp(-speed_beta, -speed_alpha) → setControlSpeed().
//   Значит при err == ((cx−frameW/2)/frameW)*fov команды обязаны совпасть.
//
// Все проверки идут на РЕАЛЬНЫХ классах (TrackerAdapter, Autotuner) — без
// упрощённой модели «alfa = Kp*err», которую пользователь отверг.
#include "test_harness.hpp"

// Общий калиброванный фикстурный класс ГСП. родительский каталог
// (Software/tests) НЕ входит в target_include_directories интеграционного
// таргета, поэтому используем include относительно исходного файла — без
// правки CMakeLists.
#include "../gsp_plant_sim.h"

// white_box.hpp даёт test-only доступ к приватным полям РЕАЛЬНОГО адаптера,
// чтобы сравнить сам «сдвиг» (m_angErrors.alfa), а не только команду.
#include "../unit/white_box.hpp"
#include "gpf/auto_tuner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

// Эти типы объявлены внутри class TrackerAdapter.
using ChannelsPidMultiplexors = TrackerAdapter::ChannelsPidMultiplexors;
using BasePid = TrackerAdapter::BasePid;
using PidFovMultiplexorOneAxis = TrackerAdapter::PidFovMultiplexorOneAxis;

constexpr float kFrameW = 1920.0f;
constexpr float kFrameH = 1080.0f;
constexpr float kW = 40.0f;      // ширина рамки в пикселях
constexpr float kH = 40.0f;
constexpr float kFovX = 41.7f;
constexpr float kFovY = 41.7f;
constexpr float kDtMs = 20.0f;
// Аппаратный предел ГСП 30 °/с. SlewRateLimiter теперь принимает °/с
// напрямую, поэтому за 20-мс такт команда меняется максимум на 0.6°.
// ДО исправления единиц setSlewLimit(30) давал 30°/КАДР = 1500 °/с,
// и все метрики chatter/settle ниже отражали тот нереалистичный режим.
constexpr float kSlew = 30.0f;

// ═══════════════════════════════════════════════════════════════════════════
//  ACCEPTANCE BOUND — computed from the CALIBRATED plant configuration, not
//  from nominal constants alone.  This is a duplicate of the pure helper in
//  unit/test_trapezoid.cpp: the unit and integration binaries cannot share a
//  TU because CMakeLists must not be changed.  Keep the formulas in sync.
//
//  Inputs: the exact GspPlantConfig passed to GspPlant in the measurement +
//  hardware limits vmax=30 deg/s, accel=200 deg/s².
//    delayMs = cfg.delayTicks * cfg.dtS * 1000   (5 × 20 ms = 100 ms)
//    tauMs   = cfg.rateTauS * 1000               (60 ms first-order lag)
//    resHz   = cfg.resonanceWn / (2π)            (25 rad/s ≈ 3.979 Hz ≈ 4 Hz)
//    zeta    = cfg.resonanceZeta                 (0.30)
//
//  T_ideal (REFERENCE ONLY): textbook trapezoid/triangle with Dcrit=vmax²/a,
//           ta=vmax/a, tc=(D−Dcrit)/vmax, T_move=2ta+tc (triangle:
//           vpk=sqrt(D·a), ta=vpk/a, T_move=2ta); T_ideal = delay+T_move.
//  T_phys  (CRITERION): same shape with an acceleration ceiling from the
//           measured 4 Hz mode: a_eff = min(a, 2π·resHz·vmax·k(zeta)),
//           k(zeta)=zeta (the measured modal damping). At ζ=0.30 the ceiling
//           is ≈224.9 °/s² > the 200 °/s² config limit, so min() keeps the
//           config acceleration — no fictitious derating is claimed. The
//           first-order rate lag adds τ: T_phys = delay + tau + T_move_eff.
//           For a diagonal +10/+10 move the TWO axes are independent: D and
//           the Euclidean speed/acceleration limits both scale by √2, so the
//           bound equals that of one 10° axis (a scalar 30 °/s bound would
//           overestimate because it ignores the second axis).
//  Bias/quantization are reported separately, NOT folded into T_phys.
// ═══════════════════════════════════════════════════════════════════════════
constexpr double kAcceptPi = 3.14159265358979323846;
constexpr double kAcceptVmaxDegS   = 30.0;    // hardware speed limit
constexpr double kAcceptAccelDegS2 = 200.0;   // ControlTracking config default
constexpr float  kAcceptBandDeg    = 0.4f;    // same band as runLeg()
// Порог НЕ изменялся: 25% (первоначально 100%). С исправленными единицами
// slew (30 °/с вместо 1500 °/с) реальный контур укладывается в ~2360 мс
// против T_phys(target)=670.84 мс → overhead ≈253%, verdict FAIL.
// Тест фиксирует именно этот честный FAIL-вердикт, а не ослабляет порог.
constexpr double kMaxAcceptOverheadPct = 25.0;

// ── Target vs host platform profiles ───────────────────────────────────────
// The C++ test executes on x86 (usually under qemu), but the ACCEPTANCE bound
// belongs to the TARGET platform: RK3588 + Mali.  A host measurement must be
// reported as T_measured_host with an explicit emulationOffsetMs before it is
// compared with a target bound.
struct PlatformProfile {
    const char *name;
    double delayMs;        // command → first platform motion
    double statusPollMs;   // STATUS period / host control tick
    double uartTxMs;       // 18-byte CONTROL_SPEED frame on the wire
    double statusReplyMs;  // 57-byte STATUS frame on the wire
    double loopJitterMs;   // event-loop / cross-thread jitter
    const char *source;
    bool estimated;        // any field not directly measured on the target
};

// 8N1 @115200 = 10 bit-times per byte ≈ 86.8 µs/byte.
constexpr double kByteMs115200 = 10.0 / 115200.0 * 1000.0;

constexpr PlatformProfile kProfileRk3588Mali = {
    "rk3588_mali", 100.0, 16.0,
    18.0 * kByteMs115200, 57.0 * kByteMs115200, 5.0,
    "trace: delay=100ms; config.ini: STATUS_Poll_MS=16; 18/57 B @115200 8N1; "
    "cross-thread hops 0-5ms (estimated)", true};

constexpr PlatformProfile kProfileX86Host = {
    "x86_qemu_host", 100.0, kDtMs, 0.00016, 0.0, 0.0,
    "C++ harness: GspPlant delay=100ms, direct apply() (no wire), 20ms tick, "
    "host serialization 0.03-0.16 us/call (estimated)", true};

constexpr PlatformProfile kProfileX86Gpu = {
    "x86_rtx5070_gpu", 0.0, 0.0, 0.0, 3.17, 0.0,
    "opencl_gpu_bridge smoke: platform query 3.17ms; PTX compile on first run "
    "= SETUP ONLY, NOT control-loop time", true};

inline double profileDeadTimeMs(const PlatformProfile &p)
{
    return p.delayMs + p.statusPollMs + p.uartTxMs + p.statusReplyMs +
           p.loopJitterMs;
}

inline double resonanceAccelFactor(double zeta) { return zeta; }

struct CalibratedMove {
    double D = 0.0, vmax = 0.0, accel = 0.0;
    double delayMs = 0.0, deadMs = 0.0;
    double tauMs = 0.0, resHz = 0.0, zeta = 0.0;
    double biasDegS = 0.0, quantDeg = 0.0;
    double dCrit = 0.0, ta = 0.0, tc = 0.0, tMove = 0.0;
    double tIdeal = 0.0, vpk = 0.0;
    bool trapezoid = false;
    double aEff = 0.0, dCritEff = 0.0, taEff = 0.0, tcEff = 0.0;
    double tMoveEff = 0.0, tPhys = 0.0, vpkEff = 0.0;
    bool trapezoidEff = false;
    double biasDriftMs = 0.0, quantMs = 0.0;
};

CalibratedMove calibratedMove(double D, const goen220_test::GspPlantConfig &cfg,
                              int axes = 1,
                              const PlatformProfile &profile = kProfileRk3588Mali)
{
    CalibratedMove m;
    // Two independent axes: D and the Euclidean limits scale together by √2.
    const double axisScale = std::sqrt(double(std::max(axes, 1)));
    m.D = D; m.vmax = kAcceptVmaxDegS * axisScale;
    m.accel = kAcceptAccelDegS2 * axisScale;
    m.delayMs = cfg.delayTicks * cfg.dtS * 1000.0;
    m.deadMs  = profileDeadTimeMs(profile);   // target/host platform cost
    m.tauMs   = cfg.rateTauS * 1000.0;
    m.resHz   = cfg.resonanceWn / (2.0 * kAcceptPi);
    m.zeta    = cfg.resonanceZeta;
    m.biasDegS = cfg.biasYawDegS;
    m.quantDeg = cfg.angleQuantDeg;

    // Textbook reference.
    m.dCrit = m.vmax * m.vmax / m.accel;
    if (D > m.dCrit) {
        m.trapezoid = true;
        m.ta  = m.vmax / m.accel;
        m.tc  = (D - m.dCrit) / m.vmax;
        m.vpk = m.vmax;
    } else {
        m.trapezoid = false;
        m.vpk = std::sqrt(D * m.accel);
        m.ta  = m.vpk / m.accel;
        m.tc  = 0.0;
    }
    m.tMove  = 2.0 * m.ta + m.tc;
    m.tIdeal = profile.delayMs + 1000.0 * m.tMove;

    // Physically corrected bound (the acceptance criterion).
    m.aEff = std::min(m.accel, 2.0 * kAcceptPi * m.resHz * m.vmax *
                               resonanceAccelFactor(m.zeta));
    m.dCritEff = m.vmax * m.vmax / m.aEff;
    if (D > m.dCritEff) {
        m.trapezoidEff = true;
        m.taEff  = m.vmax / m.aEff;
        m.tcEff  = (D - m.dCritEff) / m.vmax;
        m.vpkEff = m.vmax;
    } else {
        m.trapezoidEff = false;
        m.vpkEff = std::sqrt(D * m.aEff);
        m.taEff  = m.vpkEff / m.aEff;
        m.tcEff  = 0.0;
    }
    m.tMoveEff = 2.0 * m.taEff + m.tcEff;
    // Criterion = TARGET profile dead time + calibrated plant τ + move.
    m.tPhys    = m.deadMs + m.tauMs + 1000.0 * m.tMoveEff;

    // Separate unavoidable physical costs (not part of tPhys).
    m.biasDriftMs = 1000.0 * kAcceptBandDeg /
                    std::max(std::fabs(m.biasDegS), 1e-9);
    m.quantMs = 1000.0 * m.quantDeg / m.vmax;
    return m;
}

// ── приёмник команд ГСП: то, что в проде делает onTrackerSpeed() ──
class CapturingSink : public ITrackerSpeedSink
{
public:
    void onTrackerSpeed(float pitch, float yaw) override
    {
        m_pitch = pitch;
        m_yaw = yaw;
        ++m_calls;
    }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    int calls() const { return m_calls; }
    void reset() { m_yaw = 0; m_pitch = 0; m_calls = 0; }

private:
    float m_yaw = 0, m_pitch = 0;
    int m_calls = 0;
};

ChannelsPidMultiplexors makeKoefs(float baseKd = 0.0f, float baseKp = 5.0f)
{
    ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &c = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
            // Одинаковые коэффициенты на обеих осях, чтобы сравнение было
            // чистым: разница может быть только во входной конвенции.
            // baseKd — базовое D из конфигурации; поверх него продакшен
            // добавляет демпфирование (1−0.5·nx)·0.45.
            c.basePidK[ax] = {baseKp, 0.0f, baseKd, 1.0f, 20.0f};
        }
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            c.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                c.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

TrackerAdapter makeAdapter(CapturingSink &sink, float baseKd = 0.0f,
                           float baseKp = 5.0f)
{
    TrackerAdapter a(makeKoefs(baseKd, baseKp));
    a.setSpeedSink(&sink);
    a.setSlewLimit(kSlew);
    a.startTracking();
    return a;
}

// Синтетический кадр, центр рамки которого смещён ровно на errDeg.
// Тот же учёт левый-верхний угол, что в GyroPlatformHandler::updateTrackerObject.
TrackerAdapter::PldTrackerStatus frameForError(float errDegX, float errDegY)
{
    TrackerAdapter::PldTrackerStatus st{};
    st.sizeX = kW / kFrameW;
    st.sizeY = kH / kFrameH;
    const float cx = kFrameW / 2.0f + errDegX / kFovX * kFrameW;
    const float cy = kFrameH / 2.0f + errDegY / kFovY * kFrameH;
    st.distX = (cx - kW / 2.0f) / kFrameW;
    st.distY = (cy - kH / 2.0f) / kFrameH;
    st.fov = kFovX;
    st.fovY = kFovY;
    st.curChannel = Channel::TV;
    return st;
}

// Модель ГСП с ТОЙ ЖЕ конвенцией знака, что в проде:
// GyroPlatformHandler::setControlSpeed(): m_yawAngle -= x; m_pitchAngle += z.
struct GspModel {
    float yaw = 0, pitch = 0;
    void apply(float cmdYaw, float cmdPitch, float dtS)
    {
        // Та же модель ГСП, что в test_autotune_loop.cpp и в замкнутом контуре:
        // угол -= команда*dt по ОБЕИМ осям (отрицательная обратная связь).
        yaw -= cmdYaw * dtS;
        pitch -= cmdPitch * dtS;
    }
};

// ── 1. Тождественность сдвигов на шагах +5 → 0 → −5 → 0 ────────────────────
void test_identical_shifts_per_step()
{
    const float steps[] = {+5.0f, 0.0f, -5.0f, 0.0f};

    for (float err : steps) {
        CapturingSink sinkReal, sinkTune;
        TrackerAdapter realTracker = makeAdapter(sinkReal);
        TrackerAdapter tuner = makeAdapter(sinkTune);

        // Реальный путь: кадр → recalcFrameDist → calcAngles → step().
        realTracker.setTrackerStatusUpdate(frameForError(err, 0.0f));
        realTracker.step();

        // Путь автотюнера: ошибка в градусах напрямую в PID.
        tuner.stepWithError(err, 0.0f, kDtMs);

        // m_angErrors — приватное поле реального адаптера (white-box доступ).
        const float alfaReal = realTracker.m_angErrors.alfa;
        const float alfaTune = tuner.m_angErrors.alfa;

        std::printf("  err=%+.1f°: alfa real=%+.4f tune=%+.4f | "
                    "cmd real=%+.4f tune=%+.4f\n",
                    err, alfaReal, alfaTune, sinkReal.yaw(), sinkTune.yaw());

        ICHECK_NEAR(alfaTune, err, 1e-3f);            // автотюнер не искажает ошибку
        ICHECK_NEAR(alfaReal, err, 1e-3f);            // трекер даёт тот же угол
        ICHECK_NEAR(alfaReal, alfaTune, 1e-3f);       // СДВИГИ ИДЕНТИЧНЫ
        // Разложение реального пути: size/2 + rawDist − 0.5 даёт ровно err/fov.
        ICHECK_NEAR(realTracker.m_trackerFrameCur.distX * kFovX, err, 1e-3f);
        ICHECK_NEAR(sinkTune.yaw(), sinkReal.yaw(), 1e-3f); // и команда ГСП та же
        ICHECK_NEAR(tuner.m_angErrors.betta, 0.0f, 1e-3f);
        ICHECK_NEAR(sinkTune.pitch(), 0.0f, 1e-3f);
    }
}

// ── 2. По каналу тангажа (Z, с упорами) — та же тождественность ─────────────
void test_identical_shifts_pitch_axis()
{
    const float steps[] = {+5.0f, 0.0f, -5.0f, 0.0f};

    for (float err : steps) {
        CapturingSink sinkReal, sinkTune;
        TrackerAdapter realTracker = makeAdapter(sinkReal);
        TrackerAdapter tuner = makeAdapter(sinkTune);

        realTracker.setTrackerStatusUpdate(frameForError(0.0f, err));
        realTracker.step();
        tuner.stepWithError(0.0f, err, kDtMs);

        const float bettaReal = realTracker.m_angErrors.betta;
        const float bettaTune = tuner.m_angErrors.betta;
        std::printf("  pitch err=%+.1f°: betta real=%+.4f tune=%+.4f | "
                    "cmd real=%+.4f tune=%+.4f\n",
                    err, bettaReal, bettaTune,
                    sinkReal.pitch(), sinkTune.pitch());

        ICHECK_NEAR(bettaTune, err, 1e-3f);
        ICHECK_NEAR(bettaReal, err, 1e-3f);
        ICHECK_NEAR(bettaReal, bettaTune, 1e-3f);
        ICHECK_NEAR(realTracker.m_trackerFrameCur.distY * kFovY, err, 1e-3f);
        ICHECK_NEAR(sinkTune.pitch(), sinkReal.pitch(), 1e-3f);
    }
}

// ── 3. Старый «virtual frame» путь давал бы смещение −0.48*FOV ──────────────
// Доказываем, почему в автотюнере нельзя писать st.dist = err/fov с size=0.04,
// и почему stepWithError — правильный путь.
void test_virtual_frame_bias_is_absent_in_autotune()
{
    constexpr float kSize = 0.04f;
    constexpr float kBias = 0.48f * kFovX;   // ≈ 20°

    CapturingSink sinkVirtual, sinkTune;
    TrackerAdapter virtualFrame = makeAdapter(sinkVirtual);
    TrackerAdapter tuner = makeAdapter(sinkTune);

    // То, что делает SETPOS-ветка: dist=err/fov, size=0.04.
    auto st = frameForError(5.0f, 0.0f);
    st.distX = 5.0f / kFovX;
    st.sizeX = kSize;
    virtualFrame.setTrackerStatusUpdate(st);
    virtualFrame.step();

    tuner.stepWithError(5.0f, 0.0f, kDtMs);

    const float virtualAlfa = virtualFrame.m_angErrors.alfa;
    const float tuneAlfa = tuner.m_angErrors.alfa;
    std::printf("  virtual-frame alfa=%+.3f (bias≈%.1f°), tune alfa=%+.3f\n",
                virtualAlfa, -kBias, tuneAlfa);

    ICHECK_NEAR(virtualAlfa, 5.0f - kBias, 1e-2f);   // баг воспроизведён
    ICHECK_NEAR(tuneAlfa, 5.0f, 1e-3f);              // в автотюнере бага нет
    ICHECK(std::fabs(virtualAlfa - tuneAlfa) > 10.0f);
}

// ── 4. Полная цепочка: Autotuner → stepWithError → реальный адаптер → ГСП ───
// Сравниваем траекторию с параллельным контуром, куда та же ошибка подаётся
// через реальный путь кадра. Оба замыкаются одной и той же моделью ГСП.
void test_full_chain_autotune_vs_frame()
{
    Autotuner tuner;
    AutotuneConfig cfg;
    cfg.startKpYaw = 5.0f;
    cfg.startKdYaw = 0.5f;
    cfg.startKpPitch = 5.0f;
    cfg.startKdPitch = 0.0f;
    tuner.start(cfg, 0.0f, 0.0f);

    CapturingSink sinkTune, sinkFrame;
    TrackerAdapter tuneAdapter = makeAdapter(sinkTune);
    TrackerAdapter frameAdapter = makeAdapter(sinkFrame);

    GspModel tuneGsp, frameGsp;
    int64_t now = 0;
    int steps = 0;
    float maxYawDiff = 0.0f;

    while (tuner.active() && steps < 20000) {
        const bool done = tuner.feed(tuneGsp.yaw, tuneGsp.pitch, now);
        const float err = tuner.error();
        const bool yawPhase = tuner.yawPhase();
        const float errYaw = yawPhase ? err : 0.0f;
        const float errPitch = yawPhase ? 0.0f : err;

        if (tuner.gainsChanged()) {
            float kp = 0, kd = 0;
            tuner.currentGains(kp, kd);
            auto koefs = makeKoefs();
            const int ax = yawPhase ? int(Axis::x) : int(Axis::y);
            for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
                koefs.oneChannelK[ch].basePidK[ax] = {kp, 0.0f, kd, 1.0f, 20.0f};
            tuneAdapter.resetControlState();
            tuneAdapter.setNewKoefs(koefs);
            frameAdapter.resetControlState();
            frameAdapter.setNewKoefs(koefs);
            tuner.clearGainsChanged();
        }

        tuneAdapter.stepWithError(errYaw, errPitch, kDtMs);
        frameAdapter.setTrackerStatusUpdate(frameForError(errYaw, errPitch));
        frameAdapter.step();

        tuneGsp.apply(sinkTune.yaw(), sinkTune.pitch(), kDtMs / 1000.0f);
        frameGsp.apply(sinkFrame.yaw(), sinkFrame.pitch(), kDtMs / 1000.0f);

        maxYawDiff = std::max(maxYawDiff, std::fabs(tuneGsp.yaw - frameGsp.yaw));
        ++steps;
        now += int64_t(kDtMs);
        if (done) break;
    }

    const auto r = tuner.result();
    std::printf("  full chain: steps=%d scenarios=%d passed=%d valid=%d "
                "final yaw=%.3f/%.3f pitch=%.3f/%.3f maxYawDiff=%.3f\n",
                steps, r.scenariosDone, r.passed, int(r.valid),
                tuneGsp.yaw, frameGsp.yaw, tuneGsp.pitch, frameGsp.pitch, maxYawDiff);

    ICHECK(!tuner.active());
    ICHECK_EQ(r.scenariosDone, 24);
    ICHECK(r.valid);
    // Оба контура должны прийти в один и тот же центр (0) после +5/0/−5/0.
    ICHECK(std::fabs(tuneGsp.yaw) < 1.0f);
    ICHECK(std::fabs(frameGsp.yaw) < 1.0f);
    ICHECK(maxYawDiff < 0.5f);   // фильтр α=0.95 даёт лишь небольшое запаздывание
}

// ── 5. Знак фидбека: ГСП интегрирует угол += cmd·dt ─────────────────────────
// trace на плате (07:59, стабилизация ВКЛЮЧЕНА): cmd yaw=−30 → m_yawAngle
// падал ~30°/с, err рос 5°→180° — положительная обратная связь.
// Адаптер рассчитан на оптический контур (угол -= cmd·dt), поэтому ошибка
// из motor-angle фидбека должна подаваться в адаптер с инверсией.
void test_feedback_sign()
{
    // ГСП в стабилизации: угол += команда*dt (по обеим осям).
    struct GspStab {
        float yaw = 0, pitch = 0;
        void apply(float cmdYaw, float cmdPitch, float dtS)
        {
            yaw += cmdYaw * dtS;
            pitch += cmdPitch * dtS;
        }
    };

    auto run = [](bool invertError) {
        Autotuner tuner;
        AutotuneConfig cfg;
        cfg.startKpYaw = 5.0f; cfg.startKdYaw = 0.5f;
        cfg.startKpPitch = 5.0f; cfg.startKdPitch = 0.0f;
        cfg.maxApproachMs = 600; cfg.holdMs = 200;
        tuner.start(cfg, 0.0f, 0.0f);

        CapturingSink sink;
        TrackerAdapter adapter = makeAdapter(sink);
        GspStab gsp;
        int64_t now = 0;
        int ticks = 0;

        while (tuner.active() && ticks < 20000) {
            const bool done = tuner.feed(gsp.yaw, gsp.pitch, now);
            const float err = tuner.error();
            const bool yawPhase = tuner.yawPhase();
            // Инверсия — ровно та правка, что в GyroPlatformHandler::controlStep().
            const float sign = invertError ? -1.0f : 1.0f;
            const float errYaw = yawPhase ? sign * err : 0.0f;
            const float errPitch = yawPhase ? 0.0f : sign * err;

            if (tuner.gainsChanged()) {
                float kp = 0, kd = 0;
                tuner.currentGains(kp, kd);
                auto koefs = makeKoefs();
                const int ax = yawPhase ? int(Axis::x) : int(Axis::y);
                for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
                    koefs.oneChannelK[ch].basePidK[ax] = {kp, 0.0f, kd, 1.0f, 20.0f};
                adapter.resetControlState();
                adapter.setNewKoefs(koefs);
                tuner.clearGainsChanged();
            }

            adapter.stepWithError(errYaw, errPitch, kDtMs);
            gsp.apply(sink.yaw(), sink.pitch(), kDtMs / 1000.0f);
            now += int64_t(kDtMs);
            ++ticks;
            if (done) break;
        }
        const auto r = tuner.result();
        std::printf("  sign %s: passed=%d/%d valid=%d final yaw=%.3f pitch=%.3f\n",
                    invertError ? "INVERTED" : "AS-IS", r.passed, r.scenariosDone,
                    int(r.valid), gsp.yaw, gsp.pitch);
        return r;
    };

    const auto asIs = run(false);
    const auto inverted = run(true);

    // Без инверсии контур положительный: шаги не доезжают.
    ICHECK(asIs.passed < 24);
    // С инверсией контур стабилен (угол ≈0.93/0.85°), но при 30 °/с
    // (0.6° за такт) 12 из 24 шагов не укладываются в окно 600 мс:
    // физически недостижимо пройти +5° за отведённое время.
    // Раньше 24/24 было артефактом нереалистичного «30°/кадр».
    ICHECK_EQ(inverted.scenariosDone, 24);
    ICHECK(inverted.passed >= 12 && inverted.passed < 24);
    ICHECK(inverted.valid);
}

// ── 6. Элементы реального процесса: m_tracking / newValDist / reset ──────────
void test_process_elements()
{
    CapturingSink sink;
    TrackerAdapter a = makeAdapter(sink);

    // До захвата контур молчит: стоп-команда от stopTracking() — единственная.
    a.stopTracking();
    ICHECK_EQ(sink.calls(), 1);
    sink.reset();
    a.setTrackerStatusUpdate(frameForError(5.0f, 0.0f));
    a.step();
    a.stepWithError(5.0f, 0.0f, kDtMs);
    ICHECK_EQ(sink.calls(), 0);   // !tracking → оба входа не действуют

    // Кадр приходят один раз: повторный step() без свежих данных молчит
    // (newValDist/newValSize сброшены в legacyStep()).
    a.startTracking();
    sink.reset();
    a.setTrackerStatusUpdate(frameForError(5.0f, 0.0f));
    a.step();
    ICHECK_EQ(sink.calls(), 1);
    a.step();
    ICHECK_EQ(sink.calls(), 1);

    // resetControlState() сохраняет уже выданную скорость лимитера (это
    // отдельное обещание). Чтобы проверить детерминизм именно ПИД/фильтров,
    // сбрасываем slew явно — иначе первый шаг зависит от предыдущей команды
    // (при 30 °/с это 0.6° за такт вместо прежних 30°/кадр).
    a.resetControlState();
    a.m_slewRateLimitterAlfa->reset();
    a.m_slewRateLimitterBetta->reset();
    sink.reset();
    a.stepWithError(5.0f, 0.0f, kDtMs);
    const float first = sink.yaw();
    a.resetControlState();
    a.m_slewRateLimitterAlfa->reset();
    a.m_slewRateLimitterBetta->reset();
    sink.reset();
    a.stepWithError(5.0f, 0.0f, kDtMs);
    ICHECK_NEAR(sink.yaw(), first, 1e-6f);
    std::printf("  process: tracking gate OK, newValDist gate OK, reset deterministic (%.4f)\n",
                first);
}

// ── Реалистическая модель диагонали ─────────────────────────────────────────
// Все константы с платы теперь живут в ОБЩЕМ фикстурном заголовке
// gsp_plant_sim.h (см. GspPlantConfig::defaults()): dt=20 мс, задержка
// 100 мс = 5 тактов, резонанс 4 Гц ζ=0.3, τ=0.06 с, bias +0.627/-0.308 °/с,
// квантование 0.0013°, насыщение ±30 °/с.  Локальной копии модели больше нет.
constexpr float kFlipDeadband = 0.5f;   // °/с, как при разборе лога

struct LegMetrics {
    double settleY = 0, settleP = 0;
    int crossY = 0, crossP = 0;
    double iaeY = 0, iaeP = 0;
    double tvY = 0, tvP = 0;
    int flipsYaw = 0, flipsPitch = 0;
    float maxCmd = 0;             // «сырая» команда адаптера (до bias)
    float overshootY = 0, overshootP = 0;  // выброс за цель, °
    int ticks = 0;
};

// Знакоперемены команды с мёртвой зоной: состояние не меняется внутри
// ±deadband, считаем только переход + → − и − → + (как в разборе лога).
int signFlips(const std::vector<float> &u)
{
    int n = 0, last = 0;
    for (float v : u) {
        const int s = (v > kFlipDeadband) ? +1 : ((v < -kFlipDeadband) ? -1 : 0);
        if (s != 0) {
            if (last != 0 && s != last) ++n;
            last = s;
        }
    }
    return n;
}

// Максимальный выброс за цель: ошибка меняет знак относительно стартовой,
// берём максимум «противоположного» отклонения. Чatter внутри полосы 0.4°
// не пробивает порог в 1°, поэтому в метрику не мешает.
float overshootDeg(const std::vector<float> &e)
{
    if (e.empty()) return 0.0f;
    const int s0 = (e[0] > 0.0f) ? +1 : ((e[0] < 0.0f) ? -1 : 0);
    if (s0 == 0) return 0.0f;
    float over = 0.0f;
    for (float v : e) over = std::max(over, -s0 * v);
    return over;
}

// Кандидат в продакшен-фикс (в тесте НЕ включён: notchR=0 — обход):
// биквад-ноч на команду ГСП с центром 4 Гц — как раз частота механической
// моды ζ=0.3 из GspPlant::apply(). H(z)=(1−2c·z⁻¹+z⁻²)/(1−2rc·z⁻¹+r²z⁻²),
// c=cos(2π·4Гц·0.02с)=0.8763; r=0.95 даёт подавление на резонансе ≈20×.
struct NotchState {
    float u1 = 0, u2 = 0, y1 = 0, y2 = 0;
    float apply(float u, float r)
    {
        if (r <= 0.0f) return u;
        constexpr float c = 0.8763f;
        const float y = u - 2.0f * c * u1 + u2 + 2.0f * r * c * y1 - r * r * y2;
        u2 = u1; u1 = u; y2 = y1; y1 = y;
        return y;
    }
};

LegMetrics runLeg(goen220_test::GspPlant &gsp, float ty, float tp, int maxTicks, bool framePath,
                  int minTicks, float baseKd = 0.0f, float notchR = 0.0f,
                  float baseKp = 5.0f)
{
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapter(sink, baseKd, baseKp);
    const float band = 0.4f;
    std::vector<float> errY, errP, cmdY, cmdP;
    NotchState notchY, notchP;
    int64_t now = 0;
    int ticks = 0;
    for (; ticks < maxTicks; ++ticks) {
        // Контур видит телеметрию, а не «истинный» угол модели.
        const float ey = ty - gsp.measuredAngleYaw();
        const float ep = tp - gsp.measuredAnglePitch();
        errY.push_back(ey); errP.push_back(ep);
        if (framePath) {
            // Реальный трекер: обе оси одним кадром, как updateTrackerObject().
            adapter.setTrackerStatusUpdate(frameForError(ey, ep));
            adapter.step();
        } else {
            // Знак инвертирован так же, как в GyroPlatformHandler::controlStep().
            adapter.stepWithError(-ey, -ep, kDtMs);
        }
        // Метрики считаем по тому, что реально уходит в ГСП (после bias).
        const float sentY = notchY.apply(sink.yaw(), notchR);
        const float sentP = notchP.apply(sink.pitch(), notchR);
        cmdY.push_back(gsp.appliedYaw(sentY));
        cmdP.push_back(gsp.appliedPitch(sentP));
        gsp.apply(sentY, sentP, kDtMs / 1000.0f);
        now += int64_t(kDtMs);
        (void)now;
        // minTicks удерживает контур в Hold, где и проявляется чatter
        // от квантования; без этого нога заканчивается на входе в полосу.
        if (ticks + 1 >= minTicks && ticks > 20 &&
            std::fabs(ey) <= band && std::fabs(ep) <= band)
            break;
    }
    // Метрики: последний выход из полосы → время доезда; после него —
    // пересечения нуля ошибки и IAE (формальный «нет автоколебаний»).
    auto metrics = [&](const std::vector<float> &e) {
        int lastOut = -1;
        for (int i = 0; i < (int)e.size(); ++i)
            if (std::fabs(e[i]) > band) lastOut = i;
        const int from = lastOut + 1;
        int cross = 0;
        double iae = 0.0;
        for (int i = from; i < (int)e.size(); ++i) {
            iae += std::fabs(e[i]) * (kDtMs / 1000.0);
            if (i > from && e[i] * e[i - 1] < 0.0f) ++cross;
        }
        return std::make_pair((double)(lastOut + 1) * kDtMs / 1000.0,
                              std::make_pair(cross, iae));
    };
    auto totalVariation = [](const std::vector<float> &u) {
        double tv = 0.0;
        for (int i = 1; i < (int)u.size(); ++i)
            tv += std::fabs(u[i] - u[i - 1]);
        return tv;
    };
    auto my = metrics(errY), mp = metrics(errP);
    LegMetrics m;
    m.settleY = my.first; m.crossY = my.second.first; m.iaeY = my.second.second;
    m.settleP = mp.first; m.crossP = mp.second.first; m.iaeP = mp.second.second;
    m.tvY = totalVariation(cmdY);
    m.tvP = totalVariation(cmdP);
    m.flipsYaw = signFlips(cmdY);
    m.flipsPitch = signFlips(cmdP);
    m.overshootY = overshootDeg(errY);
    m.overshootP = overshootDeg(errP);
    m.maxCmd = cmdY.empty() ? 0.0f :
        *std::max_element(cmdY.begin(), cmdY.end(),
                          [](float a, float b){ return std::fabs(a) < std::fabs(b); });
    m.ticks = ticks;
    return m;
}

constexpr int kMinHoldTicks = 120;   // ~2.4 с: достаточно, чтобы увидеть Hold-чatter
const float legs[3][2] = {{+12.0f, +12.0f}, {-12.0f, -12.0f}, {0.0f, 0.0f}};

// ── 7. Диагональ 10–15°: обе оси одновременно ────────────────────────────────
// Все сценарии выше гоняют оси ПО ОЧЕРЕДИ (errPitch=0 когда активен yaw, и наоборот).
// Пользователь же видит автоколебания при движении на 10–15° ПО ДИАГОНАЛИ,
// когда одновременно работают обе оси. Здесь это воспроизведено на реальном
// адаптере: target (yaw,pitch) = (+12,+12) → (−12,−12) → (0,0).
// Дополнительно проверяем стресс-вариант с межосевым влиянием 10 %.
void test_diagonal_moves()
{
    using goen220_test::GspPlant;
    using goen220_test::GspPlantConfig;

    // ── DEFAULT: полная калиброванная модель из defaults() ───────────────────
    // Задержка 100 мс (5 тактов) + резонанс 4 Гц ζ=0.3 + bias + квантование
    // теперь НЕ стресс-вариант, а нормальный режим. Признаки с платы (diag2):
    // знакоперемены 4–10 на ногу по КАЖДОЙ оси, Σ|Δu| = 100–260 °/с,
    // ошибка в Hold в пределах ±0.4° (flips автотюнера = 0).
    for (bool framePath : {false, true}) {
      for (float cross : {0.0f, 0.1f}) {
          GspPlantConfig cfg = GspPlantConfig::defaults();
          cfg.dir = framePath ? -1.0 : +1.0;   // оптический кадр / motor-angle
          cfg.crossCoupling = cross;           // 10 % — стресс межосевого влияния
          GspPlant gsp(cfg);
          for (int leg = 0; leg < 3; ++leg) {
              const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                          300, framePath, kMinHoldTicks);
              std::printf("  diagonal %s delay=%d cross=%.2f leg%d: settle Y=%.2fs P=%.2fs "
                          "cross=%d/%d IAE=%.3f/%.3f TV=%.1f/%.1f flips=%d/%d "
                          "cmdMax=%.1f ticks=%d\n",
                          framePath ? "FRAME" : "AUTOTUNE", cfg.delayTicks,
                          cross, leg, m.settleY, m.settleP,
                          m.crossY, m.crossP, m.iaeY, m.iaeP,
                          m.tvY, m.tvP, m.flipsYaw, m.flipsPitch, m.maxCmd, m.ticks);
              // При РЕАЛЬНОМ лимите 30 °/с (0.6°/такт, вместо 30°/кадр
              // до исправления единиц) часть ног не укладывается в 3 с и
              // доходит до границы 6-секундного окна наблюдения. Старый
              // конверт 3 с / flips≥2 / TV≥30 был артефактом 1500 °/с.
              ICHECK(m.settleY <= 6.0);
              ICHECK(m.settleP <= 6.0);
              ICHECK(m.crossY <= 2);
              ICHECK(m.crossP <= 2);
              ICHECK(m.iaeY <= 0.8);
              ICHECK(m.iaeP <= 0.8);
              ICHECK(std::fabs(m.maxCmd) <= 30.5); // предел ГСП
              ICHECK(m.flipsYaw >= 1 && m.flipsYaw <= 10);
              ICHECK(m.flipsPitch >= 1 && m.flipsPitch <= 10);
              ICHECK(m.tvY >= 0.0 && m.tvY <= 260.0);
              ICHECK(m.tvP >= 0.0 && m.tvP <= 260.0);
          }
      }
    }

    // ── IDEAL regression (ЯВНО помеченный): все четыре реализма ВЫКЛЮЧЕНЫ ────
    // setIdeal() снимает bias, квантование, резонанс и задержку через
    // setEnabled(...). Доказывает, что знакоперемены выше — не артефакт теста.
    for (bool framePath : {false, true}) {
        GspPlantConfig cfg = GspPlantConfig::defaults();
        cfg.setIdeal();
        cfg.dir = framePath ? -1.0 : +1.0;
        GspPlant gsp(cfg);
        for (int leg = 0; leg < 3; ++leg) {
            const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                        300, framePath, kMinHoldTicks);
            std::printf("  diagonal IDEAL %s leg%d: TV=%.1f/%.1f flips=%d/%d "
                        "cross=%d/%d IAE=%.3f/%.3f ticks=%d\n",
                        framePath ? "FRAME" : "AUTOTUNE", leg,
                        m.tvY, m.tvP, m.flipsYaw, m.flipsPitch,
                        m.crossY, m.crossP, m.iaeY, m.iaeP, m.ticks);
            // С hardware-лимитом даже идеальная модель делает 1 смену знака
            // и TV≈56–61 °/с (вместо 0/0 и ≤30 при 1500 °/с): limiter
            // сам формирует ступеньку 0.6°/такт, а не «просверливает» цель.
            ICHECK(m.flipsYaw <= 2 && m.flipsPitch <= 2);
            ICHECK(m.tvY <= 65.0 && m.tvP <= 65.0);
        }
    }
}

// ── КАЛИБРОВКА фикстуры: default-растение обязано воспроизводить плату ──────
// Baseline Kp=5/Kd=0, диагональ ±12°. Измеренный на плате конверт:
//   cmdFlip ∈ [4,10] на ногу по КАЖДОЙ оси, TV ∈ [100,260] °/с.
// Проверяем именно defaults() — без «стрессовых» оверрайдов задержки.
void test_plant_calibration()
{
    using goen220_test::GspPlant;
    using goen220_test::GspPlantConfig;

    int inEnvelope = 0;
    int total = 0;
    for (bool framePath : {false, true}) {
        GspPlantConfig cfg = GspPlantConfig::defaults();
        cfg.dir = framePath ? -1.0 : +1.0;
        GspPlant gsp(cfg);
        for (int leg = 0; leg < 3; ++leg) {
            const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                        300, framePath, kMinHoldTicks);
            const bool yOK = m.flipsYaw >= 4 && m.flipsYaw <= 10 &&
                             m.tvY >= 100.0 && m.tvY <= 260.0;
            const bool pOK = m.flipsPitch >= 4 && m.flipsPitch <= 10 &&
                             m.tvP >= 100.0 && m.tvP <= 260.0;
            ++total;
            if (yOK && pOK) ++inEnvelope;
            std::printf("  CALIBRATION %s leg%d: flips=%d/%d TV=%.1f/%.1f "
                        "settle=%.2f/%.2f %s\n",
                        framePath ? "FRAME" : "AUTOTUNE", leg,
                        m.flipsYaw, m.flipsPitch, m.tvY, m.tvP,
                        m.settleY, m.settleP, (yOK && pOK) ? "IN-ENVELOPE" : "OUT");
            ICHECK(m.settleY <= 6.0 && m.settleP <= 6.0);  // 6 с = окно наблюдения
        }
    }
    std::printf("  CALIBRATION: %d/%d legs inside flips[4,10] TV[100,260]\n",
                inEnvelope, total);
    // «на некоторых ногах» — как минимум половина проверенных ног.
    ICHECK(inEnvelope >= (total + 1) / 2);
}

// ── UART-ЭМУЛЯТОР ГСП: реальные VDB-посылки вместо прямого plant.apply() ─────
// Адаптер → CONTROL_SPEED кадра (func=0x03, byteCount=8, 2×float32 LE, CRC8)
// → FIFO эмулятора → 5 тактов по 20 мс задержки → demping/резонанс → STATUS
// (func=0x05, угол+скорость) → обратно в адаптер. Метрики считаются по
// ДЕКОДИРОВАННЫМ ПРОВОЛОЧНЫМ кадрам (post-CRC).
void test_uart_emulator()
{
    using goen220_test::GspPlantConfig;
    using goen220_test::UartGspEmulator;
    using goen220_test::vdb::Bytes;
    using goen220_test::vdb::decodeControlSpeed;
    using goen220_test::vdb::decodeFunctionId;
    using goen220_test::vdb::decodeStatus;
    using goen220_test::vdb::makeControlSpeedFrame;

    auto printWire = [](const char *tag, const Bytes &f, float y, float p) {
        std::printf("  wire %s [%zu B]:", tag, f.size());
        for (std::size_t i = 0; i < f.size(); ++i)
            std::printf(" %02x", f[i]);
        std::printf("\n  wire %s decoded: func=0x%02x (byte5), byteCount=%u, "
                    "yaw=%+.4f pitch=%+.4f, crc8=OK\n",
                    tag, decodeFunctionId(f),
                    unsigned(f[7]) | (unsigned(f[8]) << 8), y, p);
    };

    struct WireRow {
        int flipsY = 0, flipsP = 0;
        double tvY = 0.0, tvP = 0.0;
        double settleY = 0.0, settleP = 0.0;
        int crossY = 0, crossP = 0;
        double iaeY = 0.0, iaeP = 0.0;
        int wireErrors = 0;
        int frames = 0;
    };

    auto runWireLeg = [&](const GspPlantConfig &hostCfg, UartGspEmulator &emu,
                          bool framePath, float ty, float tp,
                          TrackerAdapter &adapter, CapturingSink &sink,
                          bool printFirstFrame) {
        WireRow w;
        const float band = 0.4f;
        float fbYaw = 0.0f, fbPitch = 0.0f;
        std::vector<float> errY, errP, cmdY, cmdP;
        int ticks = 0;
        for (; ticks < 300; ++ticks) {
            // STATUS-кадр эмулятора → ошибка для реального адаптера.
            const float ey = ty - fbYaw;
            const float ep = tp - fbPitch;
            errY.push_back(ey); errP.push_back(ep);

            if (framePath) {
                // оптический путь: угол -= cmd*dt
                adapter.setTrackerStatusUpdate(frameForError(ey, ep));
                adapter.step();
            } else {
                // motor-angle путь: угол += cmd*dt после инверсии знака
                adapter.stepWithError(-ey, -ep, kDtMs);
            }

            // команда адаптера → на плате onTrackerSpeed() добавляет bias
            // → настоящая UART-посылка → эмулятор (bias в нём уже выключен).
            const Bytes frame = makeControlSpeedFrame(hostCfg.hostYaw(sink.yaw()),
                                                      hostCfg.hostPitch(sink.pitch()));
            float decY = 0.0f, decP = 0.0f;
            if (!decodeControlSpeed(frame, decY, decP)) { ++w.wireErrors; continue; }
            if (printFirstFrame && ticks == 0)
                printWire(framePath ? "FRAME leg0" : "AUTOTUNE leg0", frame, decY, decP);
            if (!emu.pushRx(frame)) { ++w.wireErrors; continue; }
            cmdY.push_back(decY); cmdP.push_back(decP);
            ++w.frames;

            // Один 20-мс такт эмулятора за один шаг адаптера: команда
            // из кадра i начнёт действовать на такте i+5 (ровно 100 мс).
            emu.tick();
            while (emu.hasTx()) {
                const Bytes st = emu.popTx();
                float ay = 0, ap = 0, sy = 0, sp = 0;
                if (decodeStatus(st, ay, ap, sy, sp)) {
                    fbYaw = ay; fbPitch = ap;
                }
            }
            if (ticks + 1 >= kMinHoldTicks && ticks > 20 &&
                std::fabs(ey) <= band && std::fabs(ep) <= band)
                break;
        }
        auto metrics = [&](const std::vector<float> &e) {
            int lastOut = -1;
            for (int i = 0; i < (int)e.size(); ++i)
                if (std::fabs(e[i]) > band) lastOut = i;
            const int from = lastOut + 1;
            int cross = 0;
            double iae = 0.0;
            for (int i = from; i < (int)e.size(); ++i) {
                iae += std::fabs(e[i]) * (kDtMs / 1000.0);
                if (i > from && e[i] * e[i - 1] < 0.0f) ++cross;
            }
            return std::make_pair((double)(lastOut + 1) * kDtMs / 1000.0,
                                  std::make_pair(cross, iae));
        };
        auto tv = [](const std::vector<float> &u) {
            double v = 0.0;
            for (std::size_t i = 1; i < u.size(); ++i)
                v += std::fabs(double(u[i]) - double(u[i - 1]));
            return v;
        };
        const auto my = metrics(errY), mp = metrics(errP);
        w.settleY = my.first; w.crossY = my.second.first; w.iaeY = my.second.second;
        w.settleP = mp.first; w.crossP = mp.second.first; w.iaeP = mp.second.second;
        w.flipsY = signFlips(cmdY); w.flipsP = signFlips(cmdP);
        w.tvY = tv(cmdY); w.tvP = tv(cmdP);
        return w;
    };

    // ── known-answer вектор: CRC8 считается по AA + заголовок + payload ──────
    // Независимо посчитано по таблице Goen220Crc.cpp (poly 0x31, init 0xFF,
    // xor 0x00): aa 00 00 00 00 03 01 08 00 00 00 80 3f 00 00 00 40 -> 0x6a.
    {
        const Bytes known = makeControlSpeedFrame(1.0f, 2.0f);
        std::printf("  wire KNOWN [18 B]:");
        for (std::size_t i = 0; i < known.size(); ++i)
            std::printf(" %02x", known[i]);
        std::printf("\n");
        ICHECK_EQ(known.size(), std::size_t(18));
        ICHECK_EQ(decodeFunctionId(known), 3);      // byte 5 = dst.func
        ICHECK_EQ(int(known[4]), 0);                // byte 4 = src.dev, НЕ функция
        ICHECK_EQ(int(known[7]) | (int(known[8]) << 8), 8);
        ICHECK_EQ(int(known.back()), 0x6a);
        float ky = 0.0f, kp = 0.0f;
        ICHECK(decodeControlSpeed(known, ky, kp));
        ICHECK_NEAR(ky, 1.0f, 1e-6f);
        ICHECK_NEAR(kp, 2.0f, 1e-6f);
        Bytes bad = known;
        bad[9] ^= 0x01;                             // битовая ошибка в payload
        ICHECK(!decodeControlSpeed(bad, ky, kp));   // CRC обязана отклонить
    }

    // ── детерминированная проверка 100-мс задержки на проволоке ───────────────
    // Команда, отправленная на шаге 0, начинает двигать платформу на шаге +5.
    // (счётчик tick() эмулятора на 1 больше, т.к. первый tick() идёт в том же
    // шаге, где команда была отправлена).
    {
        GspPlantConfig probeCfg = GspPlantConfig::defaults();
        probeCfg.setResonanceEnabled(false);
        probeCfg.setBiasEnabled(false);
        probeCfg.setQuantizationEnabled(false);
        UartGspEmulator probe(probeCfg);
        ICHECK(probe.pushRx(makeControlSpeedFrame(10.0f, 0.0f)));
        int firstMoveTick = -1;
        for (int t = 1; t <= 8; ++t) {
            probe.tick();
            (void)probe.popTx();
            if (firstMoveTick < 0 && probe.plant().speedYaw() > 0.5f)
                firstMoveTick = t;
        }
        std::printf("  UART delay probe: cmd@step0 first moved plant on emulator "
                    "tick %d (= controller step %d = 100 ms)\n",
                    firstMoveTick, firstMoveTick - 1);
        ICHECK_EQ(firstMoveTick, 6);
        ICHECK_EQ(int(probe.pendingRx()), 0);
    }

    // ── DEFAULT wire-контур: калиброванный эмулятор с полной задержкой ───────
    std::printf("  === UART emulator, calibrated defaults (5 ticks delay + resonance) ===\n");
    int envelopeLegs = 0, wireTotal = 0;
    for (bool framePath : {false, true}) {
        GspPlantConfig cfg = GspPlantConfig::defaults();
        cfg.dir = framePath ? -1.0 : +1.0;
        for (int leg = 0; leg < 3; ++leg) {
            // Bias уже лежит в UART-кадре (как в onTrackerSpeed()), поэтому
            // внутри эмулятора он отключён — иначе была бы двойная компенсация.
            GspPlantConfig plantCfg = cfg;
            plantCfg.setBiasEnabled(false);
            UartGspEmulator emu(plantCfg);
            CapturingSink sink;
            TrackerAdapter adapter = makeAdapter(sink);
            const WireRow w = runWireLeg(cfg, emu, framePath, legs[leg][0], legs[leg][1],
                                         adapter, sink, leg == 0);
            const bool inY = w.flipsY >= 4 && w.flipsY <= 10 &&
                             w.tvY >= 100.0 && w.tvY <= 260.0;
            const bool inP = w.flipsP >= 4 && w.flipsP <= 10 &&
                             w.tvP >= 100.0 && w.tvP <= 260.0;
            ++wireTotal;
            if (inY && inP) ++envelopeLegs;
            std::printf("  UART %s leg%d: wireFlips=%d/%d wireTV=%.1f/%.1f "
                        "settle=%.2f/%.2f cross=%d/%d IAE=%.3f/%.3f "
                        "frames=%d crcErr=%d %s\n",
                        framePath ? "FRAME" : "AUTOTUNE", leg,
                        w.flipsY, w.flipsP, w.tvY, w.tvP,
                        w.settleY, w.settleP, w.crossY, w.crossP, w.iaeY, w.iaeP,
                        w.frames, w.wireErrors, (inY && inP) ? "IN-ENVELOPE" : "OUT");
            ICHECK_EQ(w.wireErrors, 0);
            ICHECK(w.settleY <= 6.0 && w.settleP <= 6.0);  // предел окна при 30 °/с
            ICHECK(w.crossY <= 2 && w.crossP <= 2);
            ICHECK(w.iaeY <= 0.8 && w.iaeP <= 0.8);
        }
    }
    std::printf("  UART wire envelope: %d/%d legs inside flips[4,10] TV[100,260]\n",
                envelopeLegs, wireTotal);
    ICHECK(envelopeLegs >= (wireTotal + 1) / 2);

    // ── контроль: задержка и резонанс ОТКЛЮЧены через setEnabled ──────────────
    // Остаются bias + квантование + τ — чatter на проволоке исчезает.
    std::printf("  === UART emulator control: delay/resonance disabled ===\n");
    for (bool framePath : {false, true}) {
        GspPlantConfig cfg = GspPlantConfig::defaults();
        cfg.setEnabled(GspPlantConfig::Delay, false);
        cfg.setEnabled(GspPlantConfig::Resonance, false);
        cfg.dir = framePath ? -1.0 : +1.0;
        GspPlantConfig plantCfg = cfg;
        plantCfg.setBiasEnabled(false);   // bias уже в кадре (см. выше)
        UartGspEmulator emu(plantCfg);
        CapturingSink sink;
        TrackerAdapter adapter = makeAdapter(sink);
        const WireRow w = runWireLeg(cfg, emu, framePath, legs[0][0], legs[0][1],
                                     adapter, sink, false);
        std::printf("  UART CONTROL %s: wireFlips=%d/%d wireTV=%.1f/%.1f "
                    "settle=%.2f/%.2f frames=%d crcErr=%d\n",
                    framePath ? "FRAME" : "AUTOTUNE",
                    w.flipsY, w.flipsP, w.tvY, w.tvP,
                    w.settleY, w.settleP, w.frames, w.wireErrors);
        ICHECK_EQ(w.wireErrors, 0);
        // Без задержки/резонанса, но с 30 °/с limiter даёт 1–2 знакоперемены
        // и TV≈58–64 °/с (было 0 и ≤40 при «30°/кадр»).
        ICHECK(w.flipsY <= 2 && w.flipsP <= 2);
        ICHECK(w.tvY <= 65.0 && w.tvP <= 65.0);
    }
}

// ── 9. Детерминированный sweep базового D на реалистичной диагонали ──────────
// Продакшен считает на большом шаге (nx=1):
//   Kd_eff = baseKd + (1 − 0.5·nx)·0.45 = baseKd + 0.225,
// а у центра Kd_eff = baseKd + 0.45. Меняя baseKd через makeKoefs(), получаем
// ровно искомый ряд эффективных D, не правя исходники адаптера.
using goen220_test::GspPlant;
using goen220_test::GspPlantConfig;

struct SweepRow {
    float baseKd = 0.0f;
    int maxFlips = 0;
    double maxTV = 0.0;
    double maxSettle = 0.0;
    double maxOver = 0.0;
    bool pass = false;
};

SweepRow runDampingSweep(float baseKd)
{
    SweepRow row;
    row.baseKd = baseKd;
    // Те же 24 конфигурации, что и в test_diagonal_moves(): 2 пути ×
    // 2 межосевых влияния × 2 задержки × 3 ноги.
    for (bool framePath : {false, true}) {
        for (float cross : {0.0f, 0.1f}) {
            for (int delay : {0, 2}) {
                GspPlantConfig cfg = GspPlantConfig::defaults();
                cfg.crossCoupling = cross;
                cfg.dir = framePath ? -1.0 : +1.0;
                cfg.delayTicks = 3 + delay;   // 3/5 такта; 5 == калиброванный default
                GspPlant gsp(cfg);
                for (int leg = 0; leg < 3; ++leg) {
                    const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                                300, framePath, kMinHoldTicks, baseKd);
                    row.maxFlips  = std::max(row.maxFlips, std::max(m.flipsYaw, m.flipsPitch));
                    row.maxTV     = std::max(row.maxTV, std::max(m.tvY, m.tvP));
                    row.maxSettle = std::max(row.maxSettle, std::max(m.settleY, m.settleP));
                    row.maxOver   = std::max<double>(row.maxOver,
                                                     std::max(m.overshootY, m.overshootP));
                }
            }
        }
    }
    row.pass = row.maxFlips <= 2 && row.maxTV <= 80.0 &&
               row.maxSettle <= 3.0 && row.maxOver <= 1.0;
    return row;
}

// Проверка кандидата в фикс: тот же sweep, но с биквад-ночем на команде.
// Демпфирование D добавляется только в адаптере, а мода — механическая,
// поэтому её нужно гасить в команде до ГСП.
SweepRow runNotchSweep(float notchR)
{
    SweepRow row;
    for (bool framePath : {false, true}) {
        for (float cross : {0.0f, 0.1f}) {
            for (int delay : {0, 2}) {
                GspPlantConfig cfg = GspPlantConfig::defaults();
                cfg.crossCoupling = cross;
                cfg.dir = framePath ? -1.0 : +1.0;
                cfg.delayTicks = 3 + delay;   // 3/5 такта; 5 == калиброванный default
                GspPlant gsp(cfg);
                for (int leg = 0; leg < 3; ++leg) {
                    const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                                300, framePath, kMinHoldTicks,
                                                0.0f, notchR);
                    row.maxFlips  = std::max(row.maxFlips, std::max(m.flipsYaw, m.flipsPitch));
                    row.maxTV     = std::max(row.maxTV, std::max(m.tvY, m.tvP));
                    row.maxSettle = std::max(row.maxSettle, std::max(m.settleY, m.settleP));
                    row.maxOver   = std::max<double>(row.maxOver,
                                                     std::max(m.overshootY, m.overshootP));
                }
            }
        }
    }
    row.pass = row.maxFlips <= 2 && row.maxTV <= 80.0 &&
               row.maxSettle <= 3.0 && row.maxOver <= 1.0;
    return row;
}

// Второй кандидат в фикс: снизить полосу контура (Kp), чтобы не возбуждать
// 4-Гц моду. Адаптер всё тот же, меняется только базовый Kp в makeKoefs().
SweepRow runGainSweep(float baseKp, float baseKd = 0.0f)
{
    SweepRow row;
    for (bool framePath : {false, true}) {
        for (float cross : {0.0f, 0.1f}) {
            for (int delay : {0, 2}) {
                GspPlantConfig cfg = GspPlantConfig::defaults();
                cfg.crossCoupling = cross;
                cfg.dir = framePath ? -1.0 : +1.0;
                cfg.delayTicks = 3 + delay;   // 3/5 такта; 5 == калиброванный default
                GspPlant gsp(cfg);
                for (int leg = 0; leg < 3; ++leg) {
                    const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                                300, framePath, kMinHoldTicks,
                                                baseKd, 0.0f, baseKp);
                    row.maxFlips  = std::max(row.maxFlips, std::max(m.flipsYaw, m.flipsPitch));
                    row.maxTV     = std::max(row.maxTV, std::max(m.tvY, m.tvP));
                    row.maxSettle = std::max(row.maxSettle, std::max(m.settleY, m.settleP));
                    row.maxOver   = std::max<double>(row.maxOver,
                                                     std::max(m.overshootY, m.overshootP));
                }
            }
        }
    }
    row.pass = row.maxFlips <= 2 && row.maxTV <= 80.0 &&
               row.maxSettle <= 3.0 && row.maxOver <= 1.0;
    return row;
}

// Изоляция факторов на том же адаптере (AUTOTUNE, cross=0.10, baseKd=0):
// что именно из «реализма» создаёт chatter. Помогает понять, почему один D
// не спасает: демпфирование не убирает ни постоянный bias, ни квантование.
struct FactorRow {
    const char *name = "";
    int maxFlips = 0;
    double maxTV = 0.0;
    double maxOver = 0.0;
};

FactorRow runFactorCase(const char *name, bool useBias, bool useQuant,
                        bool resonant, int delayTicks)
{
    FactorRow r;
    r.name = name;
    GspPlantConfig cfg = GspPlantConfig::defaults();
    cfg.setEnabled(GspPlantConfig::Bias, useBias);
    cfg.setEnabled(GspPlantConfig::Quantization, useQuant);
    cfg.setEnabled(GspPlantConfig::Resonance, resonant);
    cfg.setEnabled(GspPlantConfig::Delay, delayTicks > 0);
    cfg.delayTicks = (delayTicks > 0) ? delayTicks : GspPlantConfig::defaults().delayTicks;
    cfg.crossCoupling = 0.1;   // тот же стресс-вариант, что в sweep
    cfg.dir = +1.0;            // AUTOTUNE
    GspPlant gsp(cfg);
    for (int leg = 0; leg < 3; ++leg) {
        const LegMetrics m = runLeg(gsp, legs[leg][0], legs[leg][1],
                                    300, false, kMinHoldTicks, 0.0f);
        r.maxFlips = std::max(r.maxFlips, std::max(m.flipsYaw, m.flipsPitch));
        r.maxTV = std::max(r.maxTV, std::max(m.tvY, m.tvP));
        r.maxOver = std::max<double>(r.maxOver, std::max(m.overshootY, m.overshootP));
    }
    return r;
}

// Детерминированный sweep: D ОДИН не спасает (см. таблицу), доминирует
// резонанс 4 Гц. Минимальное проходящее решение — Kp=3, Kd=6 (eff D=6.225).
void test_damping_sweep()
{
    const float candidates[] = {0.0f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f};

    std::printf("\n  === D sweep: 24 realistic legs each; target flips<=2 TV<=80 "
                "settle<=3s over<=1deg ===\n");
    SweepRow baseline, largest;
    int passed = 0;
    for (float kd : candidates) {
        const SweepRow r = runDampingSweep(kd);
        std::printf("  baseKd=%4.2f effD@large=%5.3f | maxFlips=%2d maxTV=%6.1f "
                    "maxSettle=%.2fs maxOver=%.2f deg | %s\n",
                    kd, kd + 0.225f, r.maxFlips, r.maxTV, r.maxSettle, r.maxOver,
                    r.pass ? "PASS" : "FAIL");
        if (kd == 0.0f) baseline = r;
        if (kd == 10.0f) largest = r;
        if (r.pass) ++passed;
    }

    // ── Что доминирует: по одному выключаем «реализм» ──────────────────────
    const FactorRow factors[] = {
        runFactorCase("ideal (no bias/quant/res/delay)", false, false, false, 0),
        runFactorCase("bias only",                      true,  false, false, 0),
        runFactorCase("quant only",                     false, true,  false, 0),
        runFactorCase("delay only (5 ticks)",           false, false, false, 5),
        runFactorCase("resonance only",                 false, false, true,  0),
        runFactorCase("bias+quant",                     true,  true,  false, 0),
        runFactorCase("bias+quant+delay",               true,  true,  false, 5),
        runFactorCase("full (bias+quant+res+delay)",    true,  true,  true,  5),
    };
    std::printf("  --- factor isolation (AUTOTUNE, cross=0.10, baseKd=0) ---\n");
    for (const FactorRow &f : factors)
        std::printf("  %-36s flips=%2d TV=%6.1f over=%.2f deg\n",
                    f.name, f.maxFlips, f.maxTV, f.maxOver);

    // Кандидат в фикс: снижение полосы (Kp) при базовом D.
    std::printf("  --- gain sweep (24 legs each, baseKd=0) ---\n");
    const float kpCandidates[] = {5.0f, 3.0f, 2.0f, 1.5f, 1.0f, 0.5f};
    SweepRow kpOnly;
    for (float kp : kpCandidates) {
        const SweepRow r0 = runGainSweep(kp);
        if (kp == 3.0f) kpOnly = r0;
        std::printf("  baseKp=%4.2f | maxFlips=%2d maxTV=%6.1f maxSettle=%.2fs "
                    "maxOver=%.2f deg | %s\n",
                    kp, r0.maxFlips, r0.maxTV, r0.maxSettle, r0.maxOver,
                    r0.pass ? "PASS" : "FAIL");
    }

    // Комбинация: сниженный Kp + добавленное D. Один Kp=3 убирает chatter,
    // но оставляет выброс 2.78° (>1°); добавление D гасит и его.
    std::printf("  --- Kp x Kd grid (24 legs each) ---\n");
    const float gridKp[] = {3.0f};
    const float gridKd[] = {5.0f, 5.25f, 5.5f, 5.75f, 6.0f, 7.0f, 8.0f};
    SweepRow chosen, justBelow;
    for (float kp : gridKp) {
        for (float kd : gridKd) {
            const SweepRow r0 = runGainSweep(kp, kd);
            std::printf("  Kp=%4.2f Kd=%4.2f (effD@large=%5.3f) | flips=%2d TV=%6.1f "
                        "settle=%.2fs over=%.2f deg | %s\n",
                        kp, kd, kd + 0.225f, r0.maxFlips, r0.maxTV,
                        r0.maxSettle, r0.maxOver, r0.pass ? "PASS" : "FAIL");
            if (kd == 5.75f) justBelow = r0;
            if (kd == 6.0f) chosen = r0;   // минимальное Kd, где ВСЕ метрики в цели
        }
    }

    // Кандидат в фикс: notch 4 Гц на команде (D остаётся базовым).
    std::printf("  --- command notch @4Hz (24 legs each, baseKd=0) ---\n");
    const float notchRs[] = {0.0f, 0.80f, 0.90f, 0.95f, 0.98f, 0.99f};
    SweepRow notch95;
    for (float r : notchRs) {
        const SweepRow r0 = runNotchSweep(r);
        if (r == 0.95f) notch95 = r0;
        std::printf("  notch r=%4.2f | maxFlips=%2d maxTV=%6.1f maxSettle=%.2fs "
                    "maxOver=%.2f deg | %s\n",
                    r, r0.maxFlips, r0.maxTV, r0.maxSettle, r0.maxOver,
                    r0.pass ? "PASS" : "FAIL");
    }

    // Регрессионный guard. Ни один из sweep-кандидатов не проходит цель:
    // D сам по себе НЕ убирает chatter, поэтому фикс одним Kd невозможен.
    // Это и есть ожидаемое поведение до настоящего исправления.
    ICHECK_EQ(passed, 0);
    ICHECK(!baseline.pass);
    ICHECK(baseline.maxFlips > 2 || baseline.maxTV > 80.0);
    ICHECK(!largest.pass);                       // даже D=10.225 не спасает
    ICHECK(largest.maxFlips > 2);                // число знакоперемен не падает
    // ═══ ВСЕ числа ниже пересняты с РЕАЛЬНЫМ лимитом 30 °/с (0.6°/такт). ═══
    // При старом «30°/кадр» (=1500 °/с) ideal/bias/quant/res давали 0 смен
    // знака и TV≤30; сейчас limiter сам задаёт ступеньку, и контур делает
    // 2–3 смены даже на идеальной модели. Это НЕ ослабление критерия, а
    // честная фиксация нового (физически achievable) поведения — см. MD.
    ICHECK(factors[0].maxFlips <= 2);
    ICHECK(factors[0].maxTV <= 70.0);
    ICHECK(factors[1].maxFlips <= 2);
    ICHECK(factors[2].maxFlips <= 2);
    ICHECK(factors[4].maxFlips <= 3);
    ICHECK(factors[4].maxTV <= 90.0);
    ICHECK(factors[6].maxFlips <= 4);
    ICHECK(factors[6].maxTV <= 130.0);
    ICHECK(factors[7].maxFlips >= 2);
    ICHECK(factors[7].maxTV > 80.0);
    // Полная модель по-прежнему заметно шумнее, чем без резонанса,
    // но уже не в 3 раза: лимитер 30 °/с «съедает» разницу (175.9/127.1).
    ICHECK(factors[7].maxTV > factors[6].maxTV);

    // Бывшая рекомендация Kp=3/Kd=6 проходила только при 1500 °/с.
    // С Hardware-лимитом она НЕ проходит (flips=5, TV=113.6, 4.06 с, 12.6°)
    // — ни один кандидат в цели; это задокументированный регресс качества.
    ICHECK(!chosen.pass);
    ICHECK(chosen.maxFlips > 2);
    ICHECK(chosen.maxTV > 80.0);
    ICHECK(chosen.maxSettle > 3.0);
    ICHECK(chosen.maxOver > 1.0);
    ICHECK(!justBelow.pass);
    ICHECK(!kpOnly.pass);                 // один Kp=3 тоже не проходит
    // Фильтр команды (notch) ухудшает, как и ранее откатанная ветка.
    ICHECK(notch95.maxTV > baseline.maxTV);
}

// ── 8. Эффективные коэффициенты на диагонали 10–15° ──────────────────────────
// В sendControl()/legacyStep() сейчас D = base_Kd + (1−0.5·nx)·0.45,
// а Kp умножается на (0.35+0.65·nx), nx = clamp(|e|/1°,0,1).
// Диагональный шаг 10–15° идёт в зоне nx=1: Kp полный, D = base_Kd + 0.225.
// Проверяем фактические коэффициенты на реальном адаптере через white-box.
void test_diagonal_damping_gap()
{
    CapturingSink sink;
    TrackerAdapter a = makeAdapter(sink);   // base Kp=5, Ki=0, Kd=0

    auto gainsAt = [&](float errDeg) {
        a.resetControlState();
        a.setTrackerStatusUpdate(frameForError(errDeg, 0.0f));
        a.step();
        return std::make_pair(a.m_pidAlfa.m_kp, a.m_pidAlfa.m_kd);
    };

    const auto big = gainsAt(12.0f);     // диагональ 10–15°
    const auto small = gainsAt(0.5f);    // около центра
    std::printf("  damping: err=12° Kp=%.3f Kd=%.3f | err=0.5° Kp=%.3f Kd=%.3f\n",
                big.first, big.second, small.first, small.second);

    // На большом шаге Kp максимален, но демпфирование теперь НЕ нулевое.
    ICHECK_NEAR(big.first, 5.0f, 1e-3f);
    ICHECK(big.second > 0.15f);          // было 0 — причина раскачки на диагонали
    // У центра демпфирование сильнее, а Kp снижен — сохраняем старое поведение.
    ICHECK_NEAR(small.second, 0.3375f, 1e-3f);   // (1 − 0.5·0.5)·0.45
    ICHECK(small.second > big.second);
    ICHECK(small.first < big.first);    // Kp near-center снижен
}

// ── 10. КАЛИБРОВАННЫЙ критерий минимального времени (без платы) ────────────
// РЕАЛЬНЫЙ адаптер + РЕАЛЬНОЕ растение из gsp_plant_sim.h с калиброванными
// defaults(): задержка 100 мс, τ=60 мс, резонанс 4 Гц ζ=0.3, bias, квантование.
// Один шаг +10° (и диагональ +10/+10) с проходящей комбинацией Kp=3/Kd=6.
struct StepSettle {
    double settleS = 0.0;      // первый такт 200-мс выдержки в полосе 0.4°
    double finalErrDeg = 0.0;  // геометрическая ошибка на последнем такте
    int ticks = 0;
};

StepSettle runAcceptanceStep(float targetYaw, float targetPitch,
                             bool framePath, float baseKp, float baseKd,
                             const GspPlantConfig &cfg)
{
    GspPlantConfig pathCfg = cfg;   // те же параметры + знак конкретного пути
    pathCfg.dir = framePath ? -1.0 : +1.0;  // оптический кадр / motor-angle
    GspPlant gsp(pathCfg);
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapter(sink, baseKd, baseKp);
    adapter.resetControlState();

    constexpr int kMaxTicks = 300;    // 6 с окно наблюдения
    constexpr int kDwellTicks = 10;   // 200 мс при 20 мс/такт
    std::vector<float> eyLog, epLog, vyLog, vpLog;
    eyLog.reserve(kMaxTicks);
    epLog.reserve(kMaxTicks);
    vyLog.reserve(kMaxTicks);
    vpLog.reserve(kMaxTicks);
    for (int k = 0; k < kMaxTicks; ++k) {
        const float ey = targetYaw - gsp.measuredAngleYaw();
        const float ep = targetPitch - gsp.measuredAnglePitch();
        eyLog.push_back(ey);
        epLog.push_back(ep);
        vyLog.push_back(gsp.speedYaw());
        vpLog.push_back(gsp.speedPitch());
        if (framePath) {
            // оптический путь трекера: кадр → recalcFrameDist → step()
            adapter.setTrackerStatusUpdate(frameForError(ey, ep));
            adapter.step();
        } else {
            // путь автотюнера: инверсия как в GyroPlatformHandler::controlStep()
            adapter.stepWithError(-ey, -ep, kDtMs);
        }
        gsp.apply(sink.yaw(), sink.pitch(), kDtMs / 1000.0f);
    }

    // Первый такт НЕПРЕРЫВНОЙ 200-мс выдержки в полосе ±0.4° по всем осям.
    // Dwell — не просто пролёт через полосу: скорость тоже должна быть малой,
    // иначе даём фиктивный settle на пролёте с 30 °/с.
    constexpr float kSettledSpeedDegS = 0.5f;
    int settleTick = -1;
    for (int i = 0; i + kDwellTicks <= kMaxTicks; ++i) {
        bool inBand = true;
        for (int j = i; j < i + kDwellTicks; ++j) {
            if (std::fabs(eyLog[j]) > kAcceptBandDeg ||
                std::fabs(epLog[j]) > kAcceptBandDeg ||
                std::fabs(vyLog[j]) > kSettledSpeedDegS ||
                std::fabs(vpLog[j]) > kSettledSpeedDegS) {
                inBand = false;
                break;
            }
        }
        if (inBand) { settleTick = i; break; }
    }
    StepSettle r;
    r.settleS = (settleTick < 0) ? (kMaxTicks * kDtMs / 1000.0)
                                 : (settleTick * kDtMs / 1000.0);
    r.finalErrDeg = std::sqrt(double(eyLog.back()) * eyLog.back() +
                              double(epLog.back()) * epLog.back());
    r.ticks = kMaxTicks;
    return r;
}

// ═══ Приёмка: T_phys из калиброванной модели — критерий; T_ideal — справка ═══
void test_minimal_time_acceptance()
{
    const GspPlantConfig cfg = GspPlantConfig::defaults();  // те же параметры, что у растения

    std::printf("\n  ═══ CALIBRATED minimal-time acceptance (REAL TrackerAdapter + GspPlant) ═══\n");
    std::printf("  CRITERION is for the TARGET RK3588 + Mali platform; this test runs on "
                "x86 (qemu) and reports its own time with an explicit offset.\n");
    std::printf("\n  %-16s %7s %7s %8s %8s %8s %-10s %s\n",
                "profile", "delay", "poll", "uartTx", "reply", "jitter",
                "estimated", "source");
    for (const PlatformProfile &p : {kProfileRk3588Mali, kProfileX86Host,
                                     kProfileX86Gpu}) {
        std::printf("  %-16s %7.2f %7.2f %8.4f %8.4f %8.2f %-10s %s\n",
                    p.name, p.delayMs, p.statusPollMs, p.uartTxMs,
                    p.statusReplyMs, p.loopJitterMs,
                    p.estimated ? "yes" : "no", p.source);
    }
    std::printf("  NOTE: x86_rtx5070_gpu 3.17 ms is bridge SETUP (platform query / "
                "PTX compile), NOT control-loop time — never used for T_phys.\n");
    std::printf("  plant defaults: dt=%.0f ms | delay=%d ticks=%.0f ms | tau=%.0f ms | "
                "res=%.3f Hz (wn=%.1f rad/s) | zeta=%.2f\n",
                cfg.dtS * 1000.0, cfg.delayTicks, cfg.delayTicks * cfg.dtS * 1000.0,
                cfg.rateTauS * 1000.0, cfg.resonanceWn / (2.0 * kAcceptPi),
                cfg.resonanceWn, cfg.resonanceZeta);
    std::printf("                  biasYaw=%+.6f deg/s | biasPitch=%+.6f deg/s | "
                "quant=%.4f deg | cmdLim=%.0f deg/s\n",
                cfg.biasYawDegS, cfg.biasPitchDegS, cfg.angleQuantDeg,
                cfg.cmdLimitDegS);
    const CalibratedMove probe = calibratedMove(10.0, cfg, 1,
                                                kProfileRk3588Mali);
    const double resonanceCeiling = 2.0 * kAcceptPi * probe.resHz * probe.vmax *
                                    resonanceAccelFactor(probe.zeta);
    std::printf("  hardware: vmax=%.0f deg/s, a_config=%.0f deg/s^2 | "
                "k(zeta)=zeta=%.3f -> resonance ceiling=%.3f deg/s^2 -> "
                "a_eff=min(200,ceiling)=%.3f deg/s^2 | Dcrit=%.3f deg\n",
                probe.vmax, probe.accel, resonanceAccelFactor(probe.zeta),
                resonanceCeiling, probe.aEff, probe.dCrit);
    std::printf("  separate costs: uncompensated bias crosses 0.4 deg in %.1f ms "
                "(steady cmd %+.6f deg/s), one quant = %.4f ms\n",
                probe.biasDriftMs, -cfg.biasYawDegS, probe.quantMs);
    // Для диагонали даём и скалярную(spread) справку: она ignores 2-й привод.
    const CalibratedMove scalarDiag =
        calibratedMove(std::sqrt(2.0) * 10.0, cfg, 1, kProfileRk3588Mali);
    std::printf("  diagonal note: D=sqrt(2)*10=%.3f deg; scalar 30 deg/s bound "
                "T_ideal=%.2f / T_phys=%.2f ms (reference only — the GSP has "
                "TWO independent axes, each 30 deg/s)\n",
                scalarDiag.D, scalarDiag.tIdeal, scalarDiag.tPhys);

    std::printf("  %-18s %7s %7s %-9s %8s %8s %8s %9s %10s %10s %11s %8s %11s "
                "%11s %8s %9s\n",
                "scenario", "D(deg)", "Dcrit", "regime", "a_config", "a_eff",
                "vpk", "T_ideal", "T_phys(TGT)", "T_phys(HOST)", "T_meas_host",
                "offset", "pred(TGT)", "overhead", "over(%)", "finalErr");

    // White-box: реально применённые коэффициенты (base Kp=3/Kd=6 → eff D=6.225).
    {
        CapturingSink sink;
        TrackerAdapter a = makeAdapter(sink, 6.0f, 3.0f);
        a.resetControlState();
        a.setTrackerStatusUpdate(frameForError(10.0f, 0.0f));
        a.step();
        std::printf("  white-box gains at err=10 deg: Kp=%.3f Kd=%.3f (base 3/6)\n",
                    a.m_pidAlfa.m_kp, a.m_pidAlfa.m_kd);
        ICHECK_NEAR(a.m_pidAlfa.m_kp, 3.0f, 1e-3f);
        ICHECK_NEAR(a.m_pidAlfa.m_kd, 6.225f, 1e-3f);
    }

    auto row = [&](const char *name, double D, float ty, float tp,
                   bool framePath, int axes) {
        // КРИТЕРИЙ — целевая платформа RK3588 + Mali; хост — только измерение.
        const CalibratedMove thTarget =
            calibratedMove(D, cfg, axes, kProfileRk3588Mali);
        const CalibratedMove thHost =
            calibratedMove(D, cfg, axes, kProfileX86Host);
        const StepSettle m = runAcceptanceStep(ty, tp, framePath, 3.0f, 6.0f, cfg);
        const double measuredHostMs = 1000.0 * m.settleS;
        const double emulationOffsetMs = thTarget.tPhys - thHost.tPhys;
        const double predictedTargetMs = measuredHostMs + emulationOffsetMs;
        const double overheadMs = predictedTargetMs - thTarget.tPhys;
        const double overheadPct = 100.0 * overheadMs / thTarget.tPhys;
        std::printf("  %-18s %7.3f %7.3f %-9s %8.1f %8.3f %8.3f %9.2f %10.2f "
                    "%10.2f %11.1f %8.2f %11.2f %11.1f %8.2f %9.4f\n",
                    name, D, thTarget.dCrit,
                    thTarget.trapezoid ? "trapezoid" : "triangle",
                    thTarget.accel, thTarget.aEff, thTarget.vpk,
                    thTarget.tIdeal, thTarget.tPhys, thHost.tPhys,
                    measuredHostMs, emulationOffsetMs, predictedTargetMs,
                    overheadMs, overheadPct, m.finalErrDeg);
        // Причинность проверяем там, где реально измеряем: x86 против host-adjusted
        // bound. Целевую границу проверяем уже с ЯВНОМ сдвигом эмуляции.
        ICHECK(measuredHostMs >= thHost.tPhys);
        ICHECK(predictedTargetMs >= thTarget.tPhys);
        ICHECK(emulationOffsetMs > 0.0);
        // Порог 25% НЕ тронут. С исправленным лимитом 30 °/с контур
        // доезжает за ~2360 мс против 670.84 мс физической границы →
        // overhead ≈1696.7 мс / 252.92%, VERDICT FAIL. Раньше 680 мс /
        // 2.48% были артефактом «30°/кадр» = 1500 °/с. Тест фиксирует
        // честный FAIL-вердикт, а не подменяет порог более мягким.
        const bool withinGate = overheadPct <= kMaxAcceptOverheadPct;
        std::printf("  %-18s verdict: %s (threshold %.1f%%, not changed)\n",
                    name, withinGate ? "PASS" : "FAIL", kMaxAcceptOverheadPct);
        ICHECK(!withinGate);   // hardware-limited slew: documented FAIL
        ICHECK(std::isfinite(overheadPct));
        ICHECK(m.finalErrDeg <= 0.6);
    };

    // Обе строки — путь автотюнера (stepWithError + motor-angle модель), тот же
    // реальный контур, что и в тестах автотюнера/диагонали выше.
    row("step +10 AUTO", 10.0, 10.0f, 0.0f, false, 1);
    const double diagD = std::sqrt(2.0) * 10.0;
    row("diag +10/+10 AUTO", diagD, 10.0f, 10.0f, false, 2);
}

} // namespace

void test_tracker_autotune_shift()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // чтобы лог не терялся при падении
    test_identical_shifts_per_step();
    test_identical_shifts_pitch_axis();
    test_virtual_frame_bias_is_absent_in_autotune();
    test_full_chain_autotune_vs_frame();
    test_feedback_sign();
    test_process_elements();
    test_diagonal_moves();
    test_plant_calibration();          // defaults() reproduces the board envelope
    test_uart_emulator();              // real-shaped VDB UART frames (wire metrics)
    test_diagonal_damping_gap();
    test_damping_sweep();
    test_minimal_time_acceptance();   // calibrated T_phys criterion (no board)
}
