#ifndef AUTO_TUNER_H
#define AUTO_TUNER_H

#include <cstdint>

// Детерминированный тест приводов ТОЛЬКО скоростями (через адаптер, как
// штатный трекер): для курса и тангажа подаются шаги +5° → 0 → −5° → 0.
// Каждый шаг: доезд → остановка → выдержка с контролем угла и отсутствия
// знакоперемен. Привод ДОЛЖЕН доехать ровно на 5° и стоять без качаний.
// Перебираем несколько Kp/Kd и берём минимум времени доезда при нуле
// знакоперемен и корректном конечном угле. Начиная с «командно-качественной»
// правки cost учитывает ТАКЖЕ знакоперемены и TV «сырой» команды адаптера
// (feedCommandMetrics): кандидат с cmdFlip>2 или TV>80 °/с дисквалифицируется
// независимо от времени доезда. Пороги приёмки НЕ ослаблены.
// Прямолинейность траектории measured из РЕАЛЬНЫХ пар углов (yaw/pitch feed):
// Δ⊥ до хорды старт→цель и смены знака dZ при монотонном ходе основной оси.
// Порог Δ⊥≤0.6° — тот же контрактный finalErr≤0.6°, dZ-разворотов≤2;
// прямолинейность — ГРАДИРОВАННЫЙ штраф в cost, не REJECT (пары с cmdFlip≤2 /
// TV≤80 / over≤1° остаются доступны, иначе fitted-сценарий теряет пару).
//
// diagonalTests=true — дополнительный ДИАГОНАЛЬНЫЙ сценарий: курс и тангаж
// ведутся ОДНОВРЕМЕННО одним и тем же шагом (+D,+D) → (0,0) → (−D,−D) → (0,0),
// где D = stepDeg. Один набор кандидатов Kp/Kd (kCandN) на обе оси ⇒
// kCandN×4 = 12 шагов вместо 24. Ошибки обеих осей доступны через
// errorYaw()/errorPitch(), bothAxes()==true. При false — штатный путь
// «одна ось за раз» полностью без изменений.
struct AutotuneConfig {
    float stepDeg{5.0f};           // требуемое отклонение, °
    int   maxApproachMs{2500};     // лимит доезда
    int   holdMs{900};             // выдержка на неподвижной цели
    int   settleDwellMs{200};      // время в полосе перед выдержкой (доезд → Hold)
    float angleTolDeg{0.6f};       // допуск «привод доехал на 5°»
    float bandDeg{0.4f};           // полоса для счёта знакоперемен
    float overshootPenaltyMs{900.0f};
    float flipPenaltyMs{600.0f};
    float startKpYaw{5.0f}, startKdYaw{1.0f};
    float startKpPitch{5.0f}, startKdPitch{1.0f};
    // Верхняя граница Kd сетки: резка baseKd*kdMul, НЕ «ручная» подстановка 6.
    // База Kd=1 на обеих осях ⇒ колонки {0,2,6} реально доступны: калиброванный
    // sweep измерил комплаентную пару Kp=2/Kd=6, и она должна участвовать в
    // выборе. Промежуточная колонка Kd=2 тоже измеряется зондом, а не подставляется.
    // Пороги(cmdFlip/TV/over) не меняются и через конфиг НЕ настраиваются.
    float kdMax{6.0f};
    bool  diagonalTests{false};    // true — групповой диагональный сценарий
    // Режим демпфирования по скорости факта в error-based контуре
    // (TrackerAdapter::sendControl → stepWithError). ВКЛЮЧЁН по умолчанию:
    // кандидаты Kp/Kd оцениваются этим же контуром, что и последующий SETPOS.
    // Значение попадает в AutotuneResult и сохраняется в config.ini.
    bool  useVelocityDamping{true};
};

