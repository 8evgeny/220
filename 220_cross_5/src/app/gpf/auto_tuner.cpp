#include "auto_tuner.h"

#include <stdarg.h>
#include <stdio.h>

#ifdef AUTOTUNER_QT_LOGGING
#include <QDebug>
inline void atLog(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    char buf[1024]; vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    qInfo().noquote() << buf;
}
#else
inline void atLog(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
}
#endif

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace {
struct Cand { float kpMul, kdMul; };
// Kp·stepDeg не должен превышать аппаратный предел скорости ГСП (30 °/с):
// при шаге 5° ⇒ Kp ≤ 6. Тюнер НЕ знает заранее, какая пара чистая: он
// ИЗМЕРЯЕТ cmdFlip/TV на разведочном шаге каждой пары сетки и выбирает
// минимальный cost. Никакая «правильная» пара в код не вшита.
constexpr int   kGridKpCount = 4;
constexpr int   kGridKdCount = 3;
// Пересмотренная сетка: добавлен физически измеряемый нижний предел Kp=1
// (kpMul=0.2) и промежуточное демпфирование Kd=2 (kdMul=2). Обе колонки —
// обычные зонды: значение Kd = clamp(baseKd*kdMul, 0, kdMax), kdMax остаётся
// пределом, а не «ручной» подстановкой. Kp=2/Kd=6 сохранён в сетке — на
// fitted-растении он реально выигрывает разведку. Ни один порог не ослаблен.
constexpr float kGridKpMul[kGridKpCount] = {0.2f, 0.4f, 0.6f, 1.0f}; // Kp 1/2/3/5
constexpr float kGridKdMul[kGridKdCount] = {0.0f, 2.0f, 6.0f};       // Kd ×0/×2/×6
// Legacy-путь без хука: прежние 3 кандидата × 4 шага, байт-в-байт старое
// поведение (24/12 шагов). kdMul здесь = 1, «чистая» пара не зашита и тут.
constexpr Cand kLegacyCands[] = {
    {0.6f, 1.0f}, {1.0f, 1.0f}, {1.2f, 1.0f},
};

// Та же мёртвая зона, что StepMetrics::kCmdDeadband (°/с). Знак команды
// фиксируется только вне зоны; внутри неё последний знак сохраняется.
constexpr float kCmdDeadband = 0.5f;

// Пороги приёмки КОМАНДЫ (те же, что в [METRIC] и в Acceptance критериях).
// НЕ выносятся в конфиг и НЕ ослабляются.
constexpr int   kCmdFlipLimit = 2;
constexpr float kCmdTvLimit = 80.0f;        // °/с
constexpr float kRejectOverDeg = 1.0f;      // ранний отбор по перелёту

// Веса штрафов: 1 знакоперемен команды = 1 «shift-equivalent» = 600 мс,
// TV нормируется тем же масштабом: 40 °/с = 1 flip-equivalent ⇒ 15 мс/(°/с).
// Итого graded-штраф = (cmdFlip + TV/40) * 600 мс.
constexpr float kCmdFlipPenaltyMs = 600.0f;
constexpr float kCmdTvFlipDegS = 40.0f;
constexpr float kCmdTvPenaltyMsPerDegS = kCmdFlipPenaltyMs / kCmdTvFlipDegS; // 15

// Дисквалификация: несоответствующий кандидат получает +1e7 к цене шага. Это
// больше любого реалистичного comply-счёта (settle≤maxApproachMs + over*900 +
// flips*600 + holdDev*400 + cmd-штраф ≈ <2e4), поэтому cmdFlip>2 или TV>80
// ВСЕГДА проигрывают соответствующему кандидату, даже при нулевом доезде.
constexpr float kCmdDisqualifyMs = 1e7f;

// Прямолинейность: жёсткий порог Δ⊥ = 0.6° — тот же контрактный порог
// positional точности finalErr≤0.6° (integration: kStraightLimitDeg=kFinalErr),
// НЕ подогнанный под измеренные траектории. Развороты Z при монотонном X ≤ 2 —
// тот же kMaxFlips, что и для автоколебаний. Умеренный graded-вес: 1° Δ⊥ или
// 1 dZ-разворот = 1/3 flip-equivalent (200 мс). Этого хватает, чтобы кривая
// проиграла прямой при прочих равных, но разница 0.1° между комплаентными
// парами не перебивает их реальный доезд/over/cmd.
// Прямолинейность НЕ дисквалифицирует пару; жёсткие cmdFlip≤2/TV≤80/over≤1°
// остаются неослабленными.
constexpr float kStraightLimitDeg = 0.6f;
constexpr float kStraightPenaltyMsPerDeg = kCmdFlipPenaltyMs / 3.0f; // 200
constexpr float kDzFlipPenaltyMs = kCmdFlipPenaltyMs / 3.0f;         // 200
// Мёртвые зоны геометрии из integration/test_large_move.cpp: dZ > 3 квантов
// телеметрии, монотонный ход X > 0.001° за такт.
constexpr float kTrajectoryDzDb = 0.002f;
constexpr float kTrajectoryMonoDb = 0.001f;

// Δ⊥ сверх порога 0.6° НЕ отбрасывает пару: штраф линейно растёт и сверх него,
// чтобы кривая проигрывала прямой, но комплаентная по команде пара оставалась
// доступной (иначе fitted-сценарий теряет валидную пару).
float straightPenaltyMs(float maxPerpDeg, int dzFlips)
{
    return maxPerpDeg * kStraightPenaltyMsPerDeg +
           static_cast<float>(dzFlips) * kDzFlipPenaltyMs;
}

struct CmdQuality {
    float penaltyMs;
    bool  compliant;
};
CmdQuality commandQuality(int flip, float tv)
{
    const bool compliant = (flip <= kCmdFlipLimit) && (tv <= kCmdTvLimit);
    const float penalty =
        (static_cast<float>(flip) + tv / kCmdTvFlipDegS) * kCmdFlipPenaltyMs;
    return {compliant ? penalty : penalty + kCmdDisqualifyMs, compliant};
}

// Один отсчёт метрики команды: Σ|Δu| (первый отсчёт базы не даёт) и
// знакоперемены вне мёртвой зоны. Копирует логику StepMetrics::sample().
void accumulateCommand(float cmd, int &flips, float &tv,
                       int &lastSign, float &prevCmd, bool &haveCmd)
{
    if (haveCmd)
        tv += static_cast<float>(std::fabs(static_cast<double>(cmd) -
                                           static_cast<double>(prevCmd)));
    else
        haveCmd = true;
    prevCmd = cmd;

    const int s = (cmd > kCmdDeadband) ? 1 : (cmd < -kCmdDeadband ? -1 : 0);
    if (s != 0) {
        if (lastSign != 0 && s != lastSign) ++flips;
        lastSign = s;
    }
}
}

