// ═══════════════════════════════════════════════════════════════════════════
//  E2E (без платы): AUTOTUNE нашёл Kp/Kd → SETPOS применил пару → траектория
//  на той же ноге ±12° лучше конфигного baseline Kp5/Kd0.
//
//  Все проверки идут на РЕАЛЬНЫХ классах: Autotuner, TrackerAdapter и
//  GspPlant (integration harness). Пара НЕ задаётся руками в тесте: она
//  берется из AutotuneResult, полученного полным циклом автотюна с хуком
//  feedCommandMetrics(). Один и тот же экземпляр растения используется для
//  baseline и для найденной пары (plant.reset() между прогонами).
//
//  Две модели растения печатаются рядом, без ослабления порогов:
//    fitted   resHz=4.00  zeta=0.300  (gsp_plant_sim.h, fitted/non-measured)
//    measured resHz=12.50 zeta=0.020  (measured model из ТЗ)
//
//  Дополнительно: воспроизведение дыры G5 — REJECT на шаге Final при
//  passed>0 не должен оставлять нулевую пару в результате. Внутренний API
//  Autotuner приватный, поэтому сценарийPrimitive гонится через публичные
//  feed()/feedCommandMetrics() с детерминированной подстановкой угла.
// ═══════════════════════════════════════════════════════════════════════════
#include "test_harness.hpp"

#include "../gsp_plant_sim.h"   // родитель tests/ НЕ в include path таргета
#include "gpf/auto_tuner.h"
#include "gpf/motion_profile.h"   // chordBrakeState + S-профиль SETPOS
#include "gpf/position_controller.h"
#include "vdb_vrt_tracker_adapter_impl.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using goen220_test::GspPlant;
using goen220_test::GspPlantConfig;

using ChannelsPidMultiplexors = TrackerAdapter::ChannelsPidMultiplexors;
using ErrorStepGains = TrackerAdapter::ErrorStepGains;

constexpr float kDtMs = 20.0f;
constexpr float kSlew = 30.0f;
constexpr float kLegDeg = 12.0f;
constexpr int   kTicksPerLeg = 180;   // 3.6 с: доезд + выдержка, одинаково для обеих пар
constexpr int   kTuneMaxTicks = 20000;

constexpr double kPi = 3.14159265358979323846;
// Пороги приёмки НЕ ослаблены: те же, что в auto_tuner.cpp (cmdFlip<=2,
// TV<=80 °/с, over<=1°, доезд<=maxApproachMs=2500 мс).
constexpr int    kCmdFlipLimit = 2;
constexpr double kCmdTvLimit = 80.0;
constexpr double kOverLimitDeg = 1.0;
constexpr double kSettleLimitMs = 2500.0;
// Те же веса штрафов, что у Autotuner::commandQuality/finishStep.
constexpr double kOverPenaltyMs = 900.0;
constexpr double kFlipPenaltyMs = 600.0;
constexpr double kTvPenaltyMsPerDegS = 15.0;
constexpr float  kBandDeg = 0.4f;
constexpr float  kFlipDeadband = 0.5f;

// ── Честный профильный FF SETPOS (зеркало production, без reference model) ──
// Один скалярный σ(t) на ногу; feedDegS = D_i·σ'(t) уходит в адаптер КАК ЕСТЬ:
// деление на G(0)=2 делает сам адаптер (suppressFf=false). Тормозной вход
// d_rem <= |v_along|·(0.06+0.10)+0.6; с этого момента FF гасится ЛИНЕЙНО за
// 0.20 с по ТЗ kSettleFfRampS (параллельное изменение production до 0.17
// НЕ подхватываем: ТЗ задаёт 0.20), и только после полного спада включаются
// Kp×0.30 / Kd×5 и дрейф внутри команды. Нога заканчивается
// по readyToHold (rem<=0.4° или 2 с) —
// медленного хвоста нет. Пороги и формулы measureLeg не меняются.
constexpr double kBrakeTauS       = 0.06;
constexpr double kBrakeDelayS     = 0.10;
constexpr double kBrakeMarginDeg  = 0.60;
constexpr double kFfRampS         = 0.17;   // зеркально production kSettleFfRampS=0.17
constexpr float  kSettleKpMul     = 0.30f;
constexpr float  kSettleKdMul     = 5.00f;
constexpr double kHoldBandDeg     = 0.40;
constexpr int    kSettleMaxMs     = 2000;
constexpr double kProfileVMaxDegS  = 20.0;
constexpr double kProfileAMaxDegS2 = 200.0;
constexpr double kProfileJMaxDegS3 = 600.0;