struct AutotuneResult {
    float kpYaw = 0, kdYaw = 0;
    float kpPitch = 0, kdPitch = 0;
    float settleYawMs = 0, settlePitchMs = 0;
    float overYaw = 0, overPitch = 0;
    float flipsYaw = 0, flipsPitch = 0;
    // Качество КОМАНДЫ за шаг выбранного кандидата (см. feedCommandMetrics).
    // Знакоперемены считаются вне мёртвой зоны ±0.5 °/с; TV = Σ|Δu|, °/с.
    // Те же значения теперь ВХОДЯТ в cost и влияют на выбор gains. Если хук не
    // вызывался, все четыре поля остаются нулями и выбор — прежний baseline.
    int   cmdFlipYaw = 0, cmdFlipPitch = 0;
    float cmdTVYaw = 0, cmdTVPitch = 0;
    // Прямолинейность выбранной пары: максимум |Δ⊥| до хорды старт→цель (°)
    // и число смен знака неосновной оси при монотонном ходе основной.
    // Измеряются из пар feed(yaw,pitch) на каждом шаге; 0/0 — прямая.
    float maxPerpDevDeg = 0;
    int   dZFlipsWhileXMono = 0;
    int   scenariosDone = 0;  // учтённые шаги (включая пропущенные после REJECT)
    int   probesDone = 0;     // из них разведочные шаги сетки Kp×Kd (12 на ось)
    int   passed = 0;         // реально выполненные PASS-шаги неотвергнутых кандидатов
    // Ранний отбор: пропущенные шаги кандидатов и число самих отвергнутых
    // кандидатов (см. лог "[AUTOTUNE TEST] CAND REJECT").
    int   rejectedSteps = 0, rejectedCandidates = 0;
    // Подобранный/выбранный режим демпфирования — Transfer в SETPOS и
    // персистентность (SettingsManager::AutotuneGainsCfg) без рассинхрона
    // с контуром, на котором измерялся settle кандидатов.
    bool  useVelocityDamping = true;
    bool  valid = false;
};

class Autotuner
{
public:
    void start(const AutotuneConfig &cfg, float centerYaw, float centerPitch);
    void stop();
    bool active() const { return m_active; }
    bool done() const { return !m_active && m_result.valid; }

    // actualYaw/actualPitch — текущие углы ГСП. true — все шаги готовы.
    bool feed(float actualYaw, float actualPitch, int64_t nowMs);

    // «Сырая» команда адаптера (°/с) — те же значения, что подаются в
    // StepMetrics::sample() и печатаются в [METRIC]. Вызывается ОДИН раз за
    // такт из controlStep(). Не логирует и не читает часы. Копит за текущий
    // шаг знакоперемены команды с мёртвой зоной ±0.5 °/с (как StepMetrics) и
    // Σ|Δu| по ОБЕИМ осям. Счётчики обнуляются в beginStep()/beginDiagonalStep().
    // ПЕРВЫЙ вызов включает контроль качества: накопленные значения входят в
    // cost, могут дисквалифицировать кандидат (cmdFlip>2 / TV>80 °/с) и
    // вызвать ранний отбор. Без вызова поведение = legacy baseline.
    void feedCommandMetrics(float cmdYaw, float cmdPitch);

    // Только чтение накопленных за текущий шаг значений (диагностика и
    // детерминированные host-тесты). Побочных эффектов нет.
    void commandMetrics(int &flipYaw, int &flipPitch,
                        float &tvYaw, float &tvPitch) const;

    // Ошибка (target - actual) в градусах — подаётся в адаптер.
    // В диагональном режиме = errorYaw(); для обеих осей используйте
    // errorYaw() / errorPitch().
    float error() const { return m_error; }
    bool  yawPhase() const { return m_axis == 0; }
    float targetAngle() const { return m_target; }   // в диагонали = targetYaw()