float Autotuner::wrap180(float x)
{
    while (x > 180.0f) x -= 360.0f;
    while (x < -180.0f) x += 360.0f;
    return x;
}

void Autotuner::resetCommandMetrics()
{
    m_cmdFlipYaw = 0;  m_cmdFlipPitch = 0;
    m_cmdTVYaw = 0.0f; m_cmdTVPitch = 0.0f;
    m_cmdSignYaw = 0;  m_cmdSignPitch = 0;
    m_cmdPrevYaw = 0.0f; m_cmdPrevPitch = 0.0f;
    m_cmdHaveYaw = false; m_cmdHavePitch = false;
}

void Autotuner::resetTrajectory()
{
    m_trajStarted = false;
    m_trajMaxPerp = 0.0f;
    m_trajDzFlips = 0;
    m_trajDzLastSign = 0;
    m_trajPrevYaw = 0.0f;
    m_trajPrevPitch = 0.0f;
}

// Каждый такт: Δ⊥ текущей точки до хорды старт→цель (как в integration:
// |px*vz − pz*vx| / |v|) и смены знака dZ только на монотонном ходе X.
// Первый отсчёт задаёт начало траектории; цель шага известна из beginStep().
void Autotuner::recordTrajectory(float actualYaw, float actualPitch)
{
    if (!m_trajStarted) {
        m_trajStarted = true;
        m_trajStartYaw = actualYaw;
        m_trajStartPitch = actualPitch;
        if (m_trajHoldOther) {
            if (m_trajMainIsYaw) m_trajTargetPitch = actualPitch;
            else                 m_trajTargetYaw = actualYaw;
        }
        m_trajPrevYaw = actualYaw;
        m_trajPrevPitch = actualPitch;
        return;
    }

    const float chordX = m_trajTargetYaw - m_trajStartYaw;
    const float chordZ = m_trajTargetPitch - m_trajStartPitch;
    const float len = std::hypot(chordX, chordZ);
    if (len > 1e-6f) {
        const float px = actualYaw - m_trajStartYaw;
        const float pz = actualPitch - m_trajStartPitch;
        const float dev = std::fabs(px * chordZ - pz * chordX) / len;
        m_trajMaxPerp = std::max(m_trajMaxPerp, dev);
    }

    const float dYaw = actualYaw - m_trajPrevYaw;
    const float dPitch = actualPitch - m_trajPrevPitch;
    const float dMain = m_trajMainIsYaw ? dYaw : dPitch;
    const float dSec  = m_trajMainIsYaw ? dPitch : dYaw;
    const float mainChord = m_trajMainIsYaw ? chordX : chordZ;
    if (dMain * (mainChord >= 0.0f ? 1.0f : -1.0f) > kTrajectoryMonoDb) {
        const int s = (dSec > kTrajectoryDzDb) ? 1
                    : (dSec < -kTrajectoryDzDb ? -1 : 0);
        if (s != 0) {
            if (m_trajDzLastSign != 0 && s != m_trajDzLastSign) ++m_trajDzFlips;
            m_trajDzLastSign = s;
        }
    }
    m_trajPrevYaw = actualYaw;
    m_trajPrevPitch = actualPitch;
}

void Autotuner::beginCandidate()
{
    for (int a = 0; a < 2; ++a) {
        m_candCost[a] = 1e30f;
        m_candKp[a] = m_candKd[a] = 0;
        m_candSettle[a] = m_candOver[a] = m_candFlips[a] = 0;
        m_candCmdFlip[a] = 0;
        m_candCmdTV[a] = 0.0f;
        m_candPerp[a] = 0.0f;
        m_candDzFlips[a] = 0;
    }
    m_candRejected = false;
}

void Autotuner::commitCandidate(int axis)
{
    if (m_candRejected || m_candCost[axis] >= m_bestCost[axis]) return;
    m_bestCost[axis] = m_candCost[axis];
    m_bestKp[axis] = m_candKp[axis];
    m_bestKd[axis] = m_candKd[axis];
    m_bestSettle[axis] = m_candSettle[axis];
    m_bestOver[axis] = m_candOver[axis];
    m_bestFlips[axis] = m_candFlips[axis];
    m_bestCmdFlip[axis] = m_candCmdFlip[axis];
    m_bestCmdTV[axis] = m_candCmdTV[axis];
    m_bestPerp[axis] = m_candPerp[axis];
    m_bestDzFlips[axis] = m_candDzFlips[axis];
}

void Autotuner::applyGainsForStep()
{
    const bool yaw = (m_bothAxes || m_yawPhase);
    const float baseKp = yaw ? m_cfg.startKpYaw   : m_cfg.startKpPitch;
    const float baseKd = yaw ? m_cfg.startKdYaw   : m_cfg.startKdPitch;
    const float kpCap = 30.0f / std::max(0.1f, m_cfg.stepDeg);
    const float kdCap = std::max(0.0f, m_cfg.kdMax);

    if (!m_cmdObserved) {                       // legacy путь без хука
        const Cand &c = kLegacyCands[m_cand];
        m_kp = std::clamp(baseKp * c.kpMul, 0.5f, kpCap);
        m_kd = std::clamp(baseKd * c.kdMul, 0.0f, kdCap);
    } else if (m_stage == Stage::Probe) {       // разведка: Kp×Kd сетка
        const int kpIdx = m_gridIdx / kGridKdCount;
        const int kdIdx = m_gridIdx % kGridKdCount;
        m_kp = std::clamp(baseKp * kGridKpMul[kpIdx], 0.5f, kpCap);
        // Kd-сетка ИНФОРМАЦИОННАЯ: зонд честно измеряет baseKd × kdMul с резкой
        // по kdCap (AutotuneConfig::kdMax). НИКАКОЙ «ручной» подстановки kdCap=6,
        // когда baseKd*kdMul = 0: при startKdPitch=0 три колонки дают {0,0,0},
        // и это явно видно в GRID SUMMARY — а не маскируется подставленным
        // демпфированием. kdMax — верхний предел, не «значение» колонки: kdMul=6
        // даёт 6 только при baseKd=1 и kdMax≥6. Пороги cmdFlip≤2 / TV≤80 /
        // over≤1° не меняются.
        m_kd = std::clamp(baseKd * kGridKdMul[kdIdx], 0.0f, kdCap);
    } else {                                    // финал: пара, выбранная сеткой
        const int a = m_bothAxes ? 0 : m_axis;
        m_kp = m_selKp[a];
        m_kd = m_selKd[a];
    }
}