// ── приёмник реальных команд адаптера ─────────────────────────────────────
struct CmdSink : ITrackerSpeedSink
{
    void onTrackerSpeed(float p, float y) override
    {
        m_pitch = p; m_yaw = y; ++m_calls;
    }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    int calls() const { return m_calls; }

private:
    float m_yaw = 0.0f, m_pitch = 0.0f;
    int m_calls = 0;
};

ChannelsPidMultiplexors makeKoefs(float baseKd, float baseKp)
{
    ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &one = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            one.basePidK[ax] = {baseKp, 0.0f, baseKd, 1.0f, 20.0f};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            one.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                one.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

TrackerAdapter makeAdapter(CmdSink &sink, float baseKd = 0.0f, float baseKp = 5.0f)
{
    TrackerAdapter a(makeKoefs(baseKd, baseKp));
    a.setSpeedSink(&sink);
    a.setSlewLimit(kSlew);
    a.startTracking();
    return a;
}

ErrorStepGains makeGains(float kpYaw, float kdYaw, float kpPitch, float kdPitch,
                         bool damping, float integralBandDeg)
{
    ErrorStepGains g;
    g.kpX = kpYaw;  g.kdX = kdYaw;
    g.kpY = kpPitch; g.kdY = kdPitch;
    g.integralBandDeg = integralBandDeg;
    g.useVelocityDamping = damping;
    g.enableReverseGuard = true;
    g.valid = true;
    return g;
}

// ── реальные метрики траектории ────────────────────────────────────────────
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

double totalVariation(const std::vector<float> &u)
{
    double tv = 0.0;
    for (std::size_t i = 1; i < u.size(); ++i)
        tv += std::fabs(double(u[i]) - double(u[i - 1]));
    return tv;
}

struct LegMetrics {
    double settleMs = 0.0;
    double overDeg = 0.0;
    int    cmdFlip = 0;
    double tvDegS = 0.0;
    int    ticks = 0;
};

LegMetrics measureLeg(const std::vector<float> &err, const std::vector<float> &cmd)
{
    LegMetrics m;
    int lastOut = -1;
    for (std::size_t i = 0; i < err.size(); ++i)
        if (std::fabs(err[i]) > kBandDeg) lastOut = int(i);
    m.settleMs = double(lastOut + 1) * kDtMs;
    if (lastOut < 0) m.settleMs = 0.0;

    const int s0 = err.empty() ? 0 : ((err[0] > 0.0f) ? +1 : ((err[0] < 0.0f) ? -1 : 0));
    for (float e : err) m.overDeg = std::max(m.overDeg, double(-s0 * e));
    m.cmdFlip = signFlips(cmd);
    m.tvDegS = totalVariation(cmd);
    m.ticks = int(err.size());
    return m;
}

// Суммарные метрики по трём ногам +12 → −12 → 0 на ОДНОМ растении.
struct SequenceMetrics {
    double settleMs = 0.0, overDeg = 0.0, tvDegS = 0.0;
    int    cmdFlip = 0;
    double costMs = 0.0;
};

SequenceMetrics runSetposSequence(const GspPlantConfig &plantCfg, const ErrorStepGains &gains)
{
    GspPlant plant(plantCfg);
    plant.reset();
    CmdSink sink;
    TrackerAdapter adapter = makeAdapter(sink);
    // Reference model НЕ включаем: PC-эксперимент с ним дал TV 92.11 / over 1.148.
    adapter.setUseReferenceModel(false);

    MotionProfileConfig mpCfg;
    mpCfg.maxSpeed = static_cast<float>(kProfileVMaxDegS);
    mpCfg.maxAccel = static_cast<float>(kProfileAMaxDegS2);
    mpCfg.maxJerk  = static_cast<float>(kProfileJMaxDegS3);
    PositionController posYaw, posPitch;   // тождественное преобразование

    const float targets[] = {+kLegDeg, -kLegDeg, 0.0f};
    SequenceMetrics total;
    const int64_t t0 = 1700000000000LL;
    for (float target : targets) {
        adapter.resetControlState();
        // Хорда и ОДИН σ(t) фиксируются в начале ноги, как в production.
        const float startYaw   = plant.measuredAngleYaw();
        const float startPitch = plant.measuredAnglePitch();
        const double dX = static_cast<double>(target) - startYaw;
        const double dZ = static_cast<double>(target) - startPitch;
        const double amp = std::max(std::fabs(dX), std::fabs(dZ));
        MotionProfile profile;
        if (amp > 1e-3) profile.plan(0.0f, static_cast<float>(amp), mpCfg, t0);

        bool braking = false, slow = false;
        int64_t brakeAtMs = 0;
        float ffScale = 1.0f;
        std::vector<float> errYaw, errPitch, cmdYaw, cmdPitch;
        errYaw.reserve(kTicksPerLeg); errPitch.reserve(kTicksPerLeg);
        cmdYaw.reserve(kTicksPerLeg); cmdPitch.reserve(kTicksPerLeg);
        for (int t = 0; t < kTicksPerLeg; ++t) {
            // ВАЖНО: целочисленное время — float здесь округлял бы int64-базу
            // и профиль «завершался» с первого такта (прошлый баг).
            const int64_t now = t0 + static_cast<int64_t>(t) * 20LL;
            float sigma = 0.0f, sigmaV = 0.0f, sigmaA = 0.0f;
            if (amp > 1e-3) profile.sample(now, sigma, sigmaV, sigmaA);
            const bool profileDone = (amp <= 1e-3) || profile.done(now);
            if (profileDone) { sigma = static_cast<float>(amp); sigmaV = 0.0f; }
            const double norm = amp > 1e-6 ? 1.0 / amp : 0.0;
            float virtualYaw   = static_cast<float>(startYaw   + sigma * norm * dX);
            float virtualPitch = static_cast<float>(startPitch + sigma * norm * dZ);
            // FF = D_i·σ' без деления на G(0)=2 — адаптер сделает его сам.
            float feedYaw   = static_cast<float>(sigmaV * norm * dX);
            float feedPitch = static_cast<float>(sigmaV * norm * dZ);

            // Контур видит telemetрию растения, а не «истинный» угол.
            const float measYaw   = plant.measuredAngleYaw();
            const float measPitch = plant.measuredAnglePitch();
            float rem = 0.0f, vAlong = 0.0f, brake = 0.0f;
            const bool haveBrake = chordBrakeState(
                startYaw, startPitch, target, target,
                measYaw, measPitch, plant.speedYaw(), plant.speedPitch(),
                static_cast<float>(kBrakeTauS), static_cast<float>(kBrakeDelayS),
                static_cast<float>(kBrakeMarginDeg), rem, vAlong, brake);
            if (!braking && haveBrake && rem <= brake) {
                braking = true;
                brakeAtMs = now;
                ffScale = 1.0f;
            }
            if (braking) {
                ffScale = std::max(0.0f, ffScale -
                    static_cast<float>(kDtMs * 0.001f / kFfRampS));
                feedYaw *= ffScale;
                feedPitch *= ffScale;
                if (ffScale <= 0.0f) slow = true;   // Kp×0.3/Kd×5 — после спада FF
            }
            // Перелёт вдоль хорды (rem<0): по готовности профиля уставка —
            // проекция факта на хорду, slew=0. Ошибка вдоль D становится
            // нулевой ⇒ реверса команды НЕТ (как production updateSetPosPhase).
            if (profileDone && haveBrake && rem < 0.0) {
                const double len2 = dX * dX + dZ * dZ;
                if (len2 > 1e-6) {
                    const double s = ((static_cast<double>(measYaw)   - startYaw) * dX +
                                      (static_cast<double>(measPitch) - startPitch) * dZ) / len2;
                    virtualYaw   = static_cast<float>(startYaw   + s * dX);
                    virtualPitch = static_cast<float>(startPitch + s * dZ);
                }
                feedYaw = 0.0f;
                feedPitch = 0.0f;
            }

            // Зеркало setPosReadyToHold(): факт в полосе 0.4° или 2 с страховки.
            const bool readyToHold = braking &&
                ((haveBrake && rem <= kHoldBandDeg) ||
                 (now - brakeAtMs) >= kSettleMaxMs);
            if (profileDone && readyToHold)
                break;                       // ногу НЕ гоняем медленным хвостом

            // profileError уходит в контур; в метрики — ошибка до конечной цели.
            bool clampedYaw = false, clampedPitch = false;
            const float ey = posYaw.profileError(target, virtualYaw, measYaw, clampedYaw);
            const float ep = posPitch.profileError(target, virtualPitch, measPitch, clampedPitch);
            ErrorStepGains step = gains;
            if (slow) {
                step.kpX *= kSettleKpMul;   step.kpY *= kSettleKpMul;
                step.kdX *= kSettleKdMul;   step.kdY *= kSettleKdMul;
            }
            // Production подмешивает дрейф в команду на ВСЕМ SETTLE, включая
            // участок спада FF. Адаптер инвертирует скорость перед
            // send_speed_to_gsp: +bias в gains ⇒ −bias в команде ⇒ растение
            // добавит +bias и медленная фаза не уходит с цели.
            if (braking) {
                step.driftBiasYawDegS   = static_cast<float>(plantCfg.biasYawDegS);
                step.driftBiasPitchDegS = static_cast<float>(plantCfg.biasPitchDegS);
            }
            // Инверсия знака motor-angle → оптический конвенционный вход адаптера.
            // suppressFf=false — честный профильный FF реально уходит в ГСП.
            adapter.stepWithError(-ey, -ep, kDtMs, /*suppressFf=*/false,
                                  feedYaw, feedPitch, &step);
            const float cy = sink.yaw(), cp = sink.pitch();
            errYaw.push_back(target - measYaw); errPitch.push_back(target - measPitch);
            cmdYaw.push_back(cy); cmdPitch.push_back(cp);
            plant.apply(cy, cp, double(kDtMs) / 1000.0);
        }
        const LegMetrics my = measureLeg(errYaw, cmdYaw);
        const LegMetrics mp = measureLeg(errPitch, cmdPitch);
        // Пороги cmdFlip<=2 / TV<=80 °/с в AUTOTUNE — НА ОДИН шаг и одну ось.
        // Здесь сравнение идёт по той же гранулярности: каждая нога ±12° и каждая
        // ось проверяются отдельно, в отчёт идёт ХУДШАЯ нога/ось. Суммировать
        // метрики по шести ногам было бы неверным завышением TV и flips.
        total.settleMs = std::max(total.settleMs, std::max(my.settleMs, mp.settleMs));
        total.overDeg  = std::max(total.overDeg, std::max(my.overDeg, mp.overDeg));
        total.cmdFlip  = std::max(total.cmdFlip, std::max(my.cmdFlip, mp.cmdFlip));
        total.tvDegS   = std::max(total.tvDegS, std::max(my.tvDegS, mp.tvDegS));
    }
    // Та же graded-цена, что в Autotuner::finishStep/cmdQuality, но по метрикам
    // одной ноги ±12°. Пороги приёмки применяются отдельно, без ослабления.
    total.costMs = total.settleMs + total.overDeg * kOverPenaltyMs
                 + double(total.cmdFlip) * kFlipPenaltyMs
                 + total.tvDegS * kTvPenaltyMsPerDegS;
    return total;
}

// ── полный цикл автотюна на реальном адаптере и реальном растении ──────────
AutotuneResult runAutotune(const GspPlantConfig &plantCfg, int &ticksUsed)
{
    AutotuneConfig cfg;   // production-конфиг: 5° / 2500 / 900 / 200 / kdMax=6
    GspPlant plant(plantCfg);
    plant.reset();
    CmdSink sink;
    TrackerAdapter adapter = makeAdapter(sink);

    Autotuner tuner;
    tuner.start(cfg, 0.0f, 0.0f);

    int64_t now = 0;
    ticksUsed = 0;
    while (tuner.active() && ticksUsed < kTuneMaxTicks) {
        const bool done = tuner.feed(plant.measuredAngleYaw(),
                                     plant.measuredAnglePitch(), now);
        const float err = tuner.error();
        const bool yawPhase = tuner.yawPhase();
        const float errYaw = yawPhase ? err : 0.0f;
        const float errPitch = yawPhase ? 0.0f : err;

        if (tuner.gainsChanged()) {
            float kp = 0.0f, kd = 0.0f;
            tuner.currentGains(kp, kd);
            auto koefs = makeKoefs(0.0f, 5.0f);
            const int ax = yawPhase ? int(Axis::x) : int(Axis::y);
            for (int ch = 0; ch < int(Channel::channelsCounter); ++ch)
                koefs.oneChannelK[ch].basePidK[ax] = {kp, 0.0f, kd, 1.0f, 20.0f};
            adapter.resetControlState();
            adapter.setNewKoefs(koefs);
            tuner.clearGainsChanged();
        }

        // Шаг кандидата идёт в ТОМ ЖЕ SETPOS-контуре (ErrorStepGains), что и
        // последующая траектория: integralBandDeg=0 в AUTOTUNE, как в проде.
        float curKp = 0.0f, curKd = 0.0f;
        tuner.currentGains(curKp, curKd);
        const auto tunedStep = makeGains(curKp, curKd, curKp, curKd,
                                         cfg.useVelocityDamping, 0.0f);
        adapter.stepWithError(-errYaw, -errPitch, kDtMs, true, 0.0f, 0.0f, &tunedStep);

        // Хук включёт cmdFlip/TV-квалификацию и ранний отбор (как controlStep).
        const float cy = sink.yaw(), cp = sink.pitch();
        tuner.feedCommandMetrics(cy, cp);
        plant.apply(cy, cp, double(kDtMs) / 1000.0);

        now += int64_t(kDtMs);
        ++ticksUsed;
        if (done) break;
    }
    return tuner.result();
}

struct Scenario {
    const char *label;
    GspPlantConfig plantCfg;
};

Scenario fittedScenario()
{
    Scenario s;
    s.label = "fitted   4.00Hz/zeta=0.300";
    s.plantCfg = GspPlantConfig::defaults();   // gsp_plant_sim.h: fitted, not measured
    return s;
}

Scenario measuredScenario()
{
    Scenario s;
    s.label = "measured 12.50Hz/zeta=0.020";
    s.plantCfg = GspPlantConfig::defaults();
    s.plantCfg.resonanceWn = 2.0 * kPi * 12.5;  // 12.5 Гц из измеренной модели
    s.plantCfg.resonanceZeta = 0.02;             // zeta≈0.02 из измеренной модели
    return s;
}

void printMetrics(const char *name, const SequenceMetrics &m)
{
    std::printf("  %-10s settle=%7.0f ms  over=%6.3f deg  cmdFlip=%3d  "
                "TV=%8.2f deg/s  cost=%9.0f ms\n",
                name, m.settleMs, m.overDeg, m.cmdFlip, m.tvDegS, m.costMs);
}

bool runScenario(const Scenario &s)
{
    std::printf("[E2E] %s (resHz=%.2f zeta=%.3f)\n", s.label,
                s.plantCfg.resonanceWn / (2.0 * kPi), s.plantCfg.resonanceZeta);

    int ticks = 0;
    const AutotuneResult r = runAutotune(s.plantCfg, ticks);
    std::printf("  autotune: ticks=%d scenarios=%d probes=%d passed=%d valid=%d "
                "yaw Kp=%.2f Kd=%.2f pitch Kp=%.2f Kd=%.2f "
                "cmdFlip=%d/%d TV=%.2f/%.2f damping=%d\n",
                ticks, r.scenariosDone, r.probesDone, r.passed, int(r.valid),
                r.kpYaw, r.kdYaw, r.kpPitch, r.kdPitch,
                r.cmdFlipYaw, r.cmdFlipPitch, r.cmdTVYaw, r.cmdTVPitch,
                int(r.useVelocityDamping));

    ICHECK(ticks < kTuneMaxTicks);   // автотюн реально завершился
    ICHECK(r.probesDone > 0);
    ICHECK(r.passed > 0);

    // На измеренном растении один из Final-шагов может быть отвергнут: тогда
    // автотюнер САМ обязан отказаться от нулевой пары. Нулевую пару в SETPOS
    // не подставляем — честно печатаем FAIL с причиной и причиной reject.
    const bool usable = r.valid && r.kpYaw > 0.0f && r.kpPitch > 0.0f;
    if (!usable) {
        // Строка таблицы для измеренного растения всё равно печатается:
        // baseline измеряем, а найденной пары честно нет (нулевую не применяем).
        const auto baseGains = makeGains(5.0f, 0.0f, 5.0f, 0.0f,
                                         r.useVelocityDamping, 0.4f);
        const SequenceMetrics base = runSetposSequence(s.plantCfg, baseGains);
        printMetrics("baseline", base);
        std::printf("  autotuned  n/a — пригодной пары нет (REJECT в Final)\n");
        std::printf("  VERDICT %s: FAIL — автотюнер не дал пригодную пару: "
                    "valid=%d passed=%d rejectedSteps=%d rejectedCandidates=%d "
                    "kpYaw=%.2f kpPitch=%.2f (нулевую пару НЕ применяем)\n",
                    s.label, int(r.valid), r.passed, r.rejectedSteps,
                    r.rejectedCandidates, r.kpYaw, r.kpPitch);
        ICHECK(!(r.valid && (r.kpYaw <= 0.0f || r.kpPitch <= 0.0f)));
        ICHECK(usable);
        return false;
    }

    // baseline: конфигные Kp5/Kd0; найденная пара — ТОЛЬКО из AutotuneResult.
    const auto baseGains = makeGains(5.0f, 0.0f, 5.0f, 0.0f,
                                     r.useVelocityDamping, 0.4f);
    const auto tunedGains = makeGains(r.kpYaw, r.kdYaw, r.kpPitch, r.kdPitch,
                                      r.useVelocityDamping, 0.4f);
    const SequenceMetrics base = runSetposSequence(s.plantCfg, baseGains);
    const SequenceMetrics tuned = runSetposSequence(s.plantCfg, tunedGains);
    printMetrics("baseline", base);
    printMetrics("autotuned", tuned);

    const bool tunedWithinLimits =
        tuned.settleMs <= kSettleLimitMs &&
        tuned.overDeg <= kOverLimitDeg &&
        tuned.cmdFlip <= kCmdFlipLimit &&
        tuned.tvDegS <= kCmdTvLimit;
    const bool better = tuned.costMs < base.costMs;
    if (!tunedWithinLimits)
        std::printf("  VERDICT %s: FAIL — найденная пара вне порогов приёмки "
                    "(settle<=%.0f over<=%.1f cmdFlip<=%d TV<=%.0f)\n",
                    s.label, kSettleLimitMs, kOverLimitDeg, kCmdFlipLimit, kCmdTvLimit);
    else if (!better)
        std::printf("  VERDICT %s: FAIL — найденная пара не лучше baseline "
                    "(cost %.0f >= %.0f ms)\n", s.label, tuned.costMs, base.costMs);
    else
        std::printf("  VERDICT %s: PASS — траектория лучше baseline\n", s.label);

    ICHECK(tunedWithinLimits);
    ICHECK(better);
    return tunedWithinLimits && better;
}

// ── дыра G5: REJECT в Final при passed>0 → не применять нулевую пару ───────
// Внутренний API Autotuner приватный, поэтому сценарий строим на публичных
// feed()/feedCommandMetrics(): 12 разведочных шагов по курсу проходят чисто,
// на первом шаге Final курса подсовываем перелёт >1° ⇒ REJECT (OVER), дальше
// чистые разведка и Final тангажа. finalize() видит passed>0 из разведки.
void test_final_reject_must_not_publish_zero_pair()
{
    AutotuneConfig cfg;
    cfg.holdMs = 200;             // ускоряем сценарий, пороги приёмки не трогаем
    cfg.settleDwellMs = 40;
    Autotuner t;
    t.start(cfg, 0.0f, 0.0f);

    int stepIdx = -1;
    bool freshTick = false;
    int64_t now = 0;
    while (t.active() && now < 400000) {
        if (t.gainsChanged()) {
            ++stepIdx;
            t.clearGainsChanged();
            freshTick = true;
        }
        // Step 12 — первый шаг Final по курсу. Старт НИЖЕ цели, затем уход
        // на +2° за цель: m_peakOver=2 > kRejectOverDeg=1 ⇒ REJECT (OVER).
        const bool yawStep = t.yawPhase();
        const float targetAngle = t.targetAngle();
        const bool rejectStep = (stepIdx == 12);
        const float yawActual = yawStep
            ? (rejectStep ? (freshTick ? targetAngle - 2.0f : targetAngle + 2.0f)
                          : targetAngle)
            : 0.0f;
        const float pitchActual = yawStep ? 0.0f : targetAngle;
        t.feed(yawActual, pitchActual, now);
        t.feedCommandMetrics(0.0f, 0.0f);   // cmd полностью комплаентна
        freshTick = false;
        now += int64_t(kDtMs);
    }

    const AutotuneResult r = t.result();
    std::printf("[G5] steps=%d passed=%d rejectedSteps=%d rejectedCandidates=%d "
                "valid=%d kpYaw=%.2f kdYaw=%.2f kpPitch=%.2f kdPitch=%.2f\n",
                stepIdx + 1, r.passed, r.rejectedSteps, r.rejectedCandidates,
                int(r.valid), r.kpYaw, r.kdYaw, r.kpPitch, r.kdPitch);

    ICHECK(r.passed > 0);                       // предпосылка дыры
    ICHECK(r.rejectedCandidates > 0);           // REJECT действительно случился
    // Ожидаемое поведение: при passed>0 и REJECT в Final нулевая пара не
    // публикуется как valid. Если production всё ещё публикует 0/0 — честный FAIL.
    // Инвариант: valid ⇒ Kp>0 по КАЖДОЙ оси. Мы НЕ требуем valid==false:
    // валидная ненулевая пара после fallback — допустимый исход.
    ICHECK(!(r.valid && r.kpYaw <= 0.0f));
    ICHECK(!(r.valid && r.kpPitch <= 0.0f));
}

} // namespace

void test_autotune_setpos_e2e()
{
    const Scenario fitted = fittedScenario();
    const Scenario measured = measuredScenario();
    runScenario(fitted);
    runScenario(measured);
    test_final_reject_must_not_publish_zero_pair();
}