    // Диагональный режим: в каждом шаге активны ОБЕ оси, ошибки и цели
    // считаются одновременно для курса и тангажа. bothAxes() == true —
    // сигнал вызывающему коду брать errorYaw()/errorPitch() вместо error().
    // В штатном режиме bothAxes()==false, а extra-поля равны 0/.target —
    // поведение совпадает с одосевым сценарием байт-в-байт.
    bool  bothAxes() const { return m_cfg.diagonalTests; }
    float errorYaw() const { return m_errorYaw; }
    float errorPitch() const { return m_errorPitch; }
    float targetYaw() const { return m_bothAxes ? m_targetYaw : m_target; }
    float targetPitch() const { return m_bothAxes ? m_targetPitch : m_target; }

    bool gainsChanged() const { return m_gainsChanged; }
    void clearGainsChanged() { m_gainsChanged = false; }
    void currentGains(float &kp, float &kd) const { kp = m_kp; kd = m_kd; }
    AutotuneResult result() const { return m_result; }

private:
    enum class Phase { Drive, Hold };
    // Двухэтапный поиск (только при подключённом feedCommandMetrics):
    //   Probe — по ОДНОМУ шагу на каждую пару Kp×Kd из сетки 4×3 = 12,
    //   Final — полный шаблон +5/0/−5/0 на паре с минимальным cost.
    // Без хука остаётся legacy-путь: 3 кандидата × 4 шага (24/12 шагов).
    enum class Stage { Probe, Final };
    static constexpr int kCandN = 3;         // только legacy-путь
    static constexpr int kStepsPerAxis = 4;
    static constexpr int kGridKpN = 4;
    static constexpr int kGridKdN = 3;
    static constexpr int kGridN = kGridKpN * kGridKdN;

    void beginStep();
    void beginDiagonalStep();
    void finishStep();
    void finishDiagonalStep();
    bool feedDiagonal(float actualYaw, float actualPitch, int64_t nowMs);
    void resetCommandMetrics();
    void resetTrajectory();         // сброс геометрии текущего шага
    void recordTrajectory(float actualYaw, float actualPitch);  // каждый такт
    void beginCandidate();          // сброс локального best кандидата
    void commitCandidate(int axis); // перенос локального best в общий (если не REJECT)
    void applyGainsForStep();       // сетка / выбранная пара / legacy
    void selectFromGrid(int axis);
    void logGridSummary(const char *axisName);  // явный лог измеренных пар и cost
    // Final-stage fallback: pick the next STILL-COMPLIANT probe pair when the
    // full template rejected the first one. Uses only already measured
    // probe cost/cmdFlip/TV; returns false when no compliant pair remains.
    // Работает и в диагональном сценарии: таблица зондов сохраняется на
    // Probe→Final, runner-up повторяет полный шаблон с чистого шага.
    bool selectNextFinalPair(int axis);  // выбор лучшей пары по измеренному cost
    void finalize();
    static float wrap180(float x);

    AutotuneConfig m_cfg;
    AutotuneResult m_result;
    bool m_active = false;
    bool m_yawPhase = true;
    bool m_gainsChanged = false;
    bool m_newStep = true;
    Phase m_phase = Phase::Drive;
    int  m_axis = 0;       // 0 — курс (X в телеметрии), 1 — тангаж (Z)
    int  m_cand = 0;
    int  m_localStep = 0;
    int  m_totalStep = 0;

    float m_center[2] = {0, 0};
    float m_target = 0;
    float m_error = 0;
    float m_startAngle = 0, m_peakOver = 0;
    float m_holdMin = 0, m_holdMax = 0, m_lastActual = 0;
    int64_t m_t0 = 0, m_bandSince = 0, m_holdStart = 0;
    int   m_flips = 0, m_lastSign = 0;

    // Состояние диагонального сценария (используется только при m_bothAxes).
    bool  m_bothAxes = false;
    float m_targetYaw = 0, m_targetPitch = 0;
    float m_errorYaw = 0, m_errorPitch = 0;
    float m_startYaw = 0, m_startPitch = 0;
    float m_peakOverYaw = 0, m_peakOverPitch = 0;
    float m_holdMinYaw = 0, m_holdMaxYaw = 0;
    float m_holdMinPitch = 0, m_holdMaxPitch = 0;
    float m_lastYaw = 0, m_lastPitch = 0;
    int   m_flipsYaw = 0, m_flipsPitch = 0;
    int   m_signYaw = 0, m_signPitch = 0;