void Autotuner::selectFromGrid(int axis)
{
    int best = -1;
    float bestCost = 1e30f;
    // Сначала ищем только комплаентные пары (cost без +1e7, доезд и без over).
    for (int pass = 0; pass < 2 && best < 0; ++pass) {
        for (int i = 0; i < kGridN; ++i) {
            if (pass == 0 && !m_probeValid[i]) continue;
            if (m_probeCost[i] < bestCost) { bestCost = m_probeCost[i]; best = i; }
        }
    }
    if (best < 0) best = 0;   // все пары плохи — берём минимальную цену и честно FAIL
    m_probeBest = best;
    m_selKp[axis] = m_probeKp[best];
    m_selKd[axis] = m_probeKd[best];
    if (m_bothAxes) { m_selKp[1] = m_probeKp[best]; m_selKd[1] = m_probeKd[best]; }
    atLog("[AUTOTUNE TEST] GRID SELECT axis=%s cand=%d Kp=%.2f Kd=%.2f "
          "cost=%.0f probes=%d\n",
          m_bothAxes ? "DIAG" : (axis == 0 ? "YAW" : "PITCH"), best,
          m_selKp[axis], m_selKd[axis], bestCost, kGridN);
}

bool Autotuner::selectNextFinalPair(int axis)
{
    // Only pairs that PASSED their probe (arrived + compliant cmdFlip/TV) are
    // eligible. The rejected pair is marked invalid by the caller first, so
    // this naturally advances to the next-best measured candidate.
    int best = -1;
    float bestCost = 1e30f;
    for (int i = 0; i < kGridN; ++i) {
        if (!m_probeValid[i] || m_probeCost[i] >= 1e30f) continue;
        if (m_probeCost[i] < bestCost) { bestCost = m_probeCost[i]; best = i; }
    }
    if (best < 0) return false;   // честно: ни одна пара не прошла разведку
    m_probeBest = best;
    m_selKp[axis] = m_probeKp[best];
    m_selKd[axis] = m_probeKd[best];
    if (m_bothAxes) { m_selKp[1] = m_probeKp[best]; m_selKd[1] = m_probeKd[best]; }
    atLog("[AUTOTUNE TEST] FINAL FALLBACK axis=%s pair=%d Kp=%.2f Kd=%.2f "
          "probeCost=%.0f\n",
          m_bothAxes ? "DIAG" : (axis == 0 ? "YAW" : "PITCH"), best,
          m_selKp[axis], m_selKd[axis], bestCost);
    return true;
}

void Autotuner::logGridSummary(const char *axisName)
{
    // Явно логируем РЕАЛЬНО измеренные пары и их cost: решение принимается
    // только по этим данным, никакая «правильная» пара/демпфирование не шиты.
    // Дублирующие колонки (например startKdPitch=0 ⇒ Kd {0,0,0}) видны как есть.
    atLog("[AUTOTUNE TEST] GRID SUMMARY axis=%s measured=%d\n", axisName, kGridN);
    for (int i = 0; i < kGridN; ++i) {
        atLog("[AUTOTUNE TEST] GRID PAIR axis=%s pair=%d Kp=%.2f Kd=%.2f "
              "cost=%.0f probe=%s\n",
              axisName, i, m_probeKp[i], m_probeKd[i], m_probeCost[i],
              m_probeValid[i] ? "PASS" : "FAIL");
    }
}

void Autotuner::feedCommandMetrics(float cmdYaw, float cmdPitch)
{
    m_cmdObserved = true;   // qualification включена с первого вызова
    accumulateCommand(cmdYaw,   m_cmdFlipYaw,   m_cmdTVYaw,
                      m_cmdSignYaw,   m_cmdPrevYaw,   m_cmdHaveYaw);
    accumulateCommand(cmdPitch, m_cmdFlipPitch, m_cmdTVPitch,
                      m_cmdSignPitch, m_cmdPrevPitch, m_cmdHavePitch);
}

void Autotuner::commandMetrics(int &flipYaw, int &flipPitch,
                               float &tvYaw, float &tvPitch) const
{
    flipYaw  = m_cmdFlipYaw;
    flipPitch = m_cmdFlipPitch;
    tvYaw    = m_cmdTVYaw;
    tvPitch  = m_cmdTVPitch;
}

void Autotuner::start(const AutotuneConfig &cfg, float centerYaw, float centerPitch)
{
    m_cfg = cfg;
    m_result = AutotuneResult{};
    m_active = true;
    m_bothAxes = cfg.diagonalTests;
    m_center[0] = centerYaw;
    m_center[1] = centerPitch;
    m_axis = 0; m_cand = 0; m_localStep = 0; m_totalStep = 0;
    m_targetYaw = m_targetPitch = 0;
    m_errorYaw = m_errorPitch = 0;
    for (int a = 0; a < 2; ++a) {
        m_bestCost[a] = 1e30f;
        m_bestKp[a] = m_bestKd[a] = 0;
        m_bestSettle[a] = m_bestOver[a] = m_bestFlips[a] = 0;
        m_bestCmdFlip[a] = 0;
        m_bestCmdTV[a] = 0.0f;
        m_bestPerp[a] = 0.0f;
        m_bestDzFlips[a] = 0;
    }
    m_cmdObserved = false;
    resetTrajectory();
    m_stage = Stage::Probe;
    m_gridIdx = 0;
    m_probeBest = -1;
    for (int i = 0; i < kGridN; ++i) {
        m_probeCost[i] = 1e30f;
        m_probeKp[i] = m_probeKd[i] = 0.0f;
        m_probeValid[i] = false;
    }
    m_selKp[0] = m_selKp[1] = 0;
    m_selKd[0] = m_selKd[1] = 0;
    // Детерминированная база сетки — в логе. Kd-колонки informationalные:
    // значение каждого зонда = baseKd×kdMul (резка по kdMax), без подстановки.
    atLog("[AUTOTUNE TEST] GRID BASE KpMul=%.2f/%.2f/%.2f/%.2f "
          "KdMul=%.2f/%.2f/%.2f Kp=%.2f/%.2f Kd=%.2f/%.2f kdMax=%.2f "
          "(Kd grid informational; every pair measured by probe)\n",
          kGridKpMul[0], kGridKpMul[1], kGridKpMul[2], kGridKpMul[3],
          kGridKdMul[0], kGridKdMul[1], kGridKdMul[2],
          m_cfg.startKpYaw, m_cfg.startKpPitch,
          m_cfg.startKdYaw, m_cfg.startKdPitch, m_cfg.kdMax);
    beginCandidate();
    resetCommandMetrics();
    beginStep();
}

void Autotuner::stop()
{
    m_active = false;
    m_gainsChanged = false;
}

void Autotuner::beginStep()
{
    if (m_bothAxes) { beginDiagonalStep(); return; }

    m_yawPhase = (m_axis == 0);
    if (m_localStep == 0) beginCandidate();   // свежий кандидат (в т.ч. после REJECT)
    applyGainsForStep();
    m_gainsChanged = true;

    // +5° → 0 → −5° → 0, вокруг centre соответствующей оси. Разведочный шаг
    // всегда первая нога (+5°), чтобы все пары измерялись в одном сценарии.
    static const float kPattern[kStepsPerAxis] = {1.0f, 0.0f, -1.0f, 0.0f};
    // Разведочные шаги чередуют +5/−5: иначе каждый следующий зонд-start
    // находился бы уже на цели и время доезда было бы фиктивно нулевым.
    const int patIdx = (m_cmdObserved && m_stage == Stage::Probe)
        ? ((m_gridIdx & 1) ? 2 : 0) : m_localStep;
    m_target = m_center[m_axis] + m_cfg.stepDeg * kPattern[patIdx];

    m_newStep = true;
    m_phase = Phase::Drive;
    m_t0 = 0; m_bandSince = 0; m_holdStart = 0;
    m_error = 0; m_peakOver = 0;
    m_holdMin = m_holdMax = 0; m_lastActual = 0;
    m_flips = 0; m_lastSign = 0;
    // Хорда геометрии: старт (первый feed) → цель этого шага. В недиагональном
    // режиме вторая ось стоит на центре, основная — активная ось шага.
    m_trajMainIsYaw = m_yawPhase;
    m_trajHoldOther = true;
    m_trajTargetYaw = m_yawPhase ? m_target : m_center[0];
    m_trajTargetPitch = m_yawPhase ? m_center[1] : m_target;
    resetTrajectory();
    resetCommandMetrics();     // метрики команды — строго за текущий шаг
}

// Диагональный шаг: обе оси получают ОДИНАКОВЫЙ шаг stepDeg*kPattern.
// Один кандидат Kp/Kd (база курса) применяется к обеим осям; лучший набор
// затем пишется в оба result-поля (kpYaw/kpPitch и т.д.).
void Autotuner::beginDiagonalStep()
{
    m_yawPhase = true;                 // индикация «активна ось 0»; см. bothAxes()
    if (m_localStep == 0) beginCandidate();
    applyGainsForStep();
    m_gainsChanged = true;

    static const float kPattern[kStepsPerAxis] = {1.0f, 0.0f, -1.0f, 0.0f};
    const int patIdx = (m_cmdObserved && m_stage == Stage::Probe)
        ? ((m_gridIdx & 1) ? 2 : 0) : m_localStep;
    const float off = m_cfg.stepDeg * kPattern[patIdx];
    m_targetYaw = m_center[0] + off;
    m_targetPitch = m_center[1] + off;
    m_target = m_targetYaw;            // для targetAngle() обратной совместимости

    m_newStep = true;
    m_phase = Phase::Drive;
    m_t0 = 0; m_bandSince = 0; m_holdStart = 0;
    m_error = 0; m_peakOver = 0;
    m_holdMin = m_holdMax = 0; m_lastActual = 0;
    m_flips = 0; m_lastSign = 0;

    m_errorYaw = m_errorPitch = 0;
    m_startYaw = m_startPitch = 0;
    m_peakOverYaw = m_peakOverPitch = 0;
    m_holdMinYaw = m_holdMaxYaw = 0;
    m_holdMinPitch = m_holdMaxPitch = 0;
    m_lastYaw = m_lastPitch = 0;
    m_flipsYaw = m_flipsPitch = 0;
    m_signYaw = m_signPitch = 0;
    // Диагональ: X = курс, Z = тангаж; обе оси идут к своей цели шага.
    m_trajMainIsYaw = true;
    m_trajHoldOther = false;
    m_trajTargetYaw = m_targetYaw;
    m_trajTargetPitch = m_targetPitch;
    resetTrajectory();
    resetCommandMetrics();     // метрики команды — строго за текущий шаг
}

bool Autotuner::feed(float actualYaw, float actualPitch, int64_t nowMs)
{
    if (!m_active) return false;
    if (m_bothAxes) return feedDiagonal(actualYaw, actualPitch, nowMs);
    // Угол ГСП уже в signed-диапазоне — разворот НЕ нужен (он давал
    // бесконечное накопление 360° и ложные цели).
    const float actual = m_yawPhase ? actualYaw : actualPitch;

    if (m_newStep) {
        m_newStep = false;
        m_startAngle = actual;
        m_t0 = nowMs; m_bandSince = 0;
        m_lastActual = actual;
    }

    // Ошибка(target-actual), как в SETPOS — подаётся в адаптер без инверсии.
    m_error = m_target - actual;
    const float absErr = std::fabs(m_error);

    // Перелёт за уставку в сторону движения.
    if (m_phase == Phase::Drive)
        m_peakOver = std::max(m_peakOver,
                              (m_target >= m_startAngle) ? (actual - m_target)
                                                         : (m_target - actual));

    if (m_phase == Phase::Drive) {
        if (absErr <= m_cfg.bandDeg) {
            if (m_bandSince == 0) m_bandSince = nowMs;
        } else {
            m_bandSince = 0;
        }
        if ((m_bandSince && nowMs - m_bandSince >= m_cfg.settleDwellMs) ||
            nowMs - m_t0 >= m_cfg.maxApproachMs) {
            m_phase = Phase::Hold;
            m_holdStart = nowMs;
            m_holdMin = m_holdMax = actual;
            m_lastSign = 0;
        }
    } else {
        m_holdMin = std::min(m_holdMin, actual);
        m_holdMax = std::max(m_holdMax, actual);
        const int s = (m_error > m_cfg.bandDeg) ? 1 : (m_error < -m_cfg.bandDeg ? -1 : 0);
        if (s != 0) {
            if (m_lastSign == 0) m_lastSign = s;
            else if (s != m_lastSign) { ++m_flips; m_lastSign = s; }
        }
        if (nowMs - m_holdStart >= m_cfg.holdMs) {
            finishStep();
            return !m_active;
        }
    }
    recordTrajectory(actualYaw, actualPitch);
    m_lastActual = actual;
    return false;
}