    // Аккумуляторы метрик команды текущего шага.
    int   m_cmdFlipYaw = 0, m_cmdFlipPitch = 0;
    float m_cmdTVYaw = 0.0f, m_cmdTVPitch = 0.0f;
    int   m_cmdSignYaw = 0, m_cmdSignPitch = 0;
    float m_cmdPrevYaw = 0.0f, m_cmdPrevPitch = 0.0f;
    bool  m_cmdHaveYaw = false, m_cmdHavePitch = false;
    // TRUE после первого вызова хука. Пока false, quality cost/ранний отбор
    // выключены: хостовые/интеграционные контуры без хука получают baseline.
    bool  m_cmdObserved = false;

    // Геометрия траектории текущего шага (реальные пары углов из feed()).
    // X — основная ось шага (курс для курсового/диагонального шага, тангаж
    // для тангажного), Z — вторая ось. Хорда: старт шага → цель шага
    // (второстепенная ось в одосевом шаге держит стартовое значение).
    bool  m_trajStarted = false;
    bool  m_trajMainIsYaw = true;
    // В одосевом шаге вторая ось НЕ COMMANDится: её цель — стартовое значение,
    // иначе парковка другой оси давала бы ложный «изгиб» хорды.
    bool  m_trajHoldOther = false;
    float m_trajStartYaw = 0, m_trajStartPitch = 0;
    float m_trajTargetYaw = 0, m_trajTargetPitch = 0;
    float m_trajPrevYaw = 0, m_trajPrevPitch = 0;
    float m_trajMaxPerp = 0;
    int   m_trajDzFlips = 0, m_trajDzLastSign = 0;

    // Состояние сетки: m_gridIdx = kpIdx*kGridKdN + kdIdx.
    Stage m_stage = Stage::Probe;
    int   m_gridIdx = 0;
    int   m_probeBest = -1;
    float m_probeCost[kGridN] = {};
    float m_probeKp[kGridN] = {}, m_probeKd[kGridN] = {};
    bool  m_probeValid[kGridN] = {};
    float m_selKp[2] = {0, 0}, m_selKd[2] = {0, 0};

    float m_kp = 5, m_kd = 0.5;
    float m_bestCost[2] = {1e30f, 1e30f};
    float m_bestKp[2] = {0, 0}, m_bestKd[2] = {0, 0};
    float m_bestSettle[2] = {0, 0}, m_bestOver[2] = {0, 0}, m_bestFlips[2] = {0, 0};
    // Метрики команды лучшего кандидата — копируются в result в finalize().
    int   m_bestCmdFlip[2] = {0, 0};
    float m_bestCmdTV[2] = {0, 0};
    float m_bestPerp[2] = {0, 0};
    int   m_bestDzFlips[2] = {0, 0};

    // Локальный best шагов текущего кандидата. В общий m_best* попадает только
    // успешно завершённый (не отвергнутый) кандидат — иначе ранний отбор не
    // гарантировал бы, что плохой кандидат не выиграет за счёт ранних шагов.
    float m_candCost[2] = {1e30f, 1e30f};
    float m_candKp[2] = {0, 0}, m_candKd[2] = {0, 0};
    float m_candSettle[2] = {0, 0}, m_candOver[2] = {0, 0}, m_candFlips[2] = {0, 0};
    int   m_candCmdFlip[2] = {0, 0};
    float m_candCmdTV[2] = {0, 0};
    float m_candPerp[2] = {0, 0};
    int   m_candDzFlips[2] = {0, 0};
    bool  m_candRejected = false;
};

#endif // AUTO_TUNER_H