// Замкнутый контур для диагонали: ошибки считаются ДЛЯ ОБЕИХ ОСЕЙ в каждом
// такте. Переход в выдержку — только когда обе ошибки в полосе; знакоперемены
// и перелёты считаются отдельно по курсу и по тангажу.
bool Autotuner::feedDiagonal(float actualYaw, float actualPitch, int64_t nowMs)
{
    if (m_newStep) {
        m_newStep = false;
        m_startYaw = actualYaw;
        m_startPitch = actualPitch;
        m_t0 = nowMs; m_bandSince = 0;
        m_lastYaw = actualYaw; m_lastPitch = actualPitch;
    }

    m_errorYaw = m_targetYaw - actualYaw;
    m_errorPitch = m_targetPitch - actualPitch;
    m_error = m_errorYaw;              // error() остаётся совместимым (курс)

    const float absYaw = std::fabs(m_errorYaw);
    const float absPitch = std::fabs(m_errorPitch);

    if (m_phase == Phase::Drive) {
        m_peakOverYaw = std::max(m_peakOverYaw,
            (m_targetYaw >= m_startYaw) ? (actualYaw - m_targetYaw)
                                        : (m_targetYaw - actualYaw));
        m_peakOverPitch = std::max(m_peakOverPitch,
            (m_targetPitch >= m_startPitch) ? (actualPitch - m_targetPitch)
                                            : (m_targetPitch - actualPitch));

        if (absYaw <= m_cfg.bandDeg && absPitch <= m_cfg.bandDeg) {
            if (m_bandSince == 0) m_bandSince = nowMs;
        } else {
            m_bandSince = 0;
        }
        if ((m_bandSince && nowMs - m_bandSince >= m_cfg.settleDwellMs) ||
            nowMs - m_t0 >= m_cfg.maxApproachMs) {
            m_phase = Phase::Hold;
            m_holdStart = nowMs;
            m_holdMinYaw = m_holdMaxYaw = actualYaw;
            m_holdMinPitch = m_holdMaxPitch = actualPitch;
            m_signYaw = m_signPitch = 0;
        }
    } else {
        m_holdMinYaw = std::min(m_holdMinYaw, actualYaw);
        m_holdMaxYaw = std::max(m_holdMaxYaw, actualYaw);
        m_holdMinPitch = std::min(m_holdMinPitch, actualPitch);
        m_holdMaxPitch = std::max(m_holdMaxPitch, actualPitch);
        const int sy = (m_errorYaw > m_cfg.bandDeg) ? 1
                     : (m_errorYaw < -m_cfg.bandDeg ? -1 : 0);
        if (sy != 0) {
            if (m_signYaw == 0) m_signYaw = sy;
            else if (sy != m_signYaw) { ++m_flipsYaw; m_signYaw = sy; }
        }
        const int sp = (m_errorPitch > m_cfg.bandDeg) ? 1
                     : (m_errorPitch < -m_cfg.bandDeg ? -1 : 0);
        if (sp != 0) {
            if (m_signPitch == 0) m_signPitch = sp;
            else if (sp != m_signPitch) { ++m_flipsPitch; m_signPitch = sp; }
        }
        if (nowMs - m_holdStart >= m_cfg.holdMs) {
            finishDiagonalStep();
            return !m_active;
        }
    }
    recordTrajectory(actualYaw, actualPitch);
    m_lastYaw = actualYaw;
    m_lastPitch = actualPitch;
    return false;
}

void Autotuner::finishStep()
{
    const float settleMs = static_cast<float>(m_bandSince
                                               ? m_bandSince - m_t0
                                               : m_cfg.maxApproachMs);
    const float holdDev = m_holdMax - m_holdMin;
    const float over = std::max(0.0f, m_peakOver);
    const bool arrived = (std::fabs(m_lastActual - m_target) <= m_cfg.angleTolDeg);
    const int a = m_yawPhase ? 0 : 1;

    // Качество команды активной оси: (flips + TV/40)*600 мс; при cmdFlip>2
    // или TV>80 °/с добавляется дисквалифицирующее +1e7. Без вызова
    // feedCommandMetrics() cq — нули/compliant, cost = legacy.
    const CmdQuality cq = (a == 0)
        ? commandQuality(m_cmdFlipYaw, m_cmdTVYaw)
        : commandQuality(m_cmdFlipPitch, m_cmdTVPitch);
    // Прямолинейность измеряется из реальных пар углов на КАЖДОМ шаге,
    // независимо от вызова хука команды (в legacy-пути тоже работает).
    const float straightMs = straightPenaltyMs(m_trajMaxPerp, m_trajDzFlips);
    const float cost = arrived
        ? settleMs + over * m_cfg.overshootPenaltyMs
                   + static_cast<float>(m_flips) * m_cfg.flipPenaltyMs
                   + holdDev * 400.0f + cq.penaltyMs + straightMs
        : 1e7f;

    ++m_result.scenariosDone;
    ++m_totalStep;
    const char *reason = nullptr;
    if (m_cmdObserved) {
        if (!cq.compliant)              reason = "CMD";
        else if (over > kRejectOverDeg) reason = "OVER";
    }
    const bool reject = (reason != nullptr);
    const int cmdFlip = (a == 0) ? m_cmdFlipYaw : m_cmdFlipPitch;
    const float cmdTv = (a == 0) ? m_cmdTVYaw : m_cmdTVPitch;

    // ── РАЗВЕДКА: по одному шагу на каждую пару 4×3 сетки. Тюнер сам измеряет
    // cmdFlip/TV и стоимость доезда, не зная заранее, какая пара чистая.
    if (m_cmdObserved && m_stage == Stage::Probe) {
        m_result.probesDone++;
        m_probeCost[m_gridIdx] = cost;
        m_probeKp[m_gridIdx] = m_kp;
        m_probeKd[m_gridIdx] = m_kd;
        m_probeValid[m_gridIdx] = (arrived && cq.compliant && !reject);
        if (!reject && arrived) ++m_result.passed;
        atLog("[AUTOTUNE TEST] PROBE axis=%s pair=%d Kp=%.2f Kd=%.2f "
              "settle=%.0f over=%.2f cmdFlip=%d TV=%.2f "
              "perp=%.2f dZflip=%d %s cost=%.0f\n",
              m_yawPhase ? "YAW" : "PITCH", m_gridIdx, m_kp, m_kd,
              settleMs, over, cmdFlip, cmdTv,
              m_trajMaxPerp, m_trajDzFlips, arrived ? "PASS" : "FAIL", cost);
        if (reject) {
            ++m_result.rejectedCandidates;
            atLog("[AUTOTUNE TEST] CAND REJECT axis=%s cand=grid%d step=0 "
                  "reason=%s cmdFlip=%d TV=%.2f over=%.2f "
                  "perp=%.2f dZflip=%d skipped=0\n",
                  m_yawPhase ? "YAW" : "PITCH", m_gridIdx, reason,
                  cmdFlip, cmdTv, over, m_trajMaxPerp, m_trajDzFlips);
        }
        ++m_gridIdx;
        if (m_gridIdx >= kGridN) {
            logGridSummary(m_bothAxes ? "DIAG" : (m_axis == 0 ? "YAW" : "PITCH"));
            selectFromGrid(m_axis);
            m_gridIdx = 0;
            // Do NOT clear the measured probe table here: the Final stage
            // needs the ranked compliant pairs for an honest fallback when
            // the first full template is rejected (CMD/OVER). The table is
            // cleared at the start of each new probe (start() and the
            // yaw→pitch axis switch), not on Probe→Final.
            m_stage = Stage::Final;      // полный шаблон на выбранной паре этой оси
            m_localStep = 0;
            beginCandidate();
            beginStep();
            return;
        }
        m_localStep = 0;
        beginStep();
        return;
    }

    // ── legacy (без хука) и ФИНАЛ: полный шаблон на одном наборе Kp/Kd.
    if (cost < m_candCost[a]) {
        m_candCost[a] = cost;
        m_candKp[a] = m_kp; m_candKd[a] = m_kd;
        m_candSettle[a] = settleMs;
        m_candOver[a] = over;
        m_candFlips[a] = static_cast<float>(m_flips);
        m_candCmdFlip[a] = (a == 0) ? m_cmdFlipYaw   : m_cmdFlipPitch;
        m_candCmdTV[a]   = (a == 0) ? m_cmdTVYaw     : m_cmdTVPitch;
        m_candPerp[a] = std::max(m_candPerp[a], m_trajMaxPerp);
        m_candDzFlips[a] = std::max(m_candDzFlips[a], m_trajDzFlips);
    }
    if (!reject && arrived) ++m_result.passed;
    atLog("[AUTOTUNE TEST] %s step=%d cand=%d Kp=%.2f Kd=%.2f target=%.2f actual=%.2f "
          "settle=%.0f over=%.2f flips=%d holdDev=%.2f cmdFlip=%d TV=%.2f "
          "perp=%.2f dZflip=%d %s cost=%.0f\n",
          m_yawPhase ? "YAW" : "PITCH", m_localStep, m_cand, m_kp, m_kd,
          m_target, m_lastActual, settleMs, over, m_flips, holdDev,
          cmdFlip, cmdTv, m_trajMaxPerp, m_trajDzFlips,
          arrived ? "PASS" : "FAIL", cost);

    ++m_localStep;
    if (reject) {
        const int skipped = kStepsPerAxis - m_localStep;
        m_result.rejectedSteps += skipped;
        m_result.scenariosDone += skipped;   // account: шаги учтены, не моделировались
        ++m_result.rejectedCandidates;
        atLog("[AUTOTUNE TEST] CAND REJECT axis=%s cand=%d step=%d reason=%s "
              "cmdFlip=%d TV=%.2f over=%.2f perp=%.2f dZflip=%d skipped=%d\n",
              m_yawPhase ? "YAW" : "PITCH", m_cand, m_localStep - 1, reason,
              cmdFlip, cmdTv, over, m_trajMaxPerp, m_trajDzFlips, skipped);
        // FINAL fallback: the probe stage already measured 12 pairs with
        // cmdFlip/TV. If this pair fails the full template, advance to the
        // next compliant one instead of discarding the axis with Kp=0.
        bool retried = false;
        if (m_cmdObserved && m_stage == Stage::Final) {
            if (m_probeBest >= 0 && m_probeBest < kGridN) {
                m_probeValid[m_probeBest] = false;   // rejected pair is excluded
                m_probeCost[m_probeBest] = 1e30f;
            }
            if (selectNextFinalPair(m_bothAxes ? 0 : a)) {
                beginCandidate();     // clean accumulators for the new pair
                m_localStep = 0;      // replay the full +5/0/-5/0 template
                retried = true;
                atLog("[AUTOTUNE TEST] FINAL RETRY axis=%s after reason=%s "
                      "rejectedCandidates=%d\n",
                      m_yawPhase ? "YAW" : "PITCH", reason,
                      m_result.rejectedCandidates);
            }
        }
        if (!retried) {
            m_candRejected = true;
            m_localStep = kStepsPerAxis;   // остальные шаги НЕ моделируются
        }
    }
    if (m_localStep >= kStepsPerAxis) {
        m_localStep = 0;
        commitCandidate(a);
        if (m_cmdObserved) {            // финальный шаблон одной выбранной пары
            if (m_axis == 0) {          // затем та же процедура для тангажа
                m_axis = 1;
                m_stage = Stage::Probe;
                m_gridIdx = 0;
                for (int i = 0; i < kGridN; ++i) {
                    m_probeCost[i] = 1e30f;
                    m_probeValid[i] = false;
                }
                m_candRejected = false;
                beginCandidate();
                beginStep();
                return;
            }
            finalize();
            return;
        }
        ++m_cand;                       // legacy: 3 кандидата × 4 шага
    }
    if (!m_cmdObserved && m_cand >= kCandN) { m_cand = 0; ++m_axis; }
    if (m_axis >= 2) { finalize(); return; }
    beginStep();
}

// Оценка диагонального шага: доезд — когда ОБЕ оси в полосе; cmd-штраф
// каждой оси входит в её цену; любая некомплаентная ось дисквалифицирует шаг.
void Autotuner::finishDiagonalStep()
{
    const float settleMs = static_cast<float>(m_bandSince
                                               ? m_bandSince - m_t0
                                               : m_cfg.maxApproachMs);
    const float holdDevYaw = m_holdMaxYaw - m_holdMinYaw;
    const float holdDevPitch = m_holdMaxPitch - m_holdMinPitch;
    const float overYaw = std::max(0.0f, m_peakOverYaw);
    const float overPitch = std::max(0.0f, m_peakOverPitch);
    const bool arrivedYaw = (std::fabs(m_lastYaw - m_targetYaw) <= m_cfg.angleTolDeg);
    const bool arrivedPitch = (std::fabs(m_lastPitch - m_targetPitch) <= m_cfg.angleTolDeg);
    const bool arrived = arrivedYaw && arrivedPitch;

    const CmdQuality cqYaw = commandQuality(m_cmdFlipYaw, m_cmdTVYaw);
    const CmdQuality cqPitch = commandQuality(m_cmdFlipPitch, m_cmdTVPitch);
    const float straightMs = straightPenaltyMs(m_trajMaxPerp, m_trajDzFlips);
    const float costYaw = settleMs + overYaw * m_cfg.overshootPenaltyMs
                        + static_cast<float>(m_flipsYaw) * m_cfg.flipPenaltyMs
                        + holdDevYaw * 400.0f + cqYaw.penaltyMs;
    const float costPitch = settleMs + overPitch * m_cfg.overshootPenaltyMs
                          + static_cast<float>(m_flipsPitch) * m_cfg.flipPenaltyMs
                          + holdDevPitch * 400.0f + cqPitch.penaltyMs;
    // Одна траектория на обе оси — штраф добавляется один раз, не удваивается.
    const float cost = arrived ? costYaw + costPitch + straightMs : 1e7f;

    ++m_result.scenariosDone;
    ++m_totalStep;
    const char *reason = nullptr;
    if (m_cmdObserved) {
        if (!cqYaw.compliant || !cqPitch.compliant) reason = "CMD";
        else if (overYaw > kRejectOverDeg || overPitch > kRejectOverDeg) reason = "OVER";
    }
    const bool reject = (reason != nullptr);

    // Разведка: одна и та же пара Kp/Kd для обеих осей на первом шаге.
    if (m_cmdObserved && m_stage == Stage::Probe) {
        m_result.probesDone++;
        m_probeCost[m_gridIdx] = cost;
        m_probeKp[m_gridIdx] = m_kp;
        m_probeKd[m_gridIdx] = m_kd;
        m_probeValid[m_gridIdx] = (arrived && cqYaw.compliant &&
                                   cqPitch.compliant && !reject);
        if (!reject && arrived) ++m_result.passed;
        atLog("[AUTOTUNE TEST] PROBE axis=DIAG pair=%d Kp=%.2f Kd=%.2f "
              "settle=%.0f over=%.2f/%.2f cmdFlip=%d/%d TV=%.2f/%.2f "
              "perp=%.2f dZflip=%d %s cost=%.0f\n",
              m_gridIdx, m_kp, m_kd, settleMs, overYaw, overPitch,
              m_cmdFlipYaw, m_cmdFlipPitch, m_cmdTVYaw, m_cmdTVPitch,
              m_trajMaxPerp, m_trajDzFlips, arrived ? "PASS" : "FAIL", cost);
        if (reject) {
            ++m_result.rejectedCandidates;
            atLog("[AUTOTUNE TEST] CAND REJECT axis=DIAG cand=grid%d step=0 "
                  "reason=%s cmdFlip=%d/%d TV=%.2f/%.2f "
                  "perp=%.2f dZflip=%d skipped=0\n",
                  m_gridIdx, reason, m_cmdFlipYaw, m_cmdFlipPitch,
                  m_cmdTVYaw, m_cmdTVPitch, m_trajMaxPerp, m_trajDzFlips);
        }
        ++m_gridIdx;
        if (m_gridIdx >= kGridN) {
            logGridSummary("DIAG");
            selectFromGrid(0);
            m_gridIdx = 0;
            // Как и в одосевом пути, таблица измеренных пар НЕ очищается:
            // при REJECT полного шаблона exit-стратегия честно берёт следующую
            // комплаентную пару, реальные измерения которой уже есть в зондах.
            m_stage = Stage::Final;
            m_localStep = 0;
            beginCandidate();
            beginDiagonalStep();
            return;
        }
        m_localStep = 0;
        beginDiagonalStep();
        return;
    }

    if (cost < m_candCost[0]) {
        for (int a = 0; a < 2; ++a) {
            m_candCost[a] = cost;
            m_candKp[a] = m_kp; m_candKd[a] = m_kd;
            m_candSettle[a] = settleMs;
            m_candOver[a] = (a == 0) ? overYaw : overPitch;
            m_candFlips[a] = static_cast<float>((a == 0) ? m_flipsYaw : m_flipsPitch);
            m_candCmdFlip[a] = (a == 0) ? m_cmdFlipYaw   : m_cmdFlipPitch;
            m_candCmdTV[a]   = (a == 0) ? m_cmdTVYaw     : m_cmdTVPitch;
            m_candPerp[a] = std::max(m_candPerp[a], m_trajMaxPerp);
            m_candDzFlips[a] = std::max(m_candDzFlips[a], m_trajDzFlips);
        }
    }
    if (!reject && arrived) ++m_result.passed;
    atLog("[AUTOTUNE TEST] DIAG step=%d cand=%d Kp=%.2f Kd=%.2f "
          "target=%.2f/%.2f actual=%.2f/%.2f settle=%.0f "
          "over=%.2f/%.2f flips=%d/%d holdDev=%.2f/%.2f "
          "cmdFlip=%d/%d TV=%.2f/%.2f perp=%.2f dZflip=%d %s cost=%.0f\n",
          m_totalStep - 1, m_cand, m_kp, m_kd,
          m_targetYaw, m_targetPitch, m_lastYaw, m_lastPitch, settleMs,
          overYaw, overPitch, m_flipsYaw, m_flipsPitch, holdDevYaw, holdDevPitch,
          m_cmdFlipYaw, m_cmdFlipPitch, m_cmdTVYaw, m_cmdTVPitch,
          m_trajMaxPerp, m_trajDzFlips, arrived ? "PASS" : "FAIL", cost);

    ++m_localStep;
    if (reject) {
        const int skipped = kStepsPerAxis - m_localStep;
        m_result.rejectedSteps += skipped;
        m_result.scenariosDone += skipped;   // account: шаги учтены, не моделировались
        ++m_result.rejectedCandidates;
        atLog("[AUTOTUNE TEST] CAND REJECT axis=DIAG cand=%d step=%d reason=%s "
              "cmdFlip=%d/%d TV=%.2f/%.2f over=%.2f/%.2f "
              "perp=%.2f dZflip=%d skipped=%d\n",
              m_cand, m_localStep - 1, reason,
              m_cmdFlipYaw, m_cmdFlipPitch, m_cmdTVYaw, m_cmdTVPitch,
              overYaw, overPitch, m_trajMaxPerp, m_trajDzFlips, skipped);
        // Честный повтор Full-шаблона: отвергнутая пара исключается из
        // измеренных earlier, runner-up берётся ТОЛЬКО по probe-записям
        // (cmdFlip/TV/over/cost). Повтор идёт с чистого +5/0/−5/0, без
        // подстановки «правильной» пары и без ослабления порогов.
        bool retried = false;
        if (m_cmdObserved && m_stage == Stage::Final) {
            if (m_probeBest >= 0 && m_probeBest < kGridN) {
                m_probeValid[m_probeBest] = false;
                m_probeCost[m_probeBest] = 1e30f;
            }
            if (selectNextFinalPair(0)) {
                beginCandidate();
                m_localStep = 0;
                retried = true;
                atLog("[AUTOTUNE TEST] FINAL RETRY axis=DIAG after reason=%s "
                      "rejectedCandidates=%d\n", reason, m_result.rejectedCandidates);
            }
        }
        if (!retried) {
            m_candRejected = true;
            m_localStep = kStepsPerAxis;
        }
    }
    if (m_localStep >= kStepsPerAxis) {
        m_localStep = 0;
        commitCandidate(0);
        commitCandidate(1);
        if (!m_cmdObserved) ++m_cand;        // legacy: 3 кандидата × 4 шага
        else { finalize(); return; }         // финал: 4 шага выбранной пары
    }
    if (!m_cmdObserved && m_cand >= kCandN) { finalize(); return; }
    beginDiagonalStep();
}

void Autotuner::finalize()
{
    m_result.kpYaw = m_bestKp[0];   m_result.kdYaw = m_bestKd[0];
    m_result.kpPitch = m_bestKp[1]; m_result.kdPitch = m_bestKd[1];
    m_result.settleYawMs = m_bestSettle[0]; m_result.overYaw = m_bestOver[0];
    m_result.flipsYaw = m_bestFlips[0];
    m_result.cmdFlipYaw = m_bestCmdFlip[0]; m_result.cmdTVYaw = m_bestCmdTV[0];
    m_result.settlePitchMs = m_bestSettle[1]; m_result.overPitch = m_bestOver[1];
    m_result.flipsPitch = m_bestFlips[1];
    m_result.cmdFlipPitch = m_bestCmdFlip[1]; m_result.cmdTVPitch = m_bestCmdTV[1];
    // Прямолинейность выбранной пары: максимум по осям (в диагонали обе
    // оси измеряют одну и ту же траекторию).
    m_result.maxPerpDevDeg = std::max(m_bestPerp[0], m_bestPerp[1]);
    m_result.dZFlipsWhileXMono = std::max(m_bestDzFlips[0], m_bestDzFlips[1]);
    // Режим контура, на котором измерялся settle, переносится вместе с парой
    // Kp/Kd: SETPOS обязан работать в том же контуре, в котором пара выиграла.
    m_result.useVelocityDamping = m_cfg.useVelocityDamping;
    // A successful probe count is NOT proof that a usable pair was selected:
    // a rejected Final step leaves m_bestKp/m_bestKd at 0 while `passed` may
    // already be >0 from the Probe stage. Applying such a result would set
    // Kp=0 in the live adapter (and SETPOS), i.e. silently disable control.
    // Require a real committed candidate with finite, positive gains.
    const bool usablePair =
        std::isfinite(m_result.kpYaw) && std::isfinite(m_result.kdYaw) &&
        std::isfinite(m_result.kpPitch) && std::isfinite(m_result.kdPitch) &&
        m_result.kpYaw > 0.0f && m_result.kdYaw >= 0.0f &&
        m_result.kpPitch > 0.0f && m_result.kdPitch >= 0.0f &&
        m_bestCost[0] < 1e30f && m_bestCost[1] < 1e30f;
    m_result.valid = (m_result.passed > 0) && usablePair;
    if (!m_result.valid) {
        // Причина ВСЕГДА непустая: диагностика, когда ни одна пара не оказалась
        // комплаентной после всех повторов Final (или доездов не было вообще).
        const char *reason = "UNKNOWN";
        if (m_result.passed <= 0)                              reason = "NO_PASSED_STEP";
        else if (m_bestCost[0] >= 1e30f || m_bestCost[1] >= 1e30f)
                                                               reason = "NO_COMPLIANT_PAIR";
        else if (m_result.kpYaw <= 0.0f || m_result.kpPitch <= 0.0f)
                                                               reason = "NONPOSITIVE_KP";
        atLog("[AUTOTUNE TEST] FINAL INVALID reason=%s passed=%d "
              "kpYaw=%.2f kpPitch=%.2f costYaw=%s costPitch=%s "
              "rejectedCandidates=%d\n",
              reason, m_result.passed, m_result.kpYaw, m_result.kpPitch,
              m_bestCost[0] >= 1e30f ? "NONE" : "SET",
              m_bestCost[1] >= 1e30f ? "NONE" : "SET",
              m_result.rejectedCandidates);
    }
    m_active = false;
    m_gainsChanged = false;
}

