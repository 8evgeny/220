
#include "GyroPlatformHandler.h"

#include "Goen220GyroPlatformHost.h"
#include "Pid.h"
#include "../settingsmanager.h"


#include <QDebug>
#include <QTimer>
#include <QCoreApplication>
#include <QDateTime>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

// Сквозная трассировка маршрута команды: CMD → target → err → dist → UART.
// Включается переменной окружения GOEN_TRACE_PATH=1 (только во время теста).
static bool tracePathEnabled()
{
    static const bool on = qEnvironmentVariableIntValue("GOEN_TRACE_PATH") != 0;
    return on;
}
#define TRACE_PATH(...) do { if (tracePathEnabled()) qInfo().noquote().nospace() << __VA_ARGS__; } while (0)

// ═══════════════════════════════════════════════════════════════════
//  Пользовательский вывод углов (логи SETPOS/AUTOTUNE/ID/zero).
//  При Telemetry.Angle_Mode=unsigned ни один показанный угол не отрицателен.
//  НЕ меняем внутренние m_yawAngle/m_pitchAngle, цели профиля, ошибки и
//  команды на ГСП: разности/кратчайший путь/PID остаются знаковыми.
//  Нормализуется только печать, один раз на значение (GoenAngle::forMode).
// ═══════════════════════════════════════════════════════════════════
static bool shownAnglesUnsigned(const SettingsManager *const sm)
{
    return sm && sm->settings_store.telemetry_angle_mode == "unsigned";
}
static float shownAngle(const float deg, const SettingsManager *const sm)
{
    return static_cast<float>(GoenAngle::forMode(deg, shownAnglesUnsigned(sm)));
}


// ═══════════════════════════════════════════════════════════════════
//  Диагностические метрики шага (чистое наблюдение, dt фиксирован)
// ═══════════════════════════════════════════════════════════════════
void StepMetrics::reset(Axis axis_, float target_, float startActual_)
{
    axis        = axis_;
    target      = target_;
    startActual = startActual_;
    samples     = 0;
    settleSample = -1;
    settleMs    = -1.0;
    crossings   = 0;
    crossingsAfterSettle = 0;
    iae         = 0.0;
    iaeAfterSettle = 0.0;
    maxAbsErrAfterSettle = 0.0;
    overshootDeg = 0.0;
    cmdTV       = 0.0;
    cmdPeak     = 0.0;
    cmdFlips    = 0;
    bandRun     = 0;
    lastSign    = 0;
    lastSettleSign = 0;
    lastCmdSign = 0;
    haveCmd     = false;
    prevCmd     = 0.0;
    ringPos     = 0;
    for (float &v : ring) v = 0.0f;
}

void StepMetrics::sample(float actual, float error, float cmd)
{
    if (axis == Axis::None)
        return;

    ++samples;
    const double e  = static_cast<double>(error);
    const double ae = std::fabs(e);
    iae += ae * kDtS;

    // Перелёт считаем относительно направления шага (target − startActual).
    const double dir = static_cast<double>(target) - static_cast<double>(startActual);
    const double over = (dir >= 0.0)
                      ? (static_cast<double>(actual) - static_cast<double>(target))
                      : (static_cast<double>(target) - static_cast<double>(actual));
    if (over > overshootDeg)
        overshootDeg = over;

    // Команда: вариация и пик (команда адаптера до bias/трапеции).
    const double c = static_cast<double>(cmd);
    if (haveCmd)
        cmdTV += std::fabs(c - prevCmd);
    else
        haveCmd = true;
    prevCmd = c;
    cmdPeak = std::max(cmdPeak, std::fabs(c));

    // Знакопеременения команды за ВЕСЬ шаг (не только после сходимости).
    // Знак фиксируется только вне мёртвой зоны |u| > kCmdDeadband; внутри
    // зоны последний знак сохраняется, чтобы не считать ложные «развороты»
    // при прохождении команды через нуль.
    const int cmdSign = (c > kCmdDeadband) ? 1 : ((c < -kCmdDeadband) ? -1 : 0);
    if (cmdSign != 0) {
        if (lastCmdSign != 0 && cmdSign != lastCmdSign)
            ++cmdFlips;
        lastCmdSign = cmdSign;
    }

    const int sign = (error > 0.0f) ? 1 : ((error < 0.0f) ? -1 : 0);
    if (sign != 0) {
        if (lastSign != 0 && sign != lastSign)
            ++crossings;
        lastSign = sign;
    }

    // Кольцо последних ошибок — чтобы после сходимости повторить IAE и
    // переходы с НАЧАЛА цикла выдержки, как это делает тестовый compute().
    ring[ringPos] = error;
    ringPos = (ringPos + 1) % kDwellSamples;

    if (settleSample < 0) {
        if (ae <= kBandDeg) ++bandRun; else bandRun = 0;
        if (bandRun >= kDwellSamples) {
            settleSample = samples - kDwellSamples;   // 0-based
            settleMs     = static_cast<double>(settleSample) * kDtS * 1000.0;
            // ringPos указывает на САМЫЙ старый отсчёт (кольцо заполнено).
            for (int i = 0; i < kDwellSamples; ++i) {
                const float   er = ring[(ringPos + i) % kDwellSamples];
                const double aer = std::fabs(static_cast<double>(er));
                iaeAfterSettle += aer * kDtS;
                maxAbsErrAfterSettle = std::max(maxAbsErrAfterSettle, aer);
                const int s = (er > 0.0f) ? 1 : ((er < 0.0f) ? -1 : 0);
                if (s != 0) {
                    if (lastSettleSign != 0 && s != lastSettleSign)
                        ++crossingsAfterSettle;
                    lastSettleSign = s;
                }
            }
        }
    } else {
        iaeAfterSettle += ae * kDtS;
        maxAbsErrAfterSettle = std::max(maxAbsErrAfterSettle, ae);
        if (sign != 0) {
            if (lastSettleSign != 0 && sign != lastSettleSign)
                ++crossingsAfterSettle;
            lastSettleSign = sign;
        }
    }
}

// Компактная строка шага. Вызывается ТОЛЬКО из TRACE_PATH(...), поэтому
// дорогое форматирование не выполняется, когда трассировка выключена.
static QString formatStepMetrics(const StepMetrics &m)
{
    const char *axis = (m.axis == StepMetrics::Axis::Yaw)   ? "YAW"
                     : (m.axis == StepMetrics::Axis::Pitch) ? "PITCH" : "NONE";
    return QString("[METRIC] axis=%1 n=%2 settle=%3ms cross=%4/%5 IAE=%6/%7 over=%8 TV=%9 peak=%10 cmdFlip=%11")
            .arg(QString::fromLatin1(axis))
            .arg(m.samples)
            .arg(m.settleMs, 0, 'f', 0)
            .arg(m.crossings)
            .arg(m.crossingsAfterSettle)
            .arg(m.iae, 0, 'f', 3)
            .arg(m.iaeAfterSettle, 0, 'f', 3)
            .arg(m.overshootDeg, 0, 'f', 2)
            .arg(m.cmdTV, 0, 'f', 2)
            .arg(m.cmdPeak, 0, 'f', 2)
            .arg(m.cmdFlips);
}

// ═══════════════════════════════════════════════════════════════════
//  Диагностика модели ГСП: structured per-tick запись (только при трассировке)
//  Все методы начинаются с проверки tracePathEnabled() — того же кэшированного
//  GOEN_TRACE_PATH, что и TRACE_PATH. В выключенном пути нет ни аллокаций,
//  ни форматирования, ни печати: поведение контура остаётся прежним.
// ═══════════════════════════════════════════════════════════════════
void GyroPlatformHandler::setAutotunePeriodMs(int ms)
{
    m_autotunePeriodMs = std::clamp(ms, 5, 100);
}

void GyroPlatformHandler::plantLogReset()
{
    if (!tracePathEnabled())
        return;
    // Массив не очищаем: читаются только первые m_plantLogCount отсчётов.
    m_plantLogCount   = 0;
    m_plantLogHead    = 0;
    m_plantLogDropped = 0;
}

void GyroPlatformHandler::plantLogSample(int64_t tMs, float cmdYaw, float cmdPitch,
                                         float actualYaw, float actualPitch,
                                         float errYaw, float errPitch,
                                         bool autotuneActive)
{
    if (!tracePathEnabled())
        return;
    PlantLogRecord &r = m_plantLog[m_plantLogHead];
    r.tMs            = tMs;
    r.cmdYaw         = cmdYaw;
    r.cmdPitch       = cmdPitch;
    r.actualYaw      = actualYaw;
    r.actualPitch    = actualPitch;
    r.errYaw         = errYaw;
    r.errPitch       = errPitch;
    r.autotuneActive = autotuneActive;
    m_plantLogHead = (m_plantLogHead + 1) % PlantLogRecord::kCapacity;
    if (m_plantLogCount < PlantLogRecord::kCapacity)
        ++m_plantLogCount;
    else
        ++m_plantLogDropped;
}

void GyroPlatformHandler::plantLogDumpAndSummarize(const char *reason)
{
    if (!tracePathEnabled())
        return;

    const char *why = (reason != nullptr) ? reason : "unknown";
    if (m_plantLogCount <= 0) {
        qInfo().noquote() << QString("[PLANT] SUMMARY reason=%1 n=0 (empty)").arg(why);
        return;
    }

    // Политика печати (чтобы лог оставался управляемым):
    //   • каждый 32-й отсчёт — равномерная сетка по всему окну;
    //   • плюс ВСЕ отсчёты на фронтах команды (|Δcmd| > 0.5 °/с) — именно тут
    //     оценивается задержка по первому заметному |Δactual|;
    //   • плюс первый отсчёт;
    //   • жёсткий предел 256 строк [PLANT].
    // Полный набор данных остаётся в кольце (4096 отсчётов), печать — сжатое
    // представление. При очень длинном сценарии лимит может обрезать хвост,
    // но сводка ниже считается по ВСЕМ отсчётам кольца.
    static constexpr int   kStride   = 32;     // 4096/32 = 128 базовых строк
    static constexpr int   kMaxLines = 256;    // потолок вывода
    static constexpr float kEdge     = 0.5f;   // порог фронта команды, °/с

    const int start = (m_plantLogHead - m_plantLogCount + PlantLogRecord::kCapacity)
                      % PlantLogRecord::kCapacity;
    int printed = 0;
    float prevCmdYaw = 0.0f, prevCmdPitch = 0.0f;
    bool havePrev = false;
    for (int i = 0; i < m_plantLogCount; ++i) {
        const PlantLogRecord &r = m_plantLog[(start + i) % PlantLogRecord::kCapacity];
        const bool edge = !havePrev ||
                          std::fabs(r.cmdYaw - prevCmdYaw) > kEdge ||
                          std::fabs(r.cmdPitch - prevCmdPitch) > kEdge;
        prevCmdYaw = r.cmdYaw;
        prevCmdPitch = r.cmdPitch;
        havePrev = true;
        if (i != 0 && (i % kStride) != 0 && !edge)
            continue;
        qInfo().noquote() << QString("[PLANT] id=%1 t=%2 cmd=%3/%4 actual=%5/%6 err=%7/%8 axis=%9")
            .arg(i)
            .arg(r.tMs)
            .arg(r.cmdYaw, 0, 'f', 3)
            .arg(r.cmdPitch, 0, 'f', 3)
            .arg(r.actualYaw, 0, 'f', 3)
            .arg(r.actualPitch, 0, 'f', 3)
            .arg(r.errYaw, 0, 'f', 3)
            .arg(r.errPitch, 0, 'f', 3)
            .arg(r.autotuneActive ? "AUTO" : "SETPOS");
        if (++printed >= kMaxLines)
            break;
    }

    // Сводка по ВСЕМ отсчётам: по ней видно, хватает ли возбуждения
    // (cmd min/max) и двигалась ли платформа (actual min/max).
    const float inf = std::numeric_limits<float>::infinity();
    float cyMin = inf, cyMax = -inf, cpMin = inf, cpMax = -inf;
    float ayMin = inf, ayMax = -inf, apMin = inf, apMax = -inf;
    auto acc = [](float v, float &mn, float &mx) {
        if (!std::isfinite(v))
            return;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    };
    auto fixup = [](float &mn, float &mx) {
        if (mn > mx) { mn = 0.0f; mx = 0.0f; }
    };
    int autoCount = 0, edges = 0;
    float prevCy = 0.0f, prevCp = 0.0f;
    bool prevValid = false;
    for (int i = 0; i < m_plantLogCount; ++i) {
        const PlantLogRecord &r = m_plantLog[(start + i) % PlantLogRecord::kCapacity];
        if (r.autotuneActive)
            ++autoCount;
        if (prevValid &&
            (std::fabs(r.cmdYaw - prevCy) > kEdge ||
             std::fabs(r.cmdPitch - prevCp) > kEdge))
            ++edges;
        prevCy = r.cmdYaw; prevCp = r.cmdPitch; prevValid = true;
        acc(r.cmdYaw, cyMin, cyMax);
        acc(r.cmdPitch, cpMin, cpMax);
        acc(r.actualYaw, ayMin, ayMax);
        acc(r.actualPitch, apMin, apMax);
    }
    fixup(cyMin, cyMax); fixup(cpMin, cpMax);
    fixup(ayMin, ayMax); fixup(apMin, apMax);

    const int64_t firstMs = m_plantLog[start].tMs;
    const int64_t lastMs  = m_plantLog[(start + m_plantLogCount - 1)
                                       % PlantLogRecord::kCapacity].tMs;
    qInfo().noquote() << QString("[PLANT] SUMMARY reason=%1 n=%2 dropped=%3 "
                                 "span=%4..%5 (%6 ms) "
                                 "cmdYaw=[%7,%8] cmdPitch=[%9,%10] "
                                 "actualYaw=[%11,%12] actualPitch=[%13,%14] "
                                 "edges=%15 auto=%16")
        .arg(why)
        .arg(m_plantLogCount)
        .arg(m_plantLogDropped)
        .arg(firstMs).arg(lastMs).arg(lastMs - firstMs)
        .arg(cyMin, 0, 'f', 3).arg(cyMax, 0, 'f', 3)
        .arg(cpMin, 0, 'f', 3).arg(cpMax, 0, 'f', 3)
        .arg(ayMin, 0, 'f', 3).arg(ayMax, 0, 'f', 3)
        .arg(apMin, 0, 'f', 3).arg(apMax, 0, 'f', 3)
        .arg(edges).arg(autoCount);
}

namespace trackerFlagDetail {

// ─── Безопасная передача experimental-флагов в TrackerAdapter ───────────────
// Публичные сеттеры добавляются A1 в vdb_vrt_tracker_adapter_impl.hpp.
// Ожидаемые имена (используются и как primary, и как fallback-алиасы):
//   setUseDt(bool) / setUseDtPid(bool)
//   setUseVelocityFF(bool) / setUseVelocityFeedforward(bool)
//   setUseTwoDof(bool) / setUse2Dof(bool)
//   setEventDrivenStep(bool) / setEventDriven(bool)
// Проверка на этапе компиляции (C++20) позволяет собрать проект и ДО появления
// сеттеров: отсутствующий сеттер даёт warning в логе, а не ошибку сборки.

template <typename T> concept HasSetUseDt          = requires(T &a) { a.setUseDt(bool{}); };
template <typename T> concept HasSetUseDtPid       = requires(T &a) { a.setUseDtPid(bool{}); };
template <typename T> concept HasSetUseVelocityFF  = requires(T &a) { a.setUseVelocityFF(bool{}); };
template <typename T> concept HasSetVelFFLong      = requires(T &a) { a.setUseVelocityFeedforward(bool{}); };
template <typename T> concept HasSetUseTwoDof      = requires(T &a) { a.setUseTwoDof(bool{}); };
template <typename T> concept HasSetUse2Dof        = requires(T &a) { a.setUse2Dof(bool{}); };
template <typename T> concept HasSetEventDriven    = requires(T &a) { a.setEventDrivenStep(bool{}); };
template <typename T> concept HasSetEventDrivenAlt = requires(T &a) { a.setEventDriven(bool{}); };

template <typename T>
void apply(T &a, bool useDt, bool useFF, bool use2dof, bool eventDriven)
{
    if constexpr (HasSetUseDt<T>)          a.setUseDt(useDt);
    else if constexpr (HasSetUseDtPid<T>)  a.setUseDtPid(useDt);
    else if (useDt) qWarning() << "[TRACK] TrackerAdapter::setUseDt(bool) not found — Use_Dt_PID not applied";

    if constexpr (HasSetUseVelocityFF<T>)  a.setUseVelocityFF(useFF);
    else if constexpr (HasSetVelFFLong<T>) a.setUseVelocityFeedforward(useFF);
    else if (useFF) qWarning() << "[TRACK] TrackerAdapter::setUseVelocityFF(bool) not found — Use_Velocity_FF not applied";

    if constexpr (HasSetUseTwoDof<T>)      a.setUseTwoDof(use2dof);
    else if constexpr (HasSetUse2Dof<T>)   a.setUse2Dof(use2dof);
    else if (use2dof) qWarning() << "[TRACK] TrackerAdapter::setUseTwoDof(bool) not found — Use_TwoDOF not applied";

    if constexpr (HasSetEventDriven<T>)     a.setEventDrivenStep(eventDriven);
    else if constexpr (HasSetEventDrivenAlt<T>) a.setEventDriven(eventDriven);
    // Отсутствие event-сеттера НЕ предупреждение: хендлер сам вызывает step()
    // из updateTrackerObject(), адаптеру достаточно гейта newValDist.
}

} // namespace trackerFlagDetail


GyroPlatformHandler::GyroPlatformHandler(Goen220GyroPlatformHost *const host, QObject *parent)
    : QObject(parent)
    , m_pHost(host)
    , m_zero(false)
    , m_pohod(false)
    , m_pilot(false)
    , m_park(false)
    , m_stabilization(true)
    , m_yawAngle(0.0f)
    , m_pitchAngle(0.0f)
    , m_yawSpeed(0.0f)
    , m_pitchSpeed(0.0f)
    , m_tracking(false)
    , m_tvFieldWGrad(0.0f)
    , m_tvFieldHGrad(0.0f)
    , m_enableStabAfterZero(false)
    , m_pPidW(new Pid(0.05f, 0.0f, 0.0f))
    , m_pPidH(new Pid(0.025f, 0.0f, 0.0f))
    , m_pTimerForUpdateSpeed(nullptr)
    , m_compensateGyroDrift(false)
    , m_lockCompensateGyroDrift(false)
    , m_yawCorr(-0.355f)
    , m_pitchCorr(-0.530f)
{
    // Раньше этот таймер создавался без parent и оставался в main thread,
    // когда хендлер переехал в m_gspThread — калибровка работала с разбросом
    // по потокам. Теперь он ребёнок хендлера и переезжает вместе с ним.
    m_pTimerForUpdateSpeed = new QTimer(this);

    initGyroPlatform();

    // Таймер калибровки
    m_pCalWarmupTimer = new QTimer(this);
    m_pCalWarmupTimer->setSingleShot(true);
    connect(m_pCalWarmupTimer, &QTimer::timeout,
            this, &GyroPlatformHandler::onCalWarmupFinished);

    m_pCalDurationTimer = new QTimer(this);
    m_pCalDurationTimer->setSingleShot(true);
    connect(m_pCalDurationTimer, &QTimer::timeout,
            this, &GyroPlatformHandler::onCalMeasureFinished);


    // Путь к конфигурационному файлу по умолчанию
    m_settingsFilePath = QCoreApplication::applicationDirPath() + "/config.ini";

    // Таймер TrackerAdapter: периодический step(). Сам адаптер создаётся лениво
    // в initTrackerAdapter() при первом захвате — к этому моменту main_app уже
    // вызвал setSettingsManager()/setSettingsFilePath().
    m_pTimerAdapter = new QTimer(this);
    m_pTimerAdapter->setSingleShot(false);
    connect(m_pTimerAdapter, &QTimer::timeout,
            this, &GyroPlatformHandler::adapterStep);

    m_pControlTimer = new QTimer(this);
    m_pControlTimer->setSingleShot(false);
    connect(m_pControlTimer, &QTimer::timeout,
            this, &GyroPlatformHandler::controlStep);

    // SETPOS: полоса замораживания интеграла = уже существующая полоса
    // сходимости метрик/автотюнера (0.4°). Внутри неё остаток считается
    // закрытым — интеграл не копит, команда не сползает при застывшей ошибке.
    // Вне полосы интегратор работает как прежде; усиления не меняются.
    m_setposTuned.integralBandDeg = static_cast<float>(StepMetrics::kBandDeg);
}


void GyroPlatformHandler::setSettingsManager(SettingsManager *sm)
{
    m_pSettings = sm;
    restoreAutotuneGains();
    loadPlatformModelAndSchedule();
}

void GyroPlatformHandler::loadPlatformModelAndSchedule()
{
    if (m_pSettings == nullptr) return;
    m_platformModel = m_pSettings->readPlatformModel();
    m_platformModelLoaded = true;
    if (m_platformModel.valid) {
        // Повторного цикла НЕТ: параметры уже сертифицированы.
        qInfo() << "[PLATFORM_ID] loaded from config.ini, valid=true, skip auto-cycle"
                << "delayMs=" << m_platformModel.delayMs
                << "tauMs=" << m_platformModel.tauMs
                << "resHz=" << m_platformModel.resHz
                << "vmax=" << m_platformModel.vmaxDegS;
        m_platformIdAutoPending = false;
        return;
    }
    m_platformIdAutoPending = true;
    // Старт отложен: UART подключается через 7 с после инициализации демона.
    // Дополнительно проверяем стабилизацию в maybeAutoStartPlatformId().
    if (!m_platformIdAutoScheduled) {
        m_platformIdAutoScheduled = true;
        QTimer::singleShot(9000, this, &GyroPlatformHandler::maybeAutoStartPlatformId);
    }
}

void GyroPlatformHandler::onVideoReady()
{
    if (m_videoReady)
        return;
    m_videoReady = true;
    qInfo() << "[PLATFORM_ID] video pipeline READY (sig_STREAM_RDY) —"
               " auto-identification gate opened";
    maybeAutoStartPlatformId();
}

void GyroPlatformHandler::maybeAutoStartPlatformId()
{
    if (!m_platformIdAutoPending || m_platformId.isRunning()) return;
    // Сначала видео, потом идентификация: без готового пайплайна цикл
    // забирает UART/контур и мешает старту камер.
    if (!m_videoReady) {
        if (!m_videoWaitLogged) {
            m_videoWaitLogged = true;
            qInfo() << "[PLATFORM_ID] waiting for video pipeline"
                       "(sig_STREAM_RDY) before auto-identification";
        }
        return;
    }
    if (m_autotuner.active() || m_tracking || m_positionModeActive) return;
    // Свежая внешняя команда движения имеет приоритет: не стартуем
    // идентификацию поверх неё (иначе она опять перехватит управление).
    if (m_speedHold.active(QDateTime::currentMSecsSinceEpoch())) return;
    if (!m_stabilization) {
        // Старт только когда стабилизация ЗАПРОШЕНА (GSP.connect → STAB_EN).
        // Это не доказательство готовности: BUSY ждёт STATUS/MODE 0xC1.
        return;
    }
    qInfo() << "[PLATFORM_ID] BUSY gate armed: waiting real STATUS/MODE"
               "(126 = platform in transition, no excitation until 0xC1)";
    startPlatformId();
}

void GyroPlatformHandler::startPlatformId()
{
    m_platformIdSink.resetStatusTiming();
    PlatformIdentifier::LimitSnapshot base{};
    m_platformIdSink.limits(base);
    if (!base.valid) {
        qWarning() << "[PLATFORM_ID] START rejected: no verified control limits";
        return;
    }
    base.externalVmaxDegS = m_platformModel.vmaxDegS;
    base.externalVmaxValid = m_platformModel.valid && m_platformModel.vmaxMeasured;
    // Адаптер нужен ДО вызова start(): sink::canExcite() проверяет его наличие.
    initTrackerAdapter();
    if (m_pTrackerAdapter) m_pTrackerAdapter->startTracking();
    if (!m_platformId.start(base, m_yawAngle, m_pitchAngle)) {
        qWarning() << "[PLATFORM_ID] START rejected: active cycle or excitation gate closed"
                   << "(autotune=" << m_autotuner.active() << " tracking=" << m_tracking
                   << " setpos=" << m_positionModeActive << ")";
        return;
    }
    m_platformIdAutoPending = false;
    m_pTimerAdapter->stop();          // только controlStep() шагает адаптер
    m_pControlTimer->start(std::max(5, m_controlPeriodMs));
    publishActivity();
    qInfo() << "[PLATFORM_ID] START: SET_LIMITS before any movement"
            << "yaw=" << m_yawAngle << "pitch=" << m_pitchAngle;
}

void GyroPlatformHandler::finalizePlatformIdCycle()
{
    const auto &r = m_platformId.result();
    publishActivity();
    if (m_pControlTimer) m_pControlTimer->stop();
    if (m_pTimerAdapter && m_tracking) m_pTimerAdapter->start(m_adapterStepMs);
    if (r.valid) {
        if (m_pSettings) m_pSettings->savePlatformModel(r);
        m_platformModel = m_pSettings->readPlatformModel();
        qInfo() << "[PLATFORM_ID] RESULT saved (Valid=true):"
                << "delayMs=" << r.delayMs.value << "tauMs=" << r.tauMs.value
                << "resHz=" << r.resHz.value << "vmax=" << r.vmaxDegS.value;
    } else {
        // Честно: при прерывании/невалидном результате флаг остаётся false.
        qWarning() << "[PLATFORM_ID] RESULT invalid, Valid stays false:"
                   << QString::fromStdString(r.reason);
    }
}

void GyroPlatformHandler::stopPlatformId()
{
    if (!m_platformId.isRunning()) return;
    m_platformId.stop("external STOP (0x3F)");
    if (m_pControlTimer) m_pControlTimer->stop();
    if (m_pHost) m_pHost->setControlSpeed(0.0f, 0.0f);
    if (m_pTimerAdapter && m_tracking) m_pTimerAdapter->start(m_adapterStepMs);
    publishActivity();
    // Флаг Valid остаётся false — цикл повторится при следующем старте.
    qInfo() << "[PLATFORM_ID] STOP: limits restored, zero speed";
}

// ═══════════════════════════════════════════════════════════════════════════
//  Sink: всё возбуждение идёт через TrackerAdapter::stepWithError.
// ═══════════════════════════════════════════════════════════════════════════
bool GyroPlatformHandler::PlatformIdSink::canExcite() const
{
    return m_h->m_stabilization && !m_h->m_autotuner.active() &&
           !m_h->m_tracking && !m_h->m_positionModeActive &&
           m_h->m_pHost != nullptr && m_h->m_pTrackerAdapter != nullptr;
}

std::int64_t GyroPlatformHandler::PlatformIdSink::nowMs() const
{
    return QDateTime::currentMSecsSinceEpoch();
}

bool GyroPlatformHandler::PlatformIdSink::rxTelemetry100Hz() const
{
    // В сервисе нет RX-потока телеметрии >=100 Гц: a_real НЕ сертифицируем.
    return false;
}

void GyroPlatformHandler::PlatformIdSink::limits(
    PlatformIdentifier::LimitSnapshot &out) const
{
    out = PlatformIdentifier::LimitSnapshot{};
    if (m_h->m_pSettings == nullptr) return;
    const auto &tc = m_h->m_pSettings->settings_store.trackerCtl;
    const auto &sp = m_h->m_pSettings->settings_store.setPos;
    out.outLimYaw   = tc.Channel[0].Axis[0].OutLim;
    out.outLimPitch = tc.Channel[0].Axis[1].OutLim;
    out.iLimYaw     = tc.Channel[0].Axis[0].ILim;
    out.iLimPitch   = tc.Channel[0].Axis[1].ILim;
    out.slewLimit   = tc.slewLimit;
    out.maxSpeed    = sp.maxSpeed;
    out.maxAccel    = sp.maxAccel;
    out.maxJerk     = sp.maxJerk;
    out.stepMs      = tc.stepMs;
    out.useDtPid    = tc.useDtPid;
    out.useVelocityFF = tc.useVelocityFF;
    out.valid = std::isfinite(out.outLimYaw) && std::isfinite(out.outLimPitch) &&
                out.outLimYaw > 0.0f && out.outLimPitch > 0.0f;
}

void GyroPlatformHandler::PlatformIdSink::applyLimits(
    const PlatformIdentifier::LimitSnapshot &safe)
{
    if (m_h->m_pSettings == nullptr) return;
    auto &tc = m_h->m_pSettings->settings_store.trackerCtl;
    auto &sp = m_h->m_pSettings->settings_store.setPos;
    tc.Channel[0].Axis[0].OutLim = safe.outLimYaw;
    tc.Channel[0].Axis[1].OutLim = safe.outLimPitch;
    tc.Channel[0].Axis[0].ILim   = safe.iLimYaw;
    tc.Channel[0].Axis[1].ILim   = safe.iLimPitch;
    tc.slewLimit = safe.slewLimit;
    tc.stepMs    = safe.stepMs;
    tc.useDtPid  = safe.useDtPid;
    tc.useVelocityFF = false;
    sp.maxSpeed = safe.maxSpeed;
    sp.maxAccel = safe.maxAccel;
    sp.maxJerk  = safe.maxJerk;
    // Никакой записи в config.ini: меняем только RAM-копию настроек.
    if (m_h->m_pTrackerAdapter) {
        m_h->m_pTrackerAdapter->setSlewLimit(safe.slewLimit);
        m_h->m_pTrackerAdapter->setNewKoefs(m_h->buildMultiplexors());
    }
}

void GyroPlatformHandler::PlatformIdSink::restoreLimits(
    const PlatformIdentifier::LimitSnapshot &baseline)
{
    if (m_h->m_pSettings == nullptr) return;
    auto &tc = m_h->m_pSettings->settings_store.trackerCtl;
    auto &sp = m_h->m_pSettings->settings_store.setPos;
    tc.Channel[0].Axis[0].OutLim = baseline.outLimYaw;
    tc.Channel[0].Axis[1].OutLim = baseline.outLimPitch;
    tc.Channel[0].Axis[0].ILim   = baseline.iLimYaw;
    tc.Channel[0].Axis[1].ILim   = baseline.iLimPitch;
    tc.slewLimit = baseline.slewLimit;
    tc.stepMs    = baseline.stepMs;
    tc.useDtPid  = baseline.useDtPid;
    tc.useVelocityFF = baseline.useVelocityFF;
    sp.maxSpeed = baseline.maxSpeed;
    sp.maxAccel = baseline.maxAccel;
    sp.maxJerk  = baseline.maxJerk;
    if (m_h->m_pTrackerAdapter) {
        m_h->m_pTrackerAdapter->setSlewLimit(baseline.slewLimit);
        m_h->m_pTrackerAdapter->setNewKoefs(m_h->buildMultiplexors());
        m_h->applyTrackerControlFlags();
    }
}

void GyroPlatformHandler::PlatformIdSink::issueSpeed(
    float yawDegS, float pitchDegS, bool resetControl)
{
    if (!m_h->m_pTrackerAdapter) return;
    // Front mark at the real issue point: the accel/v estimator matches the
    // subsequent native STATUS angle frames against THIS timestamp.
    noteCommand(nowMs(), yawDegS, pitchDegS);
    if (resetControl) m_h->m_pTrackerAdapter->resetControlState();
    // FF-вход stepWithError — уже существующий путь скорости; ninguno UART.
    m_h->m_pTrackerAdapter->stepWithError(0.0f, 0.0f,
        static_cast<float>(m_h->m_controlPeriodMs) / 1000.0f,
        true, yawDegS, pitchDegS, nullptr);
}

void GyroPlatformHandler::PlatformIdSink::zeroSpeed()
{
    // SETTLE: уставка должна быть НЕ меньше. Никакого setControlSpeed(0,0)
    // из чужих путей, пока идентификация удерживает режим после READY.
    if (m_h->m_platformId.phase() == PlatformIdentifier::Phase::SETTLE) {
        qWarning() << "[PLATFORM_ID] SETTLE: zeroSpeed rejected — setpoint held";
        return;
    }
    if (m_h->m_pHost) m_h->m_pHost->setControlSpeed(0.0f, 0.0f);
}

// ═══════════════════════════════════════════════════════════════════════════
//  Absolute motor zero (HOME_ZERO): SETPOS command + STATUS-only confirmation.
//  Nothing here measures, fits or evaluates anything: the identifier may start
//  its evaluation ONLY after motorZeroReached() returns true.
// ═══════════════════════════════════════════════════════════════════════════
void GyroPlatformHandler::PlatformIdSink::applyFastZeroGains()
{
    if (m_h == nullptr || m_h->m_pSettings == nullptr || m_zeroFastGains)
        return;
    // Адаптер берёт PID из m_curChannel, который может отличаться от
    // m_ChannelId (TV/TPV). На время возврата в ноль обновляем ОБА канала,
    // чтобы ось Y гарантированно получила быстрые усиления.
    for (int ch = 0; ch < 2; ++ch) {
        auto &ax = m_h->m_pSettings->settings_store.trackerCtl.Channel[ch].Axis;
        for (int a = 0; a < 2; ++a) {
            if (ch == 0)
                m_zeroSavedGains[a] = {ax[a].Kp, ax[a].Ki, ax[a].Kd,
                                       ax[a].ILim, ax[a].OutLim};
            ax[a].Kp = 20.0f; ax[a].Ki = 0.0f; ax[a].Kd = 2.0f;
            ax[a].ILim = 2.0f; ax[a].OutLim = 40.0f;
        }
    }
    m_zeroFastGains = true;
    if (m_h->m_pTrackerAdapter) {
        m_h->m_pTrackerAdapter->setNewKoefs(m_h->buildMultiplexors());
        // Быстрый путь адаптера (slowdown=1, плавный FF) ТОЛЬКО на время
        // возврата в ноль; обычный SETPOS остаётся байт-в-байт прежним.
        m_h->m_pTrackerAdapter->setFastZeroReturn(true);
    }
    log("info", "[HOME_ZERO] fast gains Kp20/Kd2, outLim40 until zero confirmed");
}

void GyroPlatformHandler::PlatformIdSink::restoreFastZeroGains()
{
    if (!m_zeroFastGains || m_h == nullptr || m_h->m_pSettings == nullptr)
        return;
    // SETPOS/адаптер всегда берут PID из канала 0 (логовое `ch=0x0`),
    // поэтому быстрые усиления обязаны попасть именно сюда.
    for (int ch = 0; ch < 2; ++ch) {
        auto &ax = m_h->m_pSettings->settings_store.trackerCtl.Channel[ch].Axis;
        for (int a = 0; a < 2; ++a) {
            ax[a].Kp = m_zeroSavedGains[a].kp;
            ax[a].Ki = m_zeroSavedGains[a].ki;
            ax[a].Kd = m_zeroSavedGains[a].kd;
            ax[a].ILim = m_zeroSavedGains[a].iLim;
            ax[a].OutLim = m_zeroSavedGains[a].outLim;
        }
    }
    m_zeroFastGains = false;
    if (m_h->m_pTrackerAdapter) {
        m_h->m_pTrackerAdapter->setFastZeroReturn(false);
        m_h->m_pTrackerAdapter->setNewKoefs(m_h->buildMultiplexors());
    }
    log("info", "[HOME_ZERO] board gains restored — measurements use config PID");
}

void GyroPlatformHandler::PlatformIdSink::resetMotorZero()
{
    restoreFastZeroGains();
    m_zeroHoldActive = false;
    m_zeroAwaitingTelemetry = false;
    m_zeroLastLogMs = 0;
    m_zeroCommanded = false;
    m_zeroReached   = false;
    m_zeroFailed    = false;
    m_zeroCmdMs = 0; m_zeroBandSinceMs = 0; m_zeroLastFrameMs = 0;
    m_zeroAxisMs[0] = m_zeroAxisMs[1] = 0;
    m_zeroAxisDeg[0] = m_zeroAxisDeg[1] = 0.0f;
    m_zeroMaxAbsDeg[0] = m_zeroMaxAbsDeg[1] = 0.0f;
    m_zeroBandFrames = 0;
    m_zeroFailReason.clear();
}

bool GyroPlatformHandler::PlatformIdSink::goToMotorZero()
{
    resetMotorZero();
    if (m_h == nullptr || m_h->m_pHost == nullptr) {
        m_zeroFailReason = "no GSP host: SETPOS(0,0) not issued";
        log("warning", "[HOME_ZERO] " + m_zeroFailReason);
        return false;
    }

    // 1) Stabilization must be requested before any movement. Uses the
    //    existing deduplicated requestMode() path (GSP mode only — VISCA and
    //    GStreamer are not touched).
    if (!m_h->m_stabilization || !gspStabilizationConfirmed())
        m_h->setStabilization(true);
    if (!m_h->m_stabilization) {
        m_zeroFailReason = "stabilization could not be enabled";
        log("warning", "[HOME_ZERO] " + m_zeroFailReason);
        return false;
    }

    // 2) Временные быстрые усиления ДО setPosition(): тот пересоздаёт адаптер
    //    и берёт Kp/Kd из settings_store. Штатные усиления вернутся сразу
    //    после подтверждения нуля, до первого excitation-шага.
    applyFastZeroGains();
    m_h->setPosition(0.0f, 0.0f, 0.3f);
    if (!m_h->m_positionModeActive) {
        // До прихода первой пары STATUS углы равны нулю по умолчанию, поэтому
        // профиль 0→0 недействителен. Это НЕ отказ.home — ждём телеметрию и
        // повторяем SETPOS в noteAxisAngle(). Отказ только если свежие углы
        // уже есть, а контур всё равно не активировался.
        if (m_zeroAxisMs[0] <= 0 || m_zeroAxisMs[1] <= 0) {
            m_zeroAwaitingTelemetry = true;
            m_zeroCommanded = true;
            m_zeroCmdMs = nowMs();
            log("info", "[HOME_ZERO] SETPOS(0,0,0.3) deferred: no fresh STATUS"
                       " angles yet (target==actual==0); will re-issue on first"
                       " fresh yaw+pitch frame, timeout " +
                       std::to_string(kZeroTimeoutMs) + " ms");
            return true;
        }
        m_zeroFailReason = "SETPOS(0,0,0.3) did not activate the closed loop";
        zeroSpeed();
        restoreFastZeroGains();
        log("warning", "[HOME_ZERO] " + m_zeroFailReason);
        return false;
    }

    m_zeroCommanded = true;
    m_zeroCmdMs = nowMs();
    // Активное удержание, а не «послали SETPOS и ждём»: пока HOME_ZERO не
    // подтверждён, SETPOS/HOLDPOS-контур продолжает вести платформу к (0,0)
    // (controlStep сохраняет ошибку) и на команду добавляется дрейф-биас
    // (onTrackerSpeed). Пассивный ноль под массой камеры не удерживает угол.
    m_zeroHoldActive = true;
    m_zeroLastLogMs = 0;
    log("info", "[HOME_ZERO] SETPOS(0,0,0.3) issued; ACTIVE compensated zero hold"
               " until fresh STATUS confirms |yaw|<=0.5 and |pitch|<=0.5 deg on"
               " >=10 frames over >=1000 ms, timeout " +
               std::to_string(kZeroTimeoutMs) + " ms"
               " (command alone is NOT proof)");
    return true;
}

bool GyroPlatformHandler::PlatformIdSink::zeroHoldActive() const
{
    // Одного флага из goToMotorZero() недостаточно: после complete/abort
    // идентификатор уже ушёл из HOME_ZERO, и чужой контур не должен получать
    // принудительный биас.
    return m_zeroHoldActive && m_h != nullptr && m_h->m_platformId.isRunning() &&
           m_h->m_platformId.phase() == PlatformIdentifier::Phase::HOME_ZERO;
}

void GyroPlatformHandler::PlatformIdSink::releaseMotorZeroLoop()
{
    if (m_h == nullptr)
        return;
    // HOME_ZERO is a one-shot controller. Once zero is confirmed (or the
    // attempt is aborted) the SETPOS loop must be released: canExcite()
    // requires !m_positionModeActive, and a live SETPOS controller would
    // otherwise fight the identifier's own stepWithError() excitation.
    m_h->m_positionModeActive = false;
    m_h->m_holdMode           = false;
    restoreFastZeroGains();
    m_zeroHoldActive = false;   // активный compensated-контур снят
    // Таймер НЕ останавливаем: PlatformIdentifier::tick() вызывается только из
    // controlStep(). Если остановить здесь, цикл замирает сразу после
    // CONFIRMED и никогда не уходит из HOME_ZERO в BUSY/SET_LIMITS.
    // Таймер снимется в finalizePlatformIdCycle(), когда цикл реально Finished.
    if (m_h->m_pControlTimer && !m_h->m_platformId.isRunning())
        m_h->m_pControlTimer->stop();
    m_h->publishActivity();
}

void GyroPlatformHandler::PlatformIdSink::noteAxisAngle(int axis,
                                                        std::int64_t tMs,
                                                        float deg)
{
    m_motion.addAngle(axis, tMs, deg);

    if (!m_zeroCommanded || m_zeroReached || m_zeroFailed)
        return;
    if ((axis != 0 && axis != 1) || tMs <= 0 || !std::isfinite(deg))
        return;

    m_zeroAxisMs[axis] = tMs;
    m_zeroAxisDeg[axis] = deg;

    // First fresh STATUS pair after a deferred SETPOS: real angles are now
    // known, so re-issue the zero move — 0→0 with stale zeros is not proof.
    if (m_zeroAwaitingTelemetry && m_zeroAxisMs[0] > 0 && m_zeroAxisMs[1] > 0 &&
        m_h != nullptr) {
        m_h->setPosition(0.0f, 0.0f, 0.3f);
        if (m_h->m_positionModeActive) {
            m_zeroAwaitingTelemetry = false;
            m_zeroCmdMs = tMs;             // timeout starts with the real move
            m_zeroHoldActive = true;
            m_zeroLastLogMs = 0;
            log("info", "[HOME_ZERO] SETPOS(0,0,0.3) RE-ISSUED on fresh STATUS"
                       " yaw=" + std::to_string(m_zeroAxisDeg[0]) +
                       " pitch=" + std::to_string(m_zeroAxisDeg[1]) +
                       "; active compensated zero hold");
        }
    }

    const float ad = std::fabs(deg);
    if (ad > m_zeroMaxAbsDeg[axis])
        m_zeroMaxAbsDeg[axis] = ad;

    // One counted frame per yaw STATUS callback. The pitch callback in the
    // same cycle carries a cached yaw, so counting both would double-count a
    // single physical frame pair.
    if (axis != 0 || tMs <= m_zeroLastFrameMs)
        return;
    const std::int64_t mateMs = m_zeroAxisMs[1];
    if (mateMs <= 0)
        return;
    const std::int64_t age = (tMs > mateMs) ? (tMs - mateMs) : (mateMs - tMs);
    if (age > kZeroFreshMs)
        return;   // the other axis is stale: not a fresh pair
    m_zeroLastFrameMs = tMs;

    const bool inBand = std::fabs(m_zeroAxisDeg[0]) <= kZeroBandDeg &&
                        std::fabs(m_zeroAxisDeg[1]) <= kZeroBandDeg;
    if (!inBand) {
        m_zeroBandSinceMs = 0;   // streak broken — start over, never accumulate
        m_zeroBandFrames = 0;
        return;
    }
    if (m_zeroBandSinceMs <= 0)
        m_zeroBandSinceMs = tMs;
    ++m_zeroBandFrames;

    // Latch at FRAME time: a 1 s / 10-frame streak must stay confirmed even
    // if the identifier's next poll arrives after the angle stream goes quiet.
    if (m_zeroBandFrames >= kZeroFrames &&
        m_zeroLastFrameMs - m_zeroBandSinceMs >= kZeroDwellMs)
        completeMotorZero();
}

void GyroPlatformHandler::PlatformIdSink::completeMotorZero()
{
    if (m_zeroReached)
        return;
    m_zeroReached = true;
    releaseMotorZeroLoop();
    log("info", "[HOME_ZERO] CONFIRMED by STATUS: |yaw|<=" +
               std::to_string(kZeroBandDeg) + ", |pitch|<=" +
               std::to_string(kZeroBandDeg) + " deg on " +
               std::to_string(m_zeroBandFrames) + " fresh frames over " +
               std::to_string(m_zeroLastFrameMs - m_zeroBandSinceMs) +
               " ms; SETPOS loop released, evaluation may start");
}

bool GyroPlatformHandler::PlatformIdSink::motorZeroReached()
{
    if (m_zeroReached)
        return true;   // latched; the caller must not re-arm a completed home
    if (!m_zeroCommanded) {
        if (m_zeroFailReason.empty())
            m_zeroFailReason = "no SETPOS zero commanded: nothing to confirm";
        return false;
    }

    const std::int64_t now = nowMs();
    // Диагностика каждые 500 мс: видно, почему не доходим до нуля — текущие
    // углы из нативных STATUS-кадров и реально выданные команды + биас.
    if (now - m_zeroLastLogMs >= kZeroLogEveryMs) {
        m_zeroLastLogMs = now;
        log("info", "[HOME_ZERO] drive: |yaw|=" +
            std::to_string(std::fabs(m_zeroAxisDeg[0])) + " |pitch|=" +
            std::to_string(std::fabs(m_zeroAxisDeg[1])) +
            " cmdYaw=" + std::to_string(m_h ? m_h->m_lastCmdYaw : 0.0f) +
            " cmdPitch=" + std::to_string(m_h ? m_h->m_lastCmdPitch : 0.0f) +
            " corr=" + std::to_string(m_h ? m_h->m_yawCorr : 0.0f) + "/" +
            std::to_string(m_h ? m_h->m_pitchCorr : 0.0f) +
            " inBand=" + std::to_string(m_zeroBandFrames) + "/" +
            std::to_string(kZeroFrames) + " dwell=" +
            std::to_string(m_zeroBandSinceMs > 0
                ? m_zeroLastFrameMs - m_zeroBandSinceMs : 0) + "/" +
            std::to_string(kZeroDwellMs) + " activeHold=" +
            (zeroHoldActive() ? "yes" : "no"));
    }
    // Никакого abort-а, пока активно движение к нулю: единственный отказ —
    // истёкший 15-секундный таймаут. Требование к кадрам (|yaw|<=0.5,
    // |pitch|<=0.5, >=10 кадров и >=1000 мс) сохраняется без послаблений.
    if (now - m_zeroCmdMs >= kZeroTimeoutMs) {
        m_zeroFailed = true;
        const std::int64_t lastAge = m_zeroLastFrameMs > 0
                                   ? now - m_zeroLastFrameMs : -1;
        m_zeroFailReason =
            "timeout " + std::to_string(kZeroTimeoutMs) + " ms: "
            "in-band frames=" + std::to_string(m_zeroBandFrames) + "/" +
            std::to_string(kZeroFrames) +
            ", dwell=" + std::to_string(m_zeroBandSinceMs > 0
                        ? m_zeroLastFrameMs - m_zeroBandSinceMs : 0) + "/" +
            std::to_string(kZeroDwellMs) + " ms"
            ", max|yaw|=" + std::to_string(m_zeroMaxAbsDeg[0]) +
            ", max|pitch|=" + std::to_string(m_zeroMaxAbsDeg[1]) +
            ", last frame age=" + std::to_string(lastAge) + " ms"
            ", stabilization confirmed=" +
            (gspStabilizationConfirmed() ? "yes" : "no");
        log("warning", "[HOME_ZERO] FAILED: " + m_zeroFailReason);
        // Safe abort: real zero speed on the wire + release the SETPOS loop.
        zeroSpeed();
        releaseMotorZeroLoop();
        return false;
    }

    // Normally latched inside noteAxisAngle(); this is the same criterion
    // re-checked here for the case where a poll lands between two callbacks.
    if (m_zeroBandFrames >= kZeroFrames && m_zeroBandSinceMs > 0 &&
        m_zeroLastFrameMs - m_zeroBandSinceMs >= kZeroDwellMs &&
        now - m_zeroLastFrameMs <= kZeroFreshMs)
        completeMotorZero();
    return m_zeroReached;
}

void GyroPlatformHandler::PlatformIdSink::log(const char *severity,
                                              const std::string &message)
{
    if (std::strcmp(severity, "warning") == 0)
        qWarning().noquote() << QString::fromStdString(message);
    else
        qInfo().noquote() << QString::fromStdString(message);
}

bool GyroPlatformHandler::PlatformIdSink::gspStatusMode(std::uint8_t &mode,
                                                        std::int64_t &tMs) const
{
    if (m_h->m_gspRawModeMs <= 0) return false;
    mode = m_h->m_gspRawMode;
    tMs = m_h->m_gspRawModeMs;
    return true;
}

bool GyroPlatformHandler::PlatformIdSink::gspStabilizationConfirmed() const
{
    // >=3 подряд STATUS с кодом стабилизации 0xC1 (SetModeCommand.h:16).
    return m_h->m_gspRawMode == 0xC1 && m_h->m_gspStabStreak >= 3;
}

bool GyroPlatformHandler::PlatformIdSink::telemetryAngle(float &yawDeg,
                                                         float &pitchDeg,
                                                         std::int64_t &tMs) const
{
    // Нативный поток STATUS-кадров, НЕ debug-лог [GSP] angle raw (тот сжат
    // до 1 Гц и служит только для journal). Каждый onGspMotorAngle() пишет
    // сюда свежую пару углов с меткой самого кадра.
    if (m_angleFrameCount <= 0) return false;
    const int idx = (m_angleFrameHead - 1 + kAngleRing) % kAngleRing;
    const NativeAngleFrame &f = m_angleFrames[idx];
    if (f.tMs <= 0) return false;
    yawDeg = f.yawDeg;      // rawZ
    pitchDeg = f.pitchDeg;  // −rawX, уже переведён GyroPlatformHandler
    tMs = f.tMs;
    return true;
}

bool GyroPlatformHandler::PlatformIdSink::statusTiming(StatusTiming &out) const
{
    const int cap = kStatusRing;
    auto at = [cap](const std::int64_t *ring, int head, int count, int i) {
        return ring[(head - count + i + cap) % cap];
    };
    const int n = m_statusRxCount;
    if (n < 2) return false;

    std::vector<double> gaps, replies;
    for (int i = 1; i < n; ++i) {
        const std::int64_t prev = at(m_statusRxMs, m_statusRxHead, n, i - 1);
        const std::int64_t cur  = at(m_statusRxMs, m_statusRxHead, n, i);
        const double gap = static_cast<double>(cur - prev);
        if (!(gap > 0.0 && gap < 2000.0)) continue;
        gaps.push_back(gap);
        // STATUS — request/reply: предыдущий кадр служит прокси момента
        // запроса, а первое изменение угла в этом интервале — ответу платы.
        for (int j = 0; j < m_angleChgCount; ++j) {
            const std::int64_t ch = at(m_angleChgMs, m_angleChgHead, m_angleChgCount, j);
            if (ch > prev && ch <= cur) {
                replies.push_back(static_cast<double>(ch - prev));
                break;
            }
        }
    }
    if (gaps.empty()) return false;
    auto medianOf = [](std::vector<double> v) {
        if (v.empty()) return 0.0;
        std::sort(v.begin(), v.end());
        const size_t k = v.size() / 2;
        return (v.size() % 2) ? v[k] : 0.5 * (v[k - 1] + v[k]);
    };
    auto spreadOf = [&](const std::vector<double> &v) {
        if (v.size() < 2) return 0.0;
        std::vector<double> q = v;
        std::sort(q.begin(), q.end());
        const double lo = q[(q.size() - 1) / 4], hi = q[(3 * (q.size() - 1)) / 4];
        return 0.5 * (hi - lo);
    };
    out.pollMs = medianOf(gaps);
    out.pollSpreadMs = spreadOf(gaps);
    out.pollN = static_cast<int>(gaps.size());
    out.replyMs = medianOf(replies);
    out.replySpreadMs = spreadOf(replies);
    out.replyN = static_cast<int>(replies.size());
    out.method = "internal STATUS frame markers: RX gaps (poll proxy) and first"
                 " motor-angle change after RX (reply proxy); no UART trace";
    return true;
}

void GyroPlatformHandler::PlatformIdSink::onGspStatusFrame(std::int64_t tMs)
{
    // Никакого логирования: один счётчик времени на STATUS-кадр.
    m_statusRxMs[m_statusRxHead] = tMs;
    m_statusRxHead = (m_statusRxHead + 1) % kStatusRing;
    if (m_statusRxCount < kStatusRing) ++m_statusRxCount;
}

void GyroPlatformHandler::PlatformIdSink::resetStatusTiming()
{
    m_statusRxCount = 0; m_statusRxHead = 0;
    m_angleChgCount = 0; m_angleChgHead = 0;
    m_angleFrameCount = 0; m_angleFrameHead = 0;
    for (NativeAngleFrame &f : m_angleFrames) f = NativeAngleFrame{};
    m_motion.reset();
}

void GyroPlatformHandler::PlatformIdSink::onGspMotorAngle(float rawX, float rawZ)
{
    // rawZ = yaw, rawX = −pitch_internal. Нативный STATUS-поток (~16 мс):
    // identity читает ЭТОТ буфер, а не [GSP] angle raw из qDebug (1 Гц).
    // Метка — время КАЖДОГО кадра, даже если угол не изменился.
    const std::int64_t now = QDateTime::currentMSecsSinceEpoch();
    bool changed = true;
    if (m_angleFrameCount > 0) {
        const int prev = (m_angleFrameHead - 1 + kAngleRing) % kAngleRing;
        const NativeAngleFrame &last = m_angleFrames[prev];
        changed = std::fabs(rawZ - last.yawDeg) > 1e-6f ||
                  std::fabs(rawX + last.pitchDeg) > 1e-6f;
    }
    if (changed && m_angleFrameCount > 0) {
        m_angleChgMs[m_angleChgHead] = now;
        m_angleChgHead = (m_angleChgHead + 1) % kStatusRing;
        if (m_angleChgCount < kStatusRing) ++m_angleChgCount;
    }
    NativeAngleFrame &f = m_angleFrames[m_angleFrameHead];
    f.tMs = now;
    f.yawDeg = rawZ;
    f.pitchDeg = -rawX;
    m_angleFrameHead = (m_angleFrameHead + 1) % kAngleRing;
    if (m_angleFrameCount < kAngleRing) ++m_angleFrameCount;
}


void GyroPlatformHandler::restoreAutotuneGains()
{
    if (m_pSettings == nullptr)
        return;
    const SettingsManager::AutotuneGainsCfg &ag =
            m_pSettings->settings_store.autotuneGains;
    if (!ag.valid || !std::isfinite(ag.kpYaw) || !std::isfinite(ag.kdYaw) ||
        !std::isfinite(ag.kpPitch) || !std::isfinite(ag.kdPitch) ||
        ag.kpYaw <= 0.0f || ag.kdYaw < 0.0f ||
        ag.kpPitch <= 0.0f || ag.kdPitch < 0.0f) {
        // Нет сохранённой пары — SETPOS остаётся на конфигных усилениях.
        return;
    }
    m_setposTuned.valid  = true;
    m_setposTuned.kpX    = ag.kpYaw;
    m_setposTuned.kdX    = ag.kdYaw;
    m_setposTuned.kpY    = ag.kpPitch;
    m_setposTuned.kdY    = ag.kdPitch;
    m_setposTuned.integralBandDeg = static_cast<float>(StepMetrics::kBandDeg);
    // Режим демпфирования восстанавливается ВМЕСТЕ с парой Kp/Kd, иначе
    // автотюнер и SETPOS работали бы в разных контурах.
    m_setposTuned.useVelocityDamping = ag.useVelocityDamping;
    qInfo() << "[AUTOTUNE] restored saved gains for SETPOS from config.ini:"
            << "yaw Kp" << ag.kpYaw << "Kd" << ag.kdYaw
            << "pitch Kp" << ag.kpPitch << "Kd" << ag.kdPitch;
}



GyroPlatformHandler::~GyroPlatformHandler()
{
    if (m_platformId.isRunning())
        m_platformId.stop("destructor");   // finally: restore limits + zero speed
    if( m_pTimerForUpdateSpeed)
        delete m_pTimerForUpdateSpeed;

    if( m_pPidH)
        delete m_pPidH;

    if( m_pPidW)
        delete m_pPidW;

    if( m_pTrackerAdapter)
        delete m_pTrackerAdapter;
}


void GyroPlatformHandler::setDrivePositionMode( const bool zero, const bool pohod, const bool pilot, const bool park)
{
    if( m_pHost == nullptr)
        return;

    // Поведение HEAD: прямой setMode без requestMode/дедупа.
    m_pTimerForUpdateSpeed->stop();
    stopTrackerAdapter();

    if( zero)
    {
        // В HEAD zero включал RotaryPlatform и только потом давал уставку (0,0):
        // в Stabilization CONTROL_POSITION не исполняется — отсюда «ноль не
        // восстанавливается». Оставляем рабочую последовательность HEAD.
        m_pHost->setMode( Goen220GyroPlatformHost::RotaryPlatform);
        m_pHost->setControlPosition( 0.0f, 0.0f);
    }

    if( pohod)
        m_pHost->setControlPosition( -170.0f, 0.0f);

    if( pilot)
        m_pHost->setControlPosition( 0.0f, 90.0f);

    if( park)
        m_pHost->setMode( Goen220GyroPlatformHost::Parkin);

    m_zero          = zero;
    m_pohod         = pohod;
    m_pilot         = pilot;
    m_park          = park;
    m_stabilization = false;

    emit positionModeChanged( m_zero, m_pohod, m_pilot, m_park, m_stabilization);
}


void GyroPlatformHandler::setStabilization( const bool enable)
{
    if( m_pHost == nullptr)
        return;

    if( !enable && m_platformId.isRunning() &&
        m_platformId.phase() == PlatformIdentifier::Phase::SETTLE) {
        // Это сбросило бы Stabilization → RotaryPlatform и уставку в 0.
        qWarning() << "[PLATFORM_ID] SETTLE: STAB_OFF rejected — setpoint held";
        return;
    }

    if( enable) {
        // Сбрасываем доказательства готовности ДО отправки MODE: локальный
        // m_stabilization НЕ является подтверждением. READY придёт только из
        // STATUS/MODE платы (0xC1 после переходного 126).
        m_gspStabStreak = 0;
        requestMode(Goen220GyroPlatformHost::Stabilization, "STAB_EN_ON");
    }
    else {
        m_gspStabStreak = 0;
        requestMode(Goen220GyroPlatformHost::RotaryPlatform, "STAB_EN_OFF");
    }

    //m_pHost->setMode( Goen220GyroPlatformHost::RotaryPlatform);

    m_zero          = false;
    m_pohod         = false;
    m_pilot         = false;
    m_park          = false;
    m_stabilization = enable;

    if( enable)
    {
        m_lockCompensateGyroDrift = false;
        updateSpeed();
        m_pTimerForUpdateSpeed->start();
        // FIXED-TIMER НЕ criterion готовности. Цикл входит в BUSY сразу, но
        // ни одной команды не подаёт, пока STATUS/MODE не подтвердит 0xC1.
        // 9000 мс из loadPlatformModelAndSchedule() остаётся лишь верхней
        // границей (UART connect ~7 с), не доказательством готовности.
        if (m_platformIdAutoPending && !m_platformIdStabScheduled &&
            !m_platformId.isRunning()) {
            m_platformIdStabScheduled = true;
            maybeAutoStartPlatformId();
        }
    }
    else
    {
        m_pTimerForUpdateSpeed->stop();
    }
    publishActivity();

    emit positionModeChanged( m_zero, m_pohod, m_pilot, m_park, m_stabilization);
}

void GyroPlatformHandler::publishInitialPositionMode()
{
    publishActivity();
    emit positionModeChanged(m_zero, m_pohod, m_pilot, m_park, m_stabilization);
}

void GyroPlatformHandler::queueControlSpeed(const float z, const float x)
{
    bool scheduleDispatch = false;
    {
        QMutexLocker locker(&m_speedMailboxMutex);
        m_pendingSpeedZ = z;
        m_pendingSpeedX = x;
        if (!m_speedDispatchScheduled) {
            m_speedDispatchScheduled = true;
            scheduleDispatch = true;
        }
    }

    if (scheduleDispatch) {
        QMetaObject::invokeMethod(this, &GyroPlatformHandler::dispatchQueuedControlSpeed,
                                  Qt::QueuedConnection);
    }
}

void GyroPlatformHandler::dispatchQueuedControlSpeed()
{
    for (;;) {
        float z = 0.0f;
        float x = 0.0f;
        {
            QMutexLocker locker(&m_speedMailboxMutex);
            if (!m_speedDispatchScheduled) {
                return;
            }
            z = m_pendingSpeedZ;
            x = m_pendingSpeedX;
            m_pendingSpeedZ = 0.0f;
            m_pendingSpeedX = 0.0f;
            m_speedDispatchScheduled = false;
        }

        setControlSpeed(z, x);

        {
            QMutexLocker locker(&m_speedMailboxMutex);
            if (!m_speedDispatchScheduled) {
                return;
            }
        }
    }
}

void GyroPlatformHandler::procSetTrackerChannel(quint8 ch_id)
{
    m_ChannelId = ch_id;
}


// ═══════════════════════════════════════════════════════════════════
//  Экспериментальные режимы контура (все — под флагом, default false)
// ═══════════════════════════════════════════════════════════════════
void GyroPlatformHandler::setTrackerControlFlags(bool useDtPid, bool useVelocityFF,
                                                 bool useTwoDof, bool eventDrivenStep)
{
    m_useDtPid        = useDtPid;
    m_useVelocityFF   = useVelocityFF;
    m_useTwoDof       = useTwoDof;
    m_eventDrivenStep = eventDrivenStep;

    qInfo().noquote() << Q_FUNC_INFO << "TrackerControl flags:"
        << "useDtPid="      << m_useDtPid
        << "useVelocityFF=" << m_useVelocityFF
        << "useTwoDof="     << m_useTwoDof
        << "eventDrivenStep=" << m_eventDrivenStep;

    // Прямой step() меняет частоту расчёта PID: без dt интеграл/дифференциал
    // остаются привязанными к Step_MS → перерегулирование/удвоение Ki.
    if (m_eventDrivenStep && !m_useDtPid && !m_warnedEventNoDt) {
        m_warnedEventNoDt = true;
        qWarning() << "[TRACK] Event_Driven_Step=true but Use_Dt_PID=false: "
                      "direct step() changes PID rate — enable Use_Dt_PID too "
                      "(Ki/Kd are Step_MS-dependent otherwise)";
    }

    // Адаптер создаётся лениво, но флаги могли прийти и после его создания.
    if (m_pTrackerAdapter)
        applyTrackerControlFlags();
}


void GyroPlatformHandler::applyTrackerControlFlags()
{
    if (m_pTrackerAdapter == nullptr)
        return;
    trackerFlagDetail::apply(*m_pTrackerAdapter,
                             m_useDtPid, m_useVelocityFF, m_useTwoDof, m_eventDrivenStep);
}

// Диагностика SETPOS: финальный отсчёт + печать метрик обеих осей.
void GyroPlatformHandler::finishPositionMetrics(float errYaw, float errPitch)
{
    m_metricsYaw.sample(m_yawAngle, errYaw, m_metricCmdYaw);
    m_metricsPitch.sample(m_pitchAngle, errPitch, m_metricCmdPitch);
    TRACE_PATH(formatStepMetrics(m_metricsYaw));
    TRACE_PATH(formatStepMetrics(m_metricsPitch));
    TRACE_PATH("[METRIC] scenario=SETPOS done=1");
}

int GyroPlatformHandler::resolveControlPeriodMs() const
{
    int ms = 20;
    if (m_pSettings)
        ms = static_cast<int>(m_pSettings->settings_store.trackerCtl.stepMs);
    return std::clamp(ms, 5, 200);
}

// ═══ Поперечная коррекция: интеграл в ЭТАЛОН (не в ошибку) ════════════════
//   e_n   = nᵀ(y_meas − y_ref(t−τ)),  n = (−Dz, Dx)/|D|
//   c    += −k_i·e_n·dt              (мёртвая зона кванта + anti-windup)
//   ccRef  = c·n                     (адаптер ПРИБАВЛЯET к эталону, не к ошибке)
// k_i 2–4 с⁻¹ при τ≈0.1 с даёт запас ≥45° (разбор старшей модели). Старая
// аддитивная поправка в ошибку (Koren C·e_c) УДАЛЕНА: её дифференцировал
// оценщик скорости адаптера и бил по Kv. Старые ccYaw/ccPitch = 0/0.
namespace {
constexpr float kCrossKiPerS        = 2.0f;   // 2..4 с⁻¹; PC-прогон: dZ-flips↓
constexpr float kCrossQuantumDeg    = 0.002f; // мёртвая зона ≈ квант измерения
constexpr float kCrossLimitDeg      = 2.0f;   // anti-windup; = клэмп адаптера
constexpr float kCrossMinAxisDeg    = 0.5f;   // только неплоские (двухосные) ходы
constexpr float kCrossRefDelayDefS  = 0.10f;  // τ по умолчанию, с
}
static_assert(kCrossKiPerS >= 2.0f && kCrossKiPerS <= 4.0f,
              "kCrossKiPerS must be in 2..4 1/s");
static_assert(kCrossQuantumDeg > 0.0f && kCrossLimitDeg > kCrossQuantumDeg,
              "cross-correction dead zone / anti-windup limits");

// ═══ Двухфазный SETPOS: тормозное упреждение и медленный SETTLE ══════════
//   d_brake = |v_along|·(τ_brake + L_delay) + margin
// τ_brake — инерция привода из PlatformModel (~0.06 с), L_delay — задержка
// STATUS/команды (~0.1 с), margin 0.3–0.5°. В SETTLE: Kp×0.30, Kd×4
// (лучшая конфигурация PC-модели: perp 0.41–0.55° при dZ-flip ≤2),
// FF гасится за 0.2 с (ФНЧ адаптера делает переход bumpless).
namespace {
constexpr float   kBrakeTauDefaultS   = 0.06f;
constexpr float   kBrakeDelayDefaultS = 0.10f;
constexpr float   kBrakeMarginDeg     = 0.60f;
// Пол из-за вырожденного brake: на плате расчётный brake ≈0.6°, поэтому
// фаза SETTLE никогда не включалась и ось перелетала уже в HOLD.
constexpr float   kBrakeMinDeg        = 5.0f;
constexpr float   kSettleKpScale      = 0.70f;   // было 0.30 — ход становился слишком медленным
constexpr float   kSettleKdScale      = 5.00f;
constexpr float   kSettleFfRampS      = 0.17f;
constexpr int64_t kSettleMaxMs        = 2000;   // страховка от вечного SETTLE
static_assert(kSettleKpScale > 0.0f && kSettleKpScale < 1.0f,
              "SETTLE must slow Kp but keep the loop closed");
static_assert(kSettleKdScale >= 1.0f,
              "SETTLE must not reduce measurement damping");
}

void GyroPlatformHandler::updateSetPosPhase(int64_t now, float &py, float &pp,
                                            float &vy, float &vp)
{
    if (m_holdMode) {
        m_setPosPhase = SetPosPhase::Hold;
        m_settleFfScale = 1.0f;
        m_ccLateralDeg = 0.0f;   // HoldPos/конец хода: интеграл сбрасывается
        return;
    }

    // τ и задержку берём из идентифицированной модели, если они измерены.
    const float tau = (m_platformModel.valid && m_platformModel.tauMeasured &&
                       std::isfinite(m_platformModel.tauMs) && m_platformModel.tauMs > 0.0)
        ? static_cast<float>(m_platformModel.tauMs) * 0.001f : kBrakeTauDefaultS;
    const float delay = (m_platformModel.valid && m_platformModel.delayMeasured &&
                         std::isfinite(m_platformModel.delayMs) && m_platformModel.delayMs > 0.0)
        ? static_cast<float>(m_platformModel.delayMs) * 0.001f : kBrakeDelayDefaultS;

    // На плате MotorStatus.speed всегда 0.0000 — брать для упреждения только
    // его нельзя: торможение включалось бы слишком поздно и ось «улетала».
    // Берём максимум по модулю из STATUS-скорости и аналитической скорости
    // виртуальной уставки (она уже ограничена профилем по v/a/j).
    const float brakeYaw   = (std::fabs(m_yawSpeed)   >= std::fabs(vy)) ? m_yawSpeed   : vy;
    const float brakePitch = (std::fabs(m_pitchSpeed) >= std::fabs(vp)) ? m_pitchSpeed : vp;
    const float refVy0 = vy, refVp0 = vp;   // до затухания в SETTLE — для лога
    float rem = 0.0f, vAlong = 0.0f, brake = 0.0f;
    if (!chordBrakeState(m_moveStartYaw, m_moveStartPitch,
                         m_profYaw.target(), m_profPitch.target(),
                         m_yawAngle, m_pitchAngle, brakeYaw, brakePitch,
                         tau, delay, kBrakeMarginDeg, rem, vAlong, brake))
        return;                       // вырожденный ход: фазу не трогаем
    m_setPosRemDeg = rem;
    // Диагностика торможения (только во время хода, без изменения контура):
    // когда реально сработал триггер, какой был остаток и скорости.
    if (!m_holdMode) {
        qInfo().noquote() << QString("[BRAKE] t=%1 phase=%2 rem=%3 brake=%4 vAlong=%5"
                                     " refV=%6/%7 statusV=%8/%9 pos=%10/%11")
            .arg(now)
            .arg(m_setPosPhase == SetPosPhase::Approach ? "APPROACH"
                 : (m_setPosPhase == SetPosPhase::Settle ? "SETTLE" : "HOLD"))
            .arg(rem, 0, 'f', 3).arg(brake, 0, 'f', 3).arg(vAlong, 0, 'f', 3)
            .arg(refVy0, 0, 'f', 3).arg(refVp0, 0, 'f', 3)
            .arg(brakeYaw, 0, 'f', 3).arg(brakePitch, 0, 'f', 3)
            .arg(m_yawAngle, 0, 'f', 3).arg(m_pitchAngle, 0, 'f', 3);
    }

    // Тормозное упреждение: уходим в медленный контур, пока есть запас пути.
    // По разбору Gemini: перелёт на больших ходах arises из-за позднего
    // торможения, когда измерение запаздывает на ~0.1 с. chBrakeState уже
    // учитывает tau/delay — используем полный расчётный путь, а не 60 %.
    const float brakeTrigger = std::max(brake, kBrakeMinDeg);
    if (m_setPosPhase == SetPosPhase::Approach && rem <= brakeTrigger) {
        m_setPosPhase = SetPosPhase::Settle;
        m_settleSinceMs = now;
        m_settleFfScale = 1.0f;
    }
    if (m_setPosPhase == SetPosPhase::Settle) {
        const float dtS = std::clamp(static_cast<float>(m_controlPeriodMs) * 0.001f,
                                     0.001f, 0.2f);
        m_settleFfScale = std::max(0.0f, m_settleFfScale - dtS / kSettleFfRampS);
        vy *= m_settleFfScale;
        vp *= m_settleFfScale;
    }

    // По разбору Gemini: проекция уставки на факт при перелёте подменяет
    // точку равновесия — ось «замирает» на выбросе и не возвращается в цель.
    // Цель в SETTLE остаётся строго инвариантной, реверс доверяем PID.
}

bool GyroPlatformHandler::setPosReadyToHold(int64_t now) const
{
    if (m_setPosPhase != SetPosPhase::Settle)
        return true;                  // обычный SETPOS/HoldPos — прежний финал
    if (m_setPosRemDeg <= static_cast<float>(StepMetrics::kBandDeg))
        return true;                  // факт доехал до полосы 0.4°
    return (now - m_settleSinceMs) > kSettleMaxMs;
}

// Независимый такт контура без рамки трекера (SETPOS / автонастройка).
void GyroPlatformHandler::controlStep()
{
    if (!m_useAdapter || !m_pTrackerAdapter || !m_pHost)
        return;
    // Каждый такт начинается с «биас снаружи»; SETPOS (SETTLE/Hold) может
    // переключить его в команду адаптера до вызова stepWithError().
    m_setposBiasFolded = false;
    // Идентификатор шагает ТОЛЬКО здесь: adapterStep()/updateTrackerObject()
    // гейтованы, поэтому за такт не бывает двух шагов адаптера.
    const bool idWasActive = m_platformId.isRunning();
    PlatformIdentifier::Excitation idExc{};
    if (idWasActive) m_platformId.tick(idExc);
    const bool idActive = m_platformId.isRunning();
    if (idWasActive && !idActive) finalizePlatformIdCycle();
    if (!m_positionModeActive && !m_autotuner.active() && !idActive) {
        m_pControlTimer->stop();
        return;
    }
    const int64_t now = QDateTime::currentMSecsSinceEpoch();
    // Эксперимент (default OFF): углы мотора приходят только в STATUS-кадрах
    // ~16 мс, контур шагает раз в 20 мс. φ̂ = φ_status + v·age, age ≤ 100 мс.
    // При выключенном флаге это ВЫЧИСЛЕНИЕ НЕ ВЫПОЛНЯЕТСЯ — feed/логи/
    // метрики получают те же самые m_yawAngle/m_pitchAngle, что и раньше.
    // См. FeedbackAngleEstimator в vdb_vrt_tracker_adapter_impl.hpp.
    const float yawForFeed = m_extrapolateFeedback
        ? FeedbackAngleEstimator::at(m_yawAngle, m_yawSpeed, m_yawStatusMs, now, m_yawStatusValid)
        : m_yawAngle;
    const float pitchForFeed = m_extrapolateFeedback
        ? FeedbackAngleEstimator::at(m_pitchAngle, m_pitchSpeed, m_pitchStatusMs, now, m_pitchStatusValid)
        : m_pitchAngle;
    float errYaw = m_diagErrYaw;
    float errPitch = m_diagErrPitch;
    // Диагностика: цель профиля SETPOS и активный шаг метрик.
    // vy/vp — аналитическая скорость ВИРТУАЛЬНОЙ уставки; она же идёт в
    // feedforward адаптера (см. ниже), чтобы контур не отставал на 16–19°
    // на больших ходах и не перелетал при остановке уставки.
    float py = 0.0f, pp = 0.0f, vy = 0.0f, vp = 0.0f;
    StepMetrics *met = nullptr;

    if (m_positionModeActive) {
        float ay=0, ap=0;
        m_profYaw.advance(now);
        m_profPitch.advance(now);
        if (m_sharedSigma && !m_holdMode) {
            // ═══ Один скалярный σ(t) на ОБЕ оси (двухосный SETPOS) ═══════
            // σ планируется по хорде |D| с теми же пределами v/a/j; каждая
            // ось получает y_i = S_i + σ·D_i и FF_i = D_i·σ'. Доли фаз
            // одинаковы, поэтому sinθ·cosθ·(T₂−T₁) из разбора формулы
            // обращается в ноль: изгиб 1.1–1.7° исчезает. Лимиты не
            // нарушаются: |D_i| ≤ |D| ⇒ |v_i| ≤ |σ'|·|D| ≤ v_max (то же
            // для a/j). Одноосные ходы и HoldPos идут прежним путём.
            float sPos = 0.0f, sVel = 0.0f, sAcc = 0.0f;
            m_profSigma.advance(now);
            m_profSigma.sample(now, sPos, sVel, sAcc);
            const double dx = static_cast<double>(m_profYaw.target())   - m_moveStartYaw;
            const double dz = static_cast<double>(m_profPitch.target()) - m_moveStartPitch;
            const double L  = static_cast<double>(m_profSigma.target()); // |D|
            const float sigma    = L > 0.0 ? static_cast<float>(sPos / L) : 0.0f;
            const float sigmaDot = L > 0.0 ? static_cast<float>(sVel / L) : 0.0f;
            py = static_cast<float>(m_moveStartYaw   + sigma * dx);
            pp = static_cast<float>(m_moveStartPitch + sigma * dz);
            vy = static_cast<float>(sigmaDot * dx);
            vp = static_cast<float>(sigmaDot * dz);
        } else {
            m_profYaw.sample(now, py, vy, ay);
            m_profPitch.sample(now, pp, vp, ap);
        }
        // Двухфазный SETPOS: d_rem/d_brake, APPROACH→SETTLE, плавный спад FF
        // и подавление реверса при перелёте (уставка = проекция факта).
        updateSetPosPhase(now, py, pp, vy, vp);
        // 1.2: две оси, два независимых флага. clamped теперь означает,
        // что КОНЕЧНАЯ цель команды была ограничена (диагностика), а не то,
        // что клампнута промежуточная виртуальная точка профиля.
        // Виртуальная уставка py/pp стартует с текущего угла и может быть
        // вне пределов оси — её НЕ клампим (иначе 90−168.711=−78.711° →
        // ложная ошибка, мгновенный HoldPos и cmd=−30 °/с без движения).
        bool clampedYaw = false, clampedPitch = false;
        errYaw   = m_posYaw.profileError(m_setPosCmdYaw,   py, m_yawAngle,   clampedYaw);
        errPitch = m_posPitch.profileError(m_setPosCmdPitch, pp, m_pitchAngle, clampedPitch);
        TRACE_PATH("[PATH] SETPOS virtual=" << shownAngle(py, m_pSettings) << "/"
                   << shownAngle(pp, m_pSettings)
                   << " actual=" << shownAngle(m_yawAngle, m_pSettings) << "/"
                   << shownAngle(m_pitchAngle, m_pSettings)
                   << " errDeg=" << errYaw << "/" << errPitch
                   << " clamped=" << clampedYaw << "/" << clampedPitch
                   << " feed=" << vy << "/" << vp
                   << " hold=" << m_holdMode);
        // HOLDPOS — вырожденный профиль: done() истинен с первого такта.
        // Завершаем ТОЛЬКО движущийся SETPOS; в SETTLE ждём, пока медленный
        // PID довезёт факт до полосы 0.4° (или истечёт страховка).
        if (!m_holdMode && m_profYaw.done(now) && m_profPitch.done(now) &&
            setPosReadyToHold(now)) {
            finishPositionMetrics(errYaw, errPitch);
            // Least-invasive стык с прежней логикой: НЕ снимаем
            // m_positionModeActive и НЕ останавливаем m_pControlTimer —
            // finishSetPosition() оставляет тот же замкнутый контур, но
            // НЕ подменяет цель текущим углом (иначе = остаточная ошибка).
            finishSetPosition();
            return;
        }
    }

    if (m_autotuner.active()) {
        // Штатный контур: адаптер получает ошибку target-actual В ГРАДУСАХ.
        const bool done = m_autotuner.feed(yawForFeed, pitchForFeed, now);
        const float err = m_autotuner.error();
        const bool yawPhase = m_autotuner.yawPhase();
        const bool bothAxes = m_autotuner.bothAxes();
        const float actual = yawPhase ? yawForFeed : pitchForFeed;
        if (bothAxes) {
            // Диагональный сценарий: обе оси активны в каждом такте.
            errYaw   = m_autotuner.errorYaw();
            errPitch = m_autotuner.errorPitch();
        } else {
            errYaw   = yawPhase ? err : 0.0f;
            errPitch = yawPhase ? 0.0f : err;
        }
        met = yawPhase ? &m_metricsYaw : &m_metricsPitch;
        if (bothAxes) {
            TRACE_PATH("[PATH] target=" << shownAngle(m_autotuner.targetYaw(), m_pSettings) << "/"
                       << shownAngle(m_autotuner.targetPitch(), m_pSettings)
                       << " actual=" << shownAngle(yawForFeed, m_pSettings) << "/"
                       << shownAngle(pitchForFeed, m_pSettings)
                       << " err=" << errYaw << "/" << errPitch << " axis=DIAG"
                       << " gspSpeed(X/Z)=" << m_pitchSpeed << "/" << m_yawSpeed);
        } else {
            TRACE_PATH("[PATH] target=" << shownAngle(m_autotuner.targetAngle(), m_pSettings)
                       << " actual=" << shownAngle(actual, m_pSettings)
                       << " err=" << err << " axis=" << (yawPhase ? "YAW" : "PITCH")
                       << " gspSpeed(X/Z)=" << m_pitchSpeed << "/" << m_yawSpeed);
        }

        // Диагностика: beginStep() выставляет gainsChanged — предыдущий шаг
        // завершён, логируем его метрики и открываем новый.
        if (m_autotuner.gainsChanged()) {
            if (bothAxes) {
                // Диагональ: метрики ведутся по обеим осям одновременно.
                if (m_metricsYaw.samples > 0)
                    TRACE_PATH(formatStepMetrics(m_metricsYaw));
                if (m_metricsPitch.samples > 0)
                    TRACE_PATH(formatStepMetrics(m_metricsPitch));
                m_metricsYaw.reset(StepMetrics::Axis::Yaw, m_autotuner.targetYaw(), yawForFeed);
                m_metricsPitch.reset(StepMetrics::Axis::Pitch, m_autotuner.targetPitch(), pitchForFeed);
                m_metricActive = &m_metricsYaw;
            } else {
                if (m_metricActive && m_metricActive->samples > 0)
                    TRACE_PATH(formatStepMetrics(*m_metricActive));
                (yawPhase ? m_metricsPitch : m_metricsYaw).clear();
                met->reset(yawPhase ? StepMetrics::Axis::Yaw : StepMetrics::Axis::Pitch,
                           m_autotuner.targetAngle(), actual);
                m_metricActive = met;
            }

            // На каждом новом шаге применяем его Kp/Kd к живому адаптеру.
            float kp = 0, kd = 0;
            m_autotuner.currentGains(kp, kd);
            if (m_pSettings) {
                if (bothAxes) {
                    // Диагональ: один набор кандидатов идёт на ОБЕ оси.
                    auto &tc = m_pSettings->settings_store.trackerCtl;
                    tc.Channel[0].Axis[0].Kp = kp; tc.Channel[0].Axis[0].Kd = kd;
                    tc.Channel[0].Axis[1].Kp = kp; tc.Channel[0].Axis[1].Kd = kd;
                } else {
                    auto &ax = m_pSettings->settings_store.trackerCtl.Channel[0]
                               .Axis[yawPhase ? 0 : 1];
                    ax.Kp = kp; ax.Kd = kd;
                }
            }
            // Кандидат шагает в ТОМ ЖЕ контуре, что и SETPOS: явные gains
            // включают демпфирование по скорости и убирают nearCenter при Ki=0.
            // integralBandDeg=0 — полоса интеграла включается только в SETPOS.
            m_autotuneStepGains = TrackerAdapter::ErrorStepGains{};
            m_autotuneStepGains.kpX = m_autotuneStepGains.kpY = kp;
            m_autotuneStepGains.kdX = m_autotuneStepGains.kdY = kd;
            m_autotuneStepGains.useVelocityDamping = m_setposTuned.useVelocityDamping;
            m_autotuneStepGains.valid = true;
            if (m_pTrackerAdapter) {
                // Сброс только PID-состояния (без stop/start — тот крашит).
                m_pTrackerAdapter->resetControlState();
                // setNewKoefs — один раз, с уже обновлённой парой осей.
                m_pTrackerAdapter->setNewKoefs(buildMultiplexors());
            }
            m_autotuner.clearGainsChanged();
            if (bothAxes) {
                qInfo() << "[AUTOTUNE] step" << m_autotuner.result().scenariosDone
                        << "DIAG" << "target"
                        << shownAngle(m_autotuner.targetYaw(), m_pSettings) << "/"
                        << shownAngle(m_autotuner.targetPitch(), m_pSettings)
                        << "Kp" << kp << "Kd" << kd;
            } else {
                qInfo() << "[AUTOTUNE] step" << m_autotuner.result().scenariosDone
                        << (yawPhase ? "YAW" : "PITCH") << "target"
                        << shownAngle(m_autotuner.targetAngle(), m_pSettings)
                        << "Kp" << kp << "Kd" << kd;
            }
        }

        if (done) {
            // feed() уже финализировал сценарий: последний отсчёт последнего
            // шага (команда осталась с предыдущего такта).
            if (bothAxes) {
                m_metricsYaw.sample(m_yawAngle, errYaw, m_metricCmdYaw);
                m_metricsPitch.sample(m_pitchAngle, errPitch, m_metricCmdPitch);
                TRACE_PATH(formatStepMetrics(m_metricsYaw));
                TRACE_PATH(formatStepMetrics(m_metricsPitch));
            } else if (met) {
                met->sample(actual, err, yawPhase ? m_metricCmdYaw : m_metricCmdPitch);
                TRACE_PATH(formatStepMetrics(*met));
            }
            // Те же «сырые» команды, что только что ушли в [METRIC]: автотюнер
            // копит их как наблюдение (без влияния на контур/cost/кандидатов).
            // Последний такт сценария выходит отсюда — дальше return.
            m_autotuner.feedCommandMetrics(m_metricCmdYaw, m_metricCmdPitch);
            TRACE_PATH("[METRIC] scenario=AUTOTUNE done=1");
            // Диагностика модели: финальный отсчёт сценария и выгрузка кольца.
            // feed() уже сбросил active(), поэтому метку ставим явно AUTO.
            if (tracePathEnabled()) {
                plantLogSample(now, m_lastCmdYaw, m_lastCmdPitch,
                               m_yawAngle, m_pitchAngle, errYaw, errPitch, true);
            }
            plantLogDumpAndSummarize("completed");
            plantLogReset();   // чтобы последующий STOP не выгрузил те же данные
            m_metricActive = nullptr;
            const auto r = m_autotuner.result();
            if (m_pSettings && r.valid) {
                // Сразу после успешного finalize() фиксируем пару на диске:
                // без этой записи она живёт только в памяти и теряется при
                // рестарте демона (config.ini остаётся 5/0.5 и 5/0).
                m_pSettings->saveAutotuneResult(r);
                auto &tc = m_pSettings->settings_store.trackerCtl;
                tc.Channel[0].Axis[0].Kp = r.kpYaw;   tc.Channel[0].Axis[0].Kd = r.kdYaw;
                tc.Channel[0].Axis[1].Kp = r.kpPitch; tc.Channel[0].Axis[1].Kd = r.kdPitch;
                if (m_pTrackerAdapter)
                    m_pTrackerAdapter->setNewKoefs(buildMultiplexors());
            }
            if (r.valid) {
                // Единственный источник усилений для SETPOS: успешно завершённый
                // AUTOTUNE. Кэш живёт отдельно от Autotuner, поэтому повторный
                // START (сбрасывает m_result) или STOP не роняют найденную пару.
                m_setposTuned.valid  = true;
                m_setposTuned.kpX    = r.kpYaw;
                m_setposTuned.kdX    = r.kdYaw;
                m_setposTuned.kpY    = r.kpPitch;
                m_setposTuned.kdY    = r.kdPitch;
                // Вместе с результатом переносим и режим контура: settle
                // кандидатов измерялся именно в нём (auto_tuner.cpp:454/584).
                m_setposTuned.useVelocityDamping = r.useVelocityDamping;
            }
            qInfo() << "[AUTOTUNE] RESULT (" << r.scenariosDone << " steps, "
                    << r.passed << " passed):"
                    << "yaw Kp" << r.kpYaw << "Kd" << r.kdYaw
                    << "settle" << r.settleYawMs << "flips" << r.flipsYaw
                    << "| pitch Kp" << r.kpPitch << "Kd" << r.kdPitch
                    << "settle" << r.settlePitchMs << "flips" << r.flipsPitch;
            if (r.valid)
                qInfo() << "[AUTOTUNE] SETPOS gains captured from RESULT"
                        << "yaw Kp" << r.kpYaw << "Kd" << r.kdYaw
                        << "| pitch Kp" << r.kpPitch << "Kd" << r.kdPitch
                        << "(config.ini unchanged)";
            if (m_pHost) m_pHost->setControlSpeed(0.0f, 0.0f);
            m_pControlTimer->stop();
            applyTrackerControlFlags();   // вернуть Use_Velocity_FF
            // Сброс интеграла адаптера: stop/startTracking(), как в stopTrackerAdapter().
            if (m_pTrackerAdapter)
                m_pTrackerAdapter->resetControlState();
            if (m_pTimerAdapter && m_tracking)
                m_pTimerAdapter->start(m_adapterStepMs);
            if (m_trackingBeforeAutotune && !m_tracking)
                setActiveLockTracking(true, true);
            m_trackingBeforeAutotune = false;
            return;
        }
        // Продолжаем общий путь: st.dist = err/fov → adapter.step().
    }

    // Во время HOME_ZERO идентификатор НЕ выдает возбуждение: он ждёт
    // STATUS-подтверждения нуля. Обнулять SETPOS-ошибку здесь было бы
    // фатально — контур держит пассивный ноль, платформа уезжает под массой
    // камеры и ни один кадр не попадает в полосу ±0.5°. Оставляем ошибку
    // SETPOS/HOLDPOS живой, чтобы контур АКТИВНО вёл к (0,0); компенсация
    // дрейфа добавится в onTrackerSpeed(). В остальных фазах идентификатор
    // уже выдал возбуждение sink'ом в tick() — второй шаг за такт запрещён.
    const bool zeroHold = m_platformIdSink.zeroHoldActive();
    if (idActive && !zeroHold) {
        errYaw = 0.0f; errPitch = 0.0f;
    }

    m_diagErrYaw = errYaw;
    m_diagErrPitch = errPitch;

    // Во время HOME_ZERO (zeroHold) идентификатор ждёт STATUS-подтверждения и
    // НЕ выдает возбуждение. Поэтому его ветка [PLANT] НЕ должна перехватывать
    // такт: иначе SETPOS-контур (m_positionModeActive) никогда не доходит до
    // stepWithError(), команда остаётся 0 и zero timeout неизбежен. В ОСТАЛЬНЫХ
    // фазах (idActive && !zeroHold) всё как раньше: [PLANT]-лог и возбуждение
    // идентификатора; SETPOS-ошибка здесь уже сохранена (см. guard выше).
    if (idActive && !zeroHold) {
        // Нативный маркер для идентификатора: [PLANT] выравненные cmd/actual.
        TRACE_PATH("[PLANT] id=1 t=" << now << " cmd=" << m_lastCmdYaw << "/"
                   << m_lastCmdPitch << " actual=" << m_yawAngle << "/"
                   << m_pitchAngle << " err=" << errYaw << "/" << errPitch
                   << " axis=" << (zeroHold ? "homeZero"
                                              : (idExc.yawDegS != 0.0f ? "yaw" : "pitch")));
    } else if (m_autotuner.active()) {
        // Ошибка сценария (target − actual, motor-angle) подаётся в кадровую
        // конвенцию адаптера со знаком, сохранённым ниже.
        //
        // ★ Инверсия знака для motor-angle фидбека ★
        // Адаптер рассчитан на оптический контур: cmd = −PID(err), угол -= cmd·dt.
        // ГСП в режиме стабилизации интегрирует команду как угол += cmd·dt.
        // Поэтому ошибку, взятую из motor status (target − actual), нужно подать
        // в адаптер с противоположным знаком — иначе обратная связь становится
        // положительной и платформа уходит в упоры (trace 07:59: err 5° → 180°).
        const float errNow = m_autotuner.error();
        const bool yawPhaseNow = m_autotuner.yawPhase();
        const bool bothAxesNow = m_autotuner.bothAxes();
        // Инверсия знака для motor-angle фидбека сохраняется и в диагонали:
        // подаём ОБЕ ошибки с тем же минусом, что и в осевом сценарии.
        const float errToAdapterYaw   = bothAxesNow ? -m_autotuner.errorYaw()
                                       : (yawPhaseNow ? -errNow : 0.0f);
        const float errToAdapterPitch = bothAxesNow ? -m_autotuner.errorPitch()
                                       : (yawPhaseNow ? 0.0f : -errNow);
        // ОТКАТ: попытка шагать через кадр (с фильтром α=0.95) на плате дала
        // cmdFlip 13–21 и TV 466–746 °/с против 4–10 и 100–260 на stepWithError.
        // Фильтр добавил задержку и усилил раскачку — возвращаем прямой шаг.
        // dt шага = период такта автонастройки (20 мс по умолчанию, 10 мс в эксперименте).
        // Эксперимент (default OFF): suppressFf=false только при включённом
        // m_autotuneUseFf. Флаг Use_Velocity_FF из конфига по умолчанию выключен,
        // поэтому для этого опыта включаем FF на время сценариев принудительно;
        // applyTrackerControlFlags() вернёт конфигурационный флаг на done/stop.
        // Со знаком/виртуальным кадром ничего не меняем.
        if (m_autotuneUseFf && !m_pTrackerAdapter->useVelocityFF())
            m_pTrackerAdapter->setUseVelocityFF(true);
        m_pTrackerAdapter->stepWithError(errToAdapterYaw, errToAdapterPitch,
                                         static_cast<float>(m_autotunePeriodMs) / 1000.0f,
                                         !m_autotuneUseFf, 0.0f, 0.0f,
                                         &m_autotuneStepGains);
        TRACE_PATH("[PATH] after stepWithError: errDeg=" << errToAdapterYaw << "/"
                   << errToAdapterPitch << " cmdToGsp=" << m_lastCmdYaw << "/" << m_lastCmdPitch);
    } else if (m_positionModeActive) {
        // SETPOS/HOLDPOS: виртуальная уставка 1.1 → ошибка 1.2 в градусах
        // системы координат PID → шаг 2 (адаптер). Никакого dist/FOV и
        // size=0.04: кадровая конвенция добавила бы ≈ −0.48·FOV и платформа
        // сошлась бы к смещённой цели. Знак — ТОТ ЖЕ, что в AUTOTUNE: ошибка
        // motor-angle (target − actual) подаётся с инверсией в оптический
        // конвенционный вход адаптера. Обе оси идут одним и тем же путём,
        // независимо от канала/FOV; FF гасим (как в штатном stepWithError).
        const float errToAdapterYaw   = -errYaw;
        const float errToAdapterPitch = -errPitch;
        // Виртуальная скорость даёт feedforward ПОСЛЕ slew-лимитера адаптера:
        // PID отвечает только за остаточную ошибку, а не за «догон» уставки.
        //
        // ★ ЯВНЫЕ Kp/Kd AUTOTUNE для SETPOS ★
        // Раньше брались из m_autotuner.done() / result(): повторный START
        // (auto_tuner.cpp:203) или досрочный STOP (:234) обнуляли valid, и
        // SETPOS молча возвращался к конфижным 5/0 — отсюда раскачка
        // вертикали (физический pitch = Axis::y = TV.Y.Kd=0).
        // Теперь пара хранится в устойчивом кэше m_setposTuned, который
        // выставляется ТОЛЬКО успешным finalize() и отдельно сохраняется в
        // config.ini ключами Autotune.* (см. saveAutotuneResult/restoreAutotuneGains).
        // Ki/iLim/outLim, FF после slew, bumpless и nearCenter не трогаются;
        // кадровый трекинг/автотюнер по-прежнему идут с gains=nullptr.
        const TrackerAdapter::ErrorStepGains &tuned = m_setposTuned;
        // Реальные усилия, которые адаптер получил через setNewKoefs(buildMultiplexors())
        // из канала 0 (того же, что использует SETPOS). Поле tuned выше — это
        // autotune-пара (часто 0/0, valid=false), НЕ усилия контура: без этого
        // лога было видно «Kp=0/0 Kd=0/0», хотя на плате работают бортовые Kp/Kd.
        float boardKpX = 0.0f, boardKdX = 0.0f, boardOutLimX = 0.0f;
        float boardKpY = 0.0f, boardKdY = 0.0f, boardOutLimY = 0.0f;
        if (m_pSettings) {
            const auto &ax = m_pSettings->settings_store.trackerCtl.Channel[0].Axis;
            boardKpX = ax[0].Kp; boardKdX = ax[0].Kd; boardOutLimX = ax[0].OutLim;
            boardKpY = ax[1].Kp; boardKdY = ax[1].Kd; boardOutLimY = ax[1].OutLim;
        }
        // ── Двухфазные усиления ──
        // APPROACH: прежняя пара (автокалибровка или конфиг). SETTLE: Kp×0.30,
        // Kd×4, демпфирование по скорости факта ОСТАЁТСЯ включённым, полоса
        // интеграла 0.4° и все жёсткие пороги не меняются. FF уже ослаблен
        // updateSetPosPhase(); ФНЧ адаптера завершает bumpless-переход.
        TrackerAdapter::ErrorStepGains setposGains = m_setposTuned;
        const bool slowSettle = !m_holdMode && m_setPosPhase == SetPosPhase::Settle;
        if (slowSettle) {
            if (!setposGains.valid) {
                // Нет сохранённой пары AUTOTUNE → база = бортовые Kp/Kd,
                // чтобы замедление работало и без автокалибровки.
                setposGains.kpX = boardKpX;
                setposGains.kdX = boardKdX;
                setposGains.kpY = boardKpY;
                setposGains.kdY = boardKdY;
                setposGains.valid = true;
            }
            setposGains.kpX *= kSettleKpScale;
            setposGains.kpY *= kSettleKpScale;
            setposGains.kdX *= kSettleKdScale;
            setposGains.kdY *= kSettleKdScale;
            // Торможение идёт ПО ИЗМЕРЕНИЮ скорости факта: режим демпфирования
            // включается явно, полоса интеграла и пороги при этом не трогаются.
            setposGains.useVelocityDamping = true;
            // Защита от реверса внутри 0.4° — только production-контур;
            // PC-харнесс оставляет флаг false и проверяет базовый закон.
            setposGains.enableReverseGuard = true;
        }
        // ── Дрейф-биас ВНУТРИ SETPOS-команды (SETTLE и последующий Hold) ──────
        // Раньше биас добавлял только onTrackerSpeed(); в PC-харнессе sink
        // обходит хендлер, и хвост уезжал с дрейфом >0.1 °/с. Теперь тот же
        // калибровочный m_yawCorr/m_pitchCorr передаётся в адаптер и вшивается
        // в саму команду SETPOS — без второго контура и без двойной компенсации
        // (на этом такте onTrackerSpeed() биас НЕ добавляет). Знак — ровно тот,
        // что был на проводе: cmd + m_yawCorr / cmd + m_pitchCorr; гейт — тот же
        // trackerDriftBiasAllowed(), плюс разрешённый HOME_ZERO hold. APPROACH
        // остаётся на старом пути, поэтому перехода через границу фазы нет.
        if (!m_tracking && m_setPosPhase != SetPosPhase::Approach &&
            (trackerDriftBiasAllowed(m_stabilization, m_compensateGyroDrift,
                                     m_trackingLossActive) ||
             (m_platformIdSink.zeroHoldActive() && m_stabilization &&
              m_compensateGyroDrift))) {
            setposGains.driftBiasYawDegS   = m_yawCorr;
            setposGains.driftBiasPitchDegS = m_pitchCorr;
            m_setposBiasFolded = true;
        }
        // ── Поперечная коррекция В ЭТАЛОН: e_n = nᵀ(P − y_ref(t−τ)) ─────────
        // Старая аддитивная cc-поправка в ошибку удалена. Хорда ЗАФИКСИРОВАНА
        // в setPosition(): S = m_moveStart*, T = m_prof*.target(); по кванто-
        // ванным измерениям она НЕ пересчитывается. Интегратор
        //   c += −k_i·e_n·dt,  ccRefYaw = c·n_x, ccRefPitch = c·n_z
        // уходит НОВЫМИ аргументами в адаптер, который прибавляет их к эталону.
        // Старые ccYaw/ccPitch остаются 0/0. profileError, 2-DOF/integrator,
        // G(0)=2 в FF, двухфазный доезд и все фазы идентификации не тронуты.
        float ccYaw = 0.0f, ccPitch = 0.0f;   //Legacy: всегда 0/0
        float ccRefYaw = 0.0f, ccRefPitch = 0.0f, ccEn = 0.0f;
        if (!m_holdMode && m_setPosPhase != SetPosPhase::Hold &&
            !m_profYaw.done(now) && !m_profPitch.done(now)) {
            const float dx = m_profYaw.target()   - m_moveStartYaw;
            const float dz = m_profPitch.target() - m_moveStartPitch;
            if (std::fabs(dx) > kCrossMinAxisDeg && std::fabs(dz) > kCrossMinAxisDeg) {
                float tau = kCrossRefDelayDefS;
                if (m_platformModel.valid && m_platformModel.delayMeasured &&
                    std::isfinite(m_platformModel.delayMs) && m_platformModel.delayMs > 0.0)
                    tau = static_cast<float>(m_platformModel.delayMs) * 0.001f;
                tau = std::clamp(tau, 0.0f, 0.5f);
                const int64_t delayedMs = now - static_cast<int64_t>(tau * 1000.0);
                float refYaw = 0.0f, refPitch = 0.0f, rvy = 0.0f, rvz = 0.0f;
                float sAccDummy = 0.0f;
                if (m_sharedSigma) {
                    // Общий σ(t−τ): задержанная эталонная точка лежит на хорде.
                    float sPos = 0.0f, sVel = 0.0f, sAcc = 0.0f;
                    m_profSigma.sample(delayedMs, sPos, sVel, sAcc);
                    const double L = static_cast<double>(m_profSigma.target());
                    const float sigmaD = L > 0.0 ? static_cast<float>(sPos / L) : 0.0f;
                    refYaw   = static_cast<float>(m_moveStartYaw   + sigmaD * dx);
                    refPitch = static_cast<float>(m_moveStartPitch + sigmaD * dz);
                } else {
                    m_profYaw.sample(delayedMs, refYaw, rvy, sAccDummy);
                    m_profPitch.sample(delayedMs, refPitch, rvz, sAccDummy);
                }
                float nx = 0.0f, nz = 0.0f;
                if (straightPathNormalError(m_moveStartYaw, m_moveStartPitch,
                                            m_profYaw.target(), m_profPitch.target(),
                                            m_yawAngle, m_pitchAngle,
                                            refYaw, refPitch, ccEn, nx, nz)) {
                    const float dtS = std::clamp(static_cast<float>(m_controlPeriodMs) * 0.001f,
                                                 0.001f, 0.2f);
                    // Мёртвая зона ≈ кванту: дребезг измерения НЕ копится.
                    if (std::fabs(ccEn) >= kCrossQuantumDeg) {
                        const float next = m_ccLateralDeg - kCrossKiPerS * ccEn * dtS;
                        // Anti-windup: смещение эталона ограничено; на пределе
                        // интеграл дальше не растёт, но может выйти обратно.
                        m_ccLateralDeg = std::clamp(next, -kCrossLimitDeg, kCrossLimitDeg);
                    }
                    ccRefYaw   = m_ccLateralDeg * nx;
                    ccRefPitch = m_ccLateralDeg * nz;
                    if (!std::isfinite(ccRefYaw) || !std::isfinite(ccRefPitch)) {
                        m_ccLateralDeg = 0.0f;
                        ccRefYaw = ccRefPitch = 0.0f;
                    }
                } else {
                    m_ccLateralDeg = 0.0f;
                }
            } else {
                m_ccLateralDeg = 0.0f;   // одноосный ход: коррекции нет
            }
        }
        // ═══ SetPos.Use_Legacy_PID: обход НОВОГО маршрута ════════════════════
        // Новый код (эталон, 2-DOF, FF G(0)=2, Смит-предиктор, conditional
        // integration, демпфирование по скорости, кросс-поправка, двухфазный
        // доезд) остаётся на месте и включается обратно сбросом флага.
        // Здесь он просто НЕ участвует: в SETPOS уходит обычный P+I+D
        // из HEAD с конфигными TV.* усилиями, нулевым FF и нулевой поправкой.
        const bool legacyPid = m_pSettings && m_pSettings->settings_store.setPos.useLegacyPid;
        if (m_pTrackerAdapter)
            m_pTrackerAdapter->setUseLegacyPid(legacyPid);
        if (legacyPid) {
            // Простой P+I+D из HEAD, НО с тормозным доездом: сохраняем
            // двухфазные усиления (Kp×0.30, Kd×5 в SETTLE) — именно они
            // гасят вертикаль на больших ходах. Новые члены выключаем.
            vy = 0.0f; vp = 0.0f;
            ccYaw = ccPitch = ccRefYaw = ccRefPitch = 0.0f;
            setposGains.useVelocityDamping = false;
            setposGains.integralBandDeg = 0.0f;
            setposGains.enableReverseGuard = false;
            setposGains.driftBiasYawDegS = 0.0f;
            setposGains.driftBiasPitchDegS = 0.0f;
            // Вертикаль в конфиге имеет Kd=0 — обычный P+I+D на большом ходу
            // недемпфирован и «улетает». В SETTLE даём D-член от Kp (как в
            // прежнем unit-gain демпфировании), только в legacy-ветке.
            if (slowSettle) {
                const float dtS = std::clamp(static_cast<float>(m_controlPeriodMs) * 0.001f,
                                             0.001f, 0.2f);
                // D в HEAD считается как (err-prev)*Kd за такт, поэтому чтобы
                // получить физическое демпфирование Kv = Kp·Td (Td≈0.1 с),
                // коэффициент должен быть Kp·Td/dt, а не Kp·dt.
                if (!(setposGains.kdX > 0.0f))
                    setposGains.kdX = setposGains.kpX * 0.1f / dtS;
                if (!(setposGains.kdY > 0.0f))
                    setposGains.kdY = setposGains.kpY * 0.1f / dtS;
            }
            m_setposBiasFolded = false;  // дрейф — старым путём в onTrackerSpeed()
        }
        m_pTrackerAdapter->stepWithError(errToAdapterYaw, errToAdapterPitch,
                                         static_cast<float>(m_controlPeriodMs) / 1000.0f,
                                         true, vy, vp, &setposGains,
                                         ccYaw, ccPitch, ccRefYaw, ccRefPitch,
                                         m_settleFfScale);
        TRACE_PATH("[PATH] SETPOS stepWithError: errDeg=" << errToAdapterYaw << "/"
                   << errToAdapterPitch << " feedDegS=" << vy << "/" << vp
                   << " phase=" << (m_setPosPhase == SetPosPhase::Approach ? "APPROACH"
                                   : (m_setPosPhase == SetPosPhase::Settle ? "SETTLE" : "HOLD"))
                   << " remDeg=" << m_setPosRemDeg
                   << " ffScale=" << m_settleFfScale
                   << " en=" << ccEn
                   << " cc=" << ccYaw << "/" << ccPitch
                   << " ccRef=" << ccRefYaw << "/" << ccRefPitch
                   << " sigma=" << (m_sharedSigma ? 1 : 0)
                   << " period=" << m_controlPeriodMs
                   << " autotuneGains=" << (tuned.valid ? 1 : 0)
                   << " iBand=" << setposGains.integralBandDeg
                   << " Kp=" << setposGains.kpX << "/" << setposGains.kpY
                   << " Kd=" << setposGains.kdX << "/" << setposGains.kdY
                   << " boardKp=" << boardKpX << "/" << boardKpY
                   << " boardKd=" << boardKdX << "/" << boardKdY
                   << " boardOutLim=" << boardOutLimX << "/" << boardOutLimY
                   << " ch=0x" << QString::number(m_ChannelId, 16)
                   << " cmdToGsp=" << m_lastCmdYaw << "/" << m_lastCmdPitch);
    } else {
        // Реальный кадровый путь сопровождения — без изменений.
        float fovX = m_tvFieldWGrad > 0 ? m_tvFieldWGrad : 58.1f;
        float fovY = m_tvFieldHGrad > 0 ? m_tvFieldHGrad : 45.1f;
        TrackerAdapter::PldTrackerStatus st{};
        st.distX = errYaw / fovX;
        st.distY = errPitch / fovY;
        st.sizeX = 0.04f; st.sizeY = 0.04f;
        st.fov = fovX; st.fovY = fovY;
        st.curChannel = (m_ChannelId == 0x81) ? Channel::TPV : Channel::TV;
        m_pTrackerAdapter->setTrackerStatusUpdate(st);
        m_pTrackerAdapter->step();
    }

    // Один отсчёт метрик на такт — после issuance команды, чтобы command
    // соответствовал именно этому шагу. Никакой печати здесь нет: только
    // накопление, поэтому GOEN_TRACE_PATH не влияет на контур.
    if (m_autotuner.active() && m_autotuner.bothAxes()) {
        m_metricsYaw.sample(m_yawAngle, errYaw, m_metricCmdYaw);
        m_metricsPitch.sample(m_pitchAngle, errPitch, m_metricCmdPitch);
    } else if (m_autotuner.active() && met) {
        met->sample(met->axis == StepMetrics::Axis::Pitch ? m_pitchAngle : m_yawAngle,
                    met->axis == StepMetrics::Axis::Pitch ? errPitch : errYaw,
                    met->axis == StepMetrics::Axis::Pitch ? m_metricCmdPitch : m_metricCmdYaw);
    } else if (m_positionModeActive && !m_holdMode) {
        // Метрики шага SETPOS фиксируются до перехода в HOLD; в удержании
        // накапливать нечего — отчёт уже напечатан finishPositionMetrics().
        m_metricsYaw.sample(m_yawAngle, errYaw, m_metricCmdYaw);
        m_metricsPitch.sample(m_pitchAngle, errPitch, m_metricCmdPitch);
    }

    // Зеркалим command-quality из [METRIC] в автотюнер: те же m_metricCmd*,
    // один вызов на такт. Только накопление — без логирования и без изменений
    // cost/выбора/gains/таймингов. В SETPOS хук не вызывается.
    if (m_autotuner.active())
        m_autotuner.feedCommandMetrics(m_metricCmdYaw, m_metricCmdPitch);

    // Диагностика модели ГСП: один отсчёт на такт ПОСЛЕ issuance команды.
    // tMs — реальная метка этого такта (не индекс·период), cmd* — команда,
    // реально ушедшая на ГСП (m_lastCmd*), actual* — уже имеющиеся углы мотора.
    // Никаких новых чтений датчиков. При выключенной трассировке — ноль работы.
    if (tracePathEnabled()) {
        plantLogSample(now, m_lastCmdYaw, m_lastCmdPitch,
                       m_yawAngle, m_pitchAngle, errYaw, errPitch,
                       m_autotuner.active() || idActive);
    }
    if (idActive) {
        // Реальные wire-команда и углы motors status — в кольцо идентификатора.
        m_platformId.observe(now, m_lastCmdYaw, m_lastCmdPitch,
                             m_yawAngle, m_pitchAngle);
        if (tracePathEnabled()) {
            const QString marker = "[PATH] target=" +
                QString::number(shownAngle(idExc.yawDegS, m_pSettings)) + "/" +
                QString::number(shownAngle(idExc.pitchDegS, m_pSettings)) + " actual=" +
                QString::number(shownAngle(m_yawAngle, m_pSettings)) + "/" +
                QString::number(shownAngle(m_pitchAngle, m_pSettings)) + " axis=ID";
            m_platformId.noteMarker(marker.toStdString().c_str());
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
//  Автонастройка ПИД (гибрид: ступень → онлайн-уточнение)
// ═══════════════════════════════════════════════════════════════════
void GyroPlatformHandler::startAutoTune()
{
    // Config-only выключатель (Autotune.Enabled=false): автотюн не стартует
    // ни по TCP 0x3A, ни после идентификации. Сохранённая пара Autotune.*
    // при этом остаётся доступной SETPOS — как и раньше.
    if (m_pSettings && !m_pSettings->settings_store.autotuneGains.enabled) {
        qWarning() << "[AUTOTUNE] START rejected: disabled by config"
                   << "(Autotune.Enabled=false)";
        return;
    }
    // Идентификация ПРЕДШЕСТВУЕТ автотюну: пока она активна, запуск запрещён.
    if (m_platformId.isRunning()) {
        qWarning() << "[AUTOTUNE] START rejected: platform identification is active"
                   << "progress=" << m_platformId.progress() << "%";
        return;
    }
    // Автотюн НЕ стартует, пока модель не загружена / не сертифицирована.
    // Идентификация обязана предшествовать (PlatformModel.Valid=true).
    if (!m_platformModelLoaded || !m_platformModel.valid) {
        qWarning() << "[AUTOTUNE] START rejected: platform model not certified"
                   << "(loaded=" << m_platformModelLoaded
                   << " PlatformModel.Valid=" << m_platformModel.valid << ")";
        return;
    }
    AutotuneConfig cfg;
    // Доступ автотюнера к измеренной модели: не требует всех полей. Невалидные
    // поля остаются fitted-значениями и явно помечаются в логе.
    {
        const PlatformModelCfg &pm = m_platformModel;
        qInfo() << "[AUTOTUNE] platform model (config-only):"
                << "delayMs=" << pm.delayMs << (pm.delayMeasured ? "measured" : "fitted")
                << "tauMs=" << pm.tauMs << (pm.tauMeasured ? "measured" : "fitted")
                << "resHz=" << pm.resHz << (pm.resMeasured ? "measured" : "fitted")
                << "zeta=" << pm.zeta << (pm.zetaMeasured ? "measured" : "fitted")
                << "biasYaw=" << pm.biasYaw << (pm.biasYawMeasured ? "measured" : "fitted")
                << "biasPitch=" << pm.biasPitch << (pm.biasPitchMeasured ? "measured" : "fitted")
                << "quantDeg=" << pm.quantDeg << (pm.quantMeasured ? "measured" : "fitted")
                << "vmax=" << pm.vmaxDegS << (pm.vmaxMeasured ? "measured" : "fitted")
                << "valid=" << pm.valid;
    }
    if (m_pSettings) {
        const auto &tc = m_pSettings->settings_store.trackerCtl;
        cfg.startKpYaw = tc.Channel[0].Axis[0].Kp;
        cfg.startKdYaw = tc.Channel[0].Axis[0].Kd;
        cfg.startKpPitch = tc.Channel[0].Axis[1].Kp;
        cfg.startKdPitch = tc.Channel[0].Axis[1].Kd;
        // Кандидаты оцениваются в том же контуре, что затем работает в SETPOS.
        cfg.useVelocityDamping = m_pSettings->settings_store.autotuneGains.useVelocityDamping;
        // Период такта AUTOTUNE из конфига (ключ TrackerControl.Autotune_Period_MS,
        // default 20 мс). Применяется до старта таймера ниже; сеттер сам клампит 5..100.
        setAutotunePeriodMs(tc.autotunePeriodMs);
    }
    // Диагональный сценарий (обе оси одновременно): и config.ini (читается
    // при старте), и флаг 0x37, применённый через 0x38, должны работать.
    cfg.diagonalTests = m_autotuneDiagonal ||
                        (m_pSettings && m_pSettings->settings_store.trackerCtl.diagonalAutotune);
    // НЕ выключаем FF! В event-driven режиме stepWithPrediction при
    // !fresh и выключенном FF просто return — команда залипает и платформа
    // уезжает в упоры. Оставляем флаги демона как есть: экстраполяция
    // обновляет команду каждый такт.
    initTrackerAdapter();
    if (m_pTrackerAdapter)
        m_pTrackerAdapter->startTracking();
    // ★ Обязательно снимаем оптический трекер на время сценариев ★
    // Раньше m_tracking оставался true: в контуре оставались его таймер,
    // m_lockCompensateGyroDrift и путь кадра → поэтому замеры автотюнера
    // были некорректны (проверять нужно было при выключенном трекере).
    m_trackingBeforeAutotune = m_tracking;
    if (m_tracking)
        setActiveLockTracking(false, false);   // остановит адаптер и даст ноль скорости
    // Заморозить откалиброванный bias дрейфа на время сценариев, чтобы
    // updateSpeed() не перезаписал его посреди шага.
    m_lockCompensateGyroDrift = true;

    // Останавливаем штатный таймер адаптера: во время сценариев шагаем
    // только из controlStep(), иначе два шага за такт и залипшая команда.
    if (m_pTimerAdapter)
        m_pTimerAdapter->stop();
    // Гасим возможный SETPOS/HOLDPOS-режим, иначе его ветка перехватит таймер.
    m_positionModeActive = false;
    m_holdMode           = false;
    // Метрики: новый сценарий — первый шаг инициализируется в controlStep()
    // по флагу gainsChanged(), здесь просто сбрасываем накопленное.
    m_metricsYaw.clear();
    m_metricsPitch.clear();
    m_metricActive = nullptr;
    m_autotuneStepGains = TrackerAdapter::ErrorStepGains{};
    plantLogReset();   // новый сценарий — чистое кольцо ID-лога (только при трассировке)
    // Центр берём из тех же осей, откуда автотюнер будет читать фидбек (см. controlStep).
    m_autotuner.start(cfg, m_pitchAngle, m_yawAngle);
    if (m_pControlTimer)
        m_pControlTimer->start(m_autotunePeriodMs);   // по умолчанию 20 мс (как было)
    qInfo() << "[AUTOTUNE] started: center yaw"
            << shownAngle(m_yawAngle, m_pSettings)
            << "pitch" << shownAngle(m_pitchAngle, m_pSettings)
            << "step" << cfg.stepDeg
            << "Kp/Kd yaw" << cfg.startKpYaw << cfg.startKdYaw
            << "pitch" << cfg.startKpPitch << cfg.startKdPitch
            << "tracking was" << (m_trackingBeforeAutotune ? "ON" : "OFF")
            << "now" << (m_tracking ? "ON" : "OFF")
            << (m_autotuneDiagonal ? " diagonal=ON" : " diagonal=OFF")
            << QString("period=%1ms").arg(m_autotunePeriodMs);
    publishActivity();
}

void GyroPlatformHandler::stopAutoTune()
{
    // STOP автотюна не должен рвать идентификацию и её общий таймер.
    if (m_platformId.isRunning()) {
        qWarning() << "[AUTOTUNE] STOP ignored: platform identification is active";
        return;
    }
    // Диагностика: досрочный STOP тоже считается концом сценария — фиксируем
    // метрики незавершённого шага, чтобы числа не пропали из трассировки.
    if (m_autotuner.active() && m_metricActive && m_metricActive->samples > 0) {
        TRACE_PATH(formatStepMetrics(*m_metricActive));
        TRACE_PATH("[METRIC] scenario=AUTOTUNE done=0 (stopped)");
    }
    m_metricActive = nullptr;
    m_metricsYaw.clear();
    m_metricsPitch.clear();
    m_autotuneStepGains = TrackerAdapter::ErrorStepGains{};

    m_autotuner.stop();
    if (m_pControlTimer)
        m_pControlTimer->stop();
    applyTrackerControlFlags();   // вернуть Use_Velocity_FF для реального трекера
    if (m_pHost) m_pHost->setControlSpeed(0.0f, 0.0f);
    if (m_pTrackerAdapter)
        m_pTrackerAdapter->setTrackerStatusUpdate(TrackerAdapter::PldTrackerStatus{});
    if (m_pTimerAdapter && m_tracking)
        m_pTimerAdapter->start(m_adapterStepMs);
    // STOP снимает команду сценария явным нулём и НЕ включает hold-контур:
    // тот оставил бы m_positionModeActive=true после m_pControlTimer->stop().
    m_positionModeActive = false;
    m_holdMode           = false;
    holdOnTargetLoss();
    // Вернуть трекер ровно в то состояние, которое было до START.
    if (m_trackingBeforeAutotune && !m_tracking)
        setActiveLockTracking(true, true);
    m_trackingBeforeAutotune = false;
    // Диагностика модели: ручной STOP тоже выгружает накопленные отсчёты.
    plantLogDumpAndSummarize("stopped");
    plantLogReset();
    publishActivity();
    qInfo() << "[AUTOTUNE] stopped";
}

// ═══════════════════════════════════════════════════════════════════
//  1.1 SET POS / 1.2 HOLD POS
// ═══════════════════════════════════════════════════════════════════
void GyroPlatformHandler::setPosition(float yawDeg, float pitchDeg, float jerkScale)
{
    // 1.2: подставить РЕАЛЬНЫЕ преобразования координат и запрещённые зоны
    // из конфига (SettingsManager), а не дефолтный identity-объект.
    if (m_pSettings) {
        const int ch = (m_ChannelId == 0x81) ? 1 : 0;
        const auto &tc = m_pSettings->settings_store.trackerCtl.Channel[ch];
        // axis=0 — X/курс (без остановов, дефолт ±359);
        // axis=1 — Z/тангаж (с остановами, дефолт ±90).
        m_posYaw.setTransform(SettingsManager::axisTransformFromCfg(tc.Transform[0], 0));
        m_posPitch.setTransform(SettingsManager::axisTransformFromCfg(tc.Transform[1], 1));
    }

    // Взаимоисключение контуров: автонастройка и рамка не должны шагать
    // адаптером параллельно с виртуальным контуром SETPOS.
    if (m_autotuner.active())
        stopAutoTune();
    if (m_tracking)
        setActiveLockTracking(true, false);   // корректный стоп: таймер + ноль
    // Блокируем фоновый TRACK_EN только ПОСЛЕ явного останова трекера:
    // иначе вызов выше сбросил бы флаг. Снимется по явному TRACK_EN=0.
    m_trackInhibitedByPos = true;

    // ── Раздельные ручки профиля (ТЗ 1.1: «крутой фронт → заваливание») ──
    // Три НЕЗАВИСИМЫХ предела берутся из config-ключей SetPos.* (defaults =
    // MotionProfileConfig). 3-й float команды 0x3C (jerkScale) масштабирует
    // ТОЛЬКО maxJerk — крутизну фронта. Раньше accelScale умножал И maxAccel,
    // И maxJerk, т.е. был глобальным масштабом ВРЕМЕНИ; теперь растягиваются
    // только джерк-разы, а пределы скорости/ускорения остаются прежними.
    MotionProfileConfig cfg;
    if (m_pSettings) {
        const SettingsManager::SetPosCfg &sp = m_pSettings->settings_store.setPos;
        cfg.maxSpeed = sp.maxSpeed;
        cfg.maxAccel = sp.maxAccel;
        cfg.maxJerk  = sp.maxJerk;
    }
    // Обратная совместимость: неположительный масштаб → 1.0 (фронт не трогаем).
    const float k = jerkScale > 0.0f ? jerkScale : 1.0f;
    cfg.maxJerk *= k;

    // Кламп КОНЕЧНОЙ цели выполняется ЯВНО один раз на приёме команды,
    // а не молча в каждом такте контура. Раньше цель 168.7° (вне ±90°)
    // клампилась в error() на КАЖДОМ такте, давая ложную ошибку −78.7°,
    // и SETPOS уходил в HoldPos, не сдвинув платформу.
    // X (курс, без остановов) по умолчанию ±359 — все валидные 0x3C
    // значения проходят без клампа; Z (тангаж) сохраняет остановы ±90.
    m_setPosCmdYaw = yawDeg;
    m_setPosCmdPitch = pitchDeg;
    bool clampedYaw = false, clampedPitch = false;
    const float targetYawPid = m_posYaw.clampTarget(yawDeg, clampedYaw);
    const float targetPitchPid = m_posPitch.clampTarget(pitchDeg, clampedPitch);
    if (clampedYaw || clampedPitch) {
        // Печать нормализована в unsigned-режиме; сам кламп и pid-цель остаются
        // знаковыми — это разности/путь, а не пользовательский угол.
        qInfo() << "[SETPOS] target clamped to axis limits"
                << "yaw" << shownAngle(yawDeg, m_pSettings) << "->"
                << shownAngle(targetYawPid, m_pSettings)
                << "pitch" << shownAngle(pitchDeg, m_pSettings) << "->"
                << shownAngle(targetPitchPid, m_pSettings)
                << "(X no stops ±359; Z stops ±90)";
    }

    // ХОРДА ФИКСИРУЕТСЯ ЗДЕСЬ, один раз на приём команды: S = фактические
    // углы в момент SETPOS. Дальше она НЕ пересчитывается по квантованным
    // измерениям STATUS — иначе поперечная коррекция гналась бы за шумом.
    m_moveStartYaw   = m_yawAngle;
    m_moveStartPitch = m_pitchAngle;
    m_ccLateralDeg   = 0.0f;   // новый ход — новый интегратор

    // ОДНА метка времени на ОБЕ оси: иначе профили получают разный t0.
    // Профиль планируется до ЗАКОННОЙ (already clamped) цели в системе PID.
    const int64_t now = QDateTime::currentMSecsSinceEpoch();
    m_profYaw.plan(m_yawAngle, targetYawPid, cfg, now);
    m_profPitch.plan(m_pitchAngle, targetPitchPid, cfg, now);
    // ═══ Двухосный ход: ОДИН скалярный профиль σ(t) ═════════════════════
    // e⊥ = D·sinθ·cosθ·(T₂−T₁)σ предполагает общий σ для обеих осей.
    // stretchTo() давал разные ДОЛИ фаз у X и Z → отдельный 1.1–1.7° изгиб, который
    // общий H не убирает. Планируем σ по максимальной проекции амплитуды —
    // длине хорды |D| — и строим уставки как S + σ·D_i, FF = D_i·σ'.
    // Одноосные ходы и HoldPos остаются на прежних двух профилях.
    const float chordDx = targetYawPid   - m_moveStartYaw;
    const float chordDz = targetPitchPid - m_moveStartPitch;
    m_sharedSigma = (std::fabs(chordDx) > kCrossMinAxisDeg &&
                     std::fabs(chordDz) > kCrossMinAxisDeg);
    if (m_sharedSigma) {
        const float chordLen = std::sqrt(chordDx * chordDx + chordDz * chordDz);
        m_profSigma.plan(0.0f, chordLen, cfg, now);
    }
    // ОДНА длительность на обе оси: короткая ось не замирает, фазы идут
    // синхронно, пределы при растяжении только снижаются. При general σ
    // растягиваем и его — доли фаз остаются общими для X и Z.
    double commonMs = m_sharedSigma
        ? m_profSigma.durationMs()
        : std::max(m_profYaw.durationMs(), m_profPitch.durationMs());
    commonMs = std::max({commonMs, m_profYaw.durationMs(), m_profPitch.durationMs()});
    if (m_sharedSigma) m_profSigma.stretchTo(commonMs);
    m_profYaw.stretchTo(commonMs);
    m_profPitch.stretchTo(commonMs);
    // Диагностика: старт нового профиля = начало нового «шага» метрик.
    // Метрики по обеим осям считаются одновременно; цель — конечная уставка.
    m_metricsYaw.reset(StepMetrics::Axis::Yaw, targetYawPid, m_yawAngle);
    m_metricsPitch.reset(StepMetrics::Axis::Pitch, targetPitchPid, m_pitchAngle);
    m_metricActive = &m_metricsYaw;
    m_holdMode = false;
    // Новый ход всегда начинается с APPROACH; FF полный, остаток сброшен.
    m_setPosPhase = SetPosPhase::Approach;
    m_settleFfScale = 1.0f;
    m_setPosRemDeg = 0.0f;
    m_settleSinceMs = now;
    m_positionModeActive = m_sharedSigma
        ? m_profSigma.valid() : (m_profYaw.valid() || m_profPitch.valid());
    m_speedHold.stamp(now);   // SETPOS — активное движение, keep-alive молчит
    publishActivity();

    // Период независимого такта — из Step_MS, по умолчанию 20, ограничение [5,200].
    m_controlPeriodMs = resolveControlPeriodMs();
    initTrackerAdapter();
    if (m_pTrackerAdapter) {
        m_pTrackerAdapter->startTracking();   // stepWithError требует tracking=true
        // Общий эталон H / 2-DOF включаем ТОЛЬКО на двухосном ходе: именно
        // туда уходит ccRef, и только там он попадает в уставку, а не в ошибку.
        // Одноосные ходы/HoldPos остаются байт-в-байт прежним контуром.
        m_pTrackerAdapter->setUseReferenceModel(m_sharedSigma);
    }
    // Во время SETPOS адаптер шагает ТОЛЬКО из controlStep(). Периодический
    // таймер рамки остановлен, иначе получаем два шага за такт.
    if (m_pTimerAdapter)
        m_pTimerAdapter->stop();
    if (m_pControlTimer && m_positionModeActive) {
        m_pControlTimer->start(m_controlPeriodMs);
        qInfo() << "[SETPOS] control timer started"
                << QString("period=%1ms").arg(m_controlPeriodMs);
    }
    // cmd_parser отдаёт знаковую цель (−170° и т.п.); в unsigned-логе показываем
    // тот же угол как 190°. Математика профиля/ошибки НЕ меняется.
    qInfo() << "[SETPOS] yaw" << shownAngle(m_yawAngle, m_pSettings) << "->"
            << shownAngle(yawDeg, m_pSettings)
            << "pitch" << shownAngle(m_pitchAngle, m_pSettings) << "->"
            << shownAngle(pitchDeg, m_pSettings)
            << QString("jerkScale=%1").arg(k)
            << QString("jerk=%1").arg(cfg.maxJerk)
            << QString("acc=%1").arg(cfg.maxAccel)
            << QString("vmax=%1").arg(cfg.maxSpeed)
            << QString("period=%1ms").arg(m_controlPeriodMs)
            << QString("ch=0x%1").arg(m_ChannelId, 0, 16);
}

void GyroPlatformHandler::finishSetPosition()
{
    // Общий эталон H / 2-DOF выключается в конце хода: HoldPos должен идти
    // прежним контуром без H/задержки и без ccRef.
    if (m_pTrackerAdapter)
        m_pTrackerAdapter->setUseReferenceModel(false);
    // Профили уже завершены: sample() возвращает КОНЕЧНУЮ цель и нулевую
    // виртуальную скорость. Оставляем m_setPosCmd* = легальная цель 0x3C —
    // контур продолжает доводить факт до неё. Перепланирование в текущий
    // угол (как в holdPosition()) здесь было бы откатом цели: при ошибке
    // 0.5…0.9° на конце профиля платформа остановилась бы, не дойдя.
    m_holdMode = true;
    m_setPosPhase = SetPosPhase::Hold;   // SETTLE завершён, дальше обычный hold
    m_settleFfScale = 1.0f;
    m_ccLateralDeg = 0.0f;           // конец хода: интеграл поправки сброшен
    m_sharedSigma = false;           // держим прежними двумя профилями (цель)
    m_positionModeActive = true;     // тот же замкнутый контур, тот же таймер
    m_speedHold.stamp(QDateTime::currentMSecsSinceEpoch());
    publishActivity();
    m_controlPeriodMs = resolveControlPeriodMs();
    if (m_pControlTimer)
        m_pControlTimer->start(m_controlPeriodMs);
    qInfo() << "[HOLDPOS] SETPOS completed, holding commanded target"
            << "yaw" << m_setPosCmdYaw << "pitch" << m_setPosCmdPitch
            << QString("period=%1ms").arg(m_controlPeriodMs)
            << "mode=CLOSED";
}

void GyroPlatformHandler::holdPosition()
{
    // HOLDPOS: общий эталон H / ccRef выключены — прежний замкнутый контур.
    if (m_pTrackerAdapter)
        m_pTrackerAdapter->setUseReferenceModel(false);
    // HOLDPOS приходит только по явной команде 0x3D: снимаем конфликтующие
    // контуры, затем фиксируем цель на текущих углах.
    if (m_autotuner.active())
        stopAutoTune();
    if (m_tracking)
        setActiveLockTracking(true, false);

    const int64_t now = QDateTime::currentMSecsSinceEpoch();  // одна метка на две оси
    // HOLDPOS: конечная цель = текущий угол; profileError() клампит только
    // её (для диагностики), а виртуальную точку оставляет как есть.
    m_setPosCmdYaw = m_yawAngle;
    m_setPosCmdPitch = m_pitchAngle;
    m_profYaw.plan(m_yawAngle, m_yawAngle, MotionProfileConfig{}, now);
    m_profPitch.plan(m_pitchAngle, m_pitchAngle, MotionProfileConfig{}, now);
    // Команда удержания подаётся сразу — сброс защёлкнутой скорости в приводе.
    // Дальше цель держит замкнутый контур 1.2 → stepWithError, чтобы компенсировать
    // дрейф и расхождение профиля с фактом.
    holdOnTargetLoss();
    m_holdMode = true;
    m_setPosPhase = SetPosPhase::Hold;
    m_settleFfScale = 1.0f;
    m_ccLateralDeg = 0.0f;   // HoldPos: поперечная коррекция выключена
    m_sharedSigma = false;   // одноосный вырожденный профиль — как и раньше
    m_positionModeActive = true;
    m_speedHold.stamp(now);
    publishActivity();
    m_controlPeriodMs = resolveControlPeriodMs();
    initTrackerAdapter();
    if (m_pTrackerAdapter)
        m_pTrackerAdapter->startTracking();
    // Как и после AUTOTUNE: таймер адаптера возвращаем в штатное состояние.
    // Повторного шага не будет — adapterStep() гейтится m_positionModeActive,
    // а трекинг во время SETPOS/HOLD снят.
    if (m_pTimerAdapter)
        m_pTimerAdapter->start(m_adapterStepMs);
    if (m_pControlTimer)
        m_pControlTimer->start(m_controlPeriodMs);
    qInfo() << "[HOLDPOS] yaw" << shownAngle(m_yawAngle, m_pSettings)
            << "pitch" << shownAngle(m_pitchAngle, m_pSettings)
            << QString("period=%1ms").arg(m_controlPeriodMs)
            << QString("ch=0x%1").arg(m_ChannelId, 0, 16)
            << "mode=CLOSED";
}

// Срыв захвата: ГСП не должна продолжать движение с прежней скоростью.
// Сначала РЕАЛЬНЫЙ ноль (сбрасывает защёлку/трапецию в приводе), затем —
// только свежая компенсация дрейфа, и то не всегда: эталон держится только
// в стабилизации и только если компенсация явно разрешена.
void GyroPlatformHandler::holdOnTargetLoss()
{
    // Снимаем «тренинговую» компенсацию: она подмешивалась к скорости
    // сопровождения и не должна пережить срыв захвата.
    // При срыве захвата ГСП обязана получить ЧЕСТНЫЙ НОЛЬ и продолжать
    // получать его каждый такт: никакой дрейф-биас не должен перезаписать
    // нулевую команду и заставить платформу ехать дальше.
    m_lockCompensateGyroDrift = true;
    m_trackingLossActive = true;
    // НЕ блокируем повторный TRACK_EN здесь: это сломало бы легитимный
    // перезахват. Чистое состояние трекера обеспечивается bumpless-reset
    // в setActiveLockTracking(true, true), а не запретом включения.
    if (!m_pHost)
        return;
    // Каждый кадр потери посылаем НОВУЮ команду. Один ноль «на всякий случай»
    // не сбрасывает защёлку ГСП — он должен прийти в первом же кадре потери.
    TRACE_PATH("[PATH] holdOnTargetLoss -> host.setControlSpeed yaw=0 pitch=0 (real zero)");
    m_pHost->setControlSpeed(0.0f, 0.0f);
    // Раньше здесь сразу после нуля посылался дрейф-биас, перезаписывая
    // нулевую команду — платформа продолжала ехать после срыва захвата.
    // Пока трекинг не включён явно, держим только ноль.
}

// Применить параметры автомата сопровождения, полученные по TCP-команде.
void GyroPlatformHandler::applyAutotrackParams()
{
    if (m_pSettings == nullptr)
        return;
    const auto &tc = m_pSettings->settings_store.trackerCtl;
    setTrackerControlFlags(tc.useDtPid, tc.useVelocityFF, tc.useTwoDof, tc.eventDrivenStep);
    // Диагональные сценарии AUTOTUNE_START приходят через флаг 0x37 → 0x38.
    setAutotuneDiagonal(tc.diagonalAutotune);

    // Адаптер читает коэффициенты и slew только при создании — пересоздаём.
    if (m_pTrackerAdapter) {
        stopTrackerAdapter();
        delete m_pTrackerAdapter;
        m_pTrackerAdapter = nullptr;
    }
    initTrackerAdapter();
    if (m_tracking && m_pTrackerAdapter)
        m_pTrackerAdapter->startTracking();

    if (m_pHost) {
        m_pHost->setTimeBetweenStatusRequests(
            static_cast<uint32_t>(m_pSettings->settings_store.m_gyroPlatform_statusPollMs));
        m_pHost->setTimeoutWaitingResponse(
            static_cast<uint32_t>(m_pSettings->settings_store.m_gyroPlatform_responseTimeoutMs));
    }
    qInfo() << "[AUTOTRACK] applied to control loop";
}

void GyroPlatformHandler::externalSpeedToGsp(float z, float x,
                                             float &yaw, float &pitch)
{
    // ★ Выбор FOV по активному каналу ★
    float fieldWGrad = 58.1f;
    float fieldHGrad = 45.1f;
    {
        QMutexLocker lock(&m_tvFieldMutex);
        switch (m_ChannelId) {
        case 0x80:  // TV
            fieldWGrad = m_tvFieldWGrad;
            fieldHGrad = m_tvFieldHGrad;
            break;
        case 0x81:  // IR
            fieldWGrad = m_irFieldWGrad;
            fieldHGrad = m_irFieldHGrad;
            break;
        default:
            fieldWGrad = m_tvFieldWGrad;
            fieldHGrad = m_tvFieldHGrad;
            break;
        }
        // Fallback: если телеметрия FOV не пришла (нет J200/камеры),
        // дефолт уже в полях — но страховка от нуля/мусора.
        if (fieldWGrad <= 0.0f || fieldHGrad <= 0.0f) {
            if (m_ChannelId == 0x81) {
                fieldWGrad = 26.99f; fieldHGrad = 21.73f;   // ИК (TPV)
            } else {
                fieldWGrad = 58.1f;  fieldHGrad = 45.1f;    // TV
            }
        }
    }

    // Дрейф подмешивается ВНУТРЬ команды движения — отдельный keep-alive
    // дрейфа во время движения подавлен (m_lockCompensateGyroDrift).
    const bool withDrift = trackerDriftBiasAllowed(m_stabilization,
                                                   m_compensateGyroDrift,
                                                   m_trackingLossActive);
    yaw   = -x * fieldWGrad + (withDrift ? m_yawCorr   : 0.0f);
    pitch =  z * fieldHGrad + (withDrift ? m_pitchCorr : 0.0f);
}

void GyroPlatformHandler::setControlSpeed(const float z, const float x)
{
    if (m_platformId.isRunning()) {
        // Раньше команда молча терялась, пока идентификация висела в BUSY.
        // Внешнее управление имеет приоритет: завершаем цикл явно и
        // и продолжаем исполнять саму команду ниже (без возврата).
        qWarning() << "[PLATFORM_ID] external SET_SPEED aborts identification"
                      "(reason=external_command)";
        abortPlatformIdForExternalCommand();
    }

    // ── Guard keep-alive ────────────────────────────────────────────────
    // Сюда приходят ТОЛЬКО внешние 0x24/0xA7 (сигнал CMD_Parser), не internal
    // команды адаптера. Метка ставится на ненулевую команду движения: нуль —
    // это останов, после него дрейф должен вернуться на следующем такте.
    if (std::fabs(z) > 0.01f || std::fabs(x) > 0.01f)
        m_speedHold.stamp(QDateTime::currentMSecsSinceEpoch());
    // Запоминаем команду для повтора: ГСП держит скорость ограниченное время,
    // поэтому keep-alive обязан ретранслировать её каждые 200 мс.
    // Нуль (останов) снимает повтор и возвращает дрейф-контур.
    m_extSpeedReplay.accept(z, x);
    publishActivity();

    // Диагностика: приходят ли реальные команды скорости от контура сопровождения
    // (даже если платформа не подключена и команда будет отброшена).
    if (m_traceSpeedCmd) {
        const bool zero = (z > -0.01f && z < 0.01f && x > -0.01f && x < 0.01f);
        if (!zero || m_traceZeroSpeedCmd) {
            qInfo().noquote() << QString("[PLATFORM] setControlSpeed z=%1 x=%2 ch=0x%3 host=%4 stab=%5 tracking=%6")
                .arg(z, 0, 'f', 4).arg(x, 0, 'f', 4)
                .arg(m_ChannelId, 0, 16)
                .arg(m_pHost ? "OK" : "NULL")
                .arg(m_stabilization ? "ON" : "OFF")
                .arg(m_tracking ? "ON" : "OFF");
        }
    }

    if (m_pHost == nullptr)
        return;

    if (m_stabilization)
    {
        // FOV + дрейф ВНУТРИ команды — один и тот же путь для первой посылки
        // и для последующих keep-alive повторов (externalSpeedToGsp).
        float yaw = 0.0f, pitch = 0.0f;
        externalSpeedToGsp(z, x, yaw, pitch);
        const bool isZero = (z > -0.01f && z < 0.01f && x > -0.01f && x < 0.01f);
        // Во время движения отдельный контур дрейфа ПОДАВЛЕН; дрейф уже
        // учтён внутри yaw/pitch. Нуль (останов) возвращает дрейф-контур.
        m_lockCompensateGyroDrift = !isZero;
        m_pHost->setControlSpeed(yaw, pitch);
    }
    else
    {
        if (x != 0.0f || z != 0.0f)
        {
            m_yawAngle   -= x;
            m_pitchAngle += z;
            m_pHost->setControlPosition(m_yawAngle, m_pitchAngle);
        }
    }
}





void GyroPlatformHandler::setControlPositionRel( const float z, const float x)
{
    if( m_pHost == nullptr)
        return;

    // SET_RELATIVE_ANGLE: печатаем угол в формате Angle_Mode; прибавление к
    // m_yawAngle/m_pitchAngle и команда 0x02 остаются знаковыми (кратчайший путь).
    qDebug() << Q_FUNC_INFO << shownAngle(z, m_pSettings) << shownAngle(x, m_pSettings);
    // Прямо проверено на плате: CONTROL_TRACKING (0x04) ГСП не исполняет —
    // после кадра угол не меняется; CONTROL_POSITION (0x02) исполняется.
    // Поэтому относительный разворот считаем как новую абсолютную уставку
    // от текущего угла и шлём через рабочий путь 0x02 (тот же, что zero/pohod).
    // В конвенции обработчика z = ось Z (тангаж), x = ось X (рыскание):
    // m_yawAngle — ось X, m_pitchAngle — ось Z. Как в setControlSpeed():
    // m_pitchAngle += z; m_yawAngle += x.
    // Стандарт, принятый пользователем: m_yawAngle += z; m_pitchAngle += x.
    m_yawAngle   += z;
    m_pitchAngle += x;
    m_pHost->setControlPosition( m_yawAngle, m_pitchAngle);
}


void GyroPlatformHandler::setControlPositionAbs( const float z, const float x)
{
    if( m_pHost == nullptr)
        return;

    // SET_ABSOLUTE_ANGLE: те же значения уходят на ГСП без изменений —
    // нормализуется только лог, иначе сломается команда/управление.
    qDebug() << Q_FUNC_INFO << shownAngle(z, m_pSettings) << shownAngle(x, m_pSettings);
    m_pHost->setControlPosition( z, x);
}


void GyroPlatformHandler::turnOffMotors()
{
    qInfo() << "[GSP] TURN OFF MOTORS: applying Off (electric arret)";
    m_pTimerForUpdateSpeed->stop();
    stopTrackerAdapter();
    // Возврат к поведению HEAD: прямая команда setMode без requestMode/дедупа.
    m_pHost->setMode( Goen220GyroPlatformHost::Off);
}
void GyroPlatformHandler::setActiveLockTracking(bool active, bool tracking)
{
    // arbiter: пока активен SETPOS/HOLDPOS, кадровый трекер НЕ может
    // перехватить управление. Иначе трекер и position-контур по очереди
    // снимают друг друга, оба выдают команды в один адаптер, и ось не может
    // встать на точку (особенно при частых TRACKING_EN от клиента).
    // Запрещаем перехват только во время активного хода. После завершения
    // SETPOS m_positionModeActive остаётся true в режиме HOLD — если запрет
    // действовать и там, трекер никогда больше не включится и «ничего не
    // тречит». По явной новой команде TRACKING_EN трекер вернётся.
    if (tracking) {
        // SETPOS блокирует фоновый TRACK_EN и в HOLD — пока клиент не пришлёт
        // явное выключение (TRACK_EN=0). Это снимает залипшее состояние и
        // не даёт трекеру вести платформу прочь от уставки удержания.
        if (m_trackInhibitedByPos ||
            (m_positionModeActive && !m_holdMode)) {
            qWarning() << "[PLATFORM] TRACK_EN ignored: SETPOS/HOLD active";
            return;
        }
    // Блокировку снимает ТОЛЬКО явная команда TRACKING_DIS (см.
    // releaseTrackingInhibit): потерю захвата в трекере нельзя считать
    // разрешением, иначе следующий кадр снова перехватит HOLD.
    }
    /*qInfo().noquote() << QString("[PLATFORM] setActiveLockTracking active=%1 tracking=%2 (was tracking=%3) host=%4")
        .arg(active ? "ON" : "OFF").arg(tracking ? "ON" : "OFF")
        .arg(m_tracking ? "ON" : "OFF")
        .arg(m_pHost ? "OK" : "NULL");
*/
    if (m_tracking != tracking) {
        m_tracking = tracking;
        publishActivity();

        if (tracking == false) {
            // Флаг срыва выставляется ДО останова адаптера: иначе его zero
            // пройдёт через onTrackerSpeed() и получит дрейф-биас.
            m_trackingLossActive = true;
            // stopTracking() теперь шлёт честный ноль через onTrackerLoss().
            stopTrackerAdapter();

            holdOnTargetLoss();

        } else {
            m_trackingLossActive = false;
            // Возврат к рамке снимает SETPOS/HOLDPOS: иначе два контура
            // шагали бы одним адаптером в одном такте.
            m_positionModeActive = false;
            m_holdMode           = false;
            if (m_pControlTimer)
                m_pControlTimer->stop();
            // Трекинг начался — блокируем updateSpeed()
            m_lockCompensateGyroDrift = true;
            m_lostFrames = 0;

            // Новый контур: адаптер + таймер step() (старый Pid-контур при этом
            // отключён ранним return в updateTrackerObject)
            initTrackerAdapter();
            if (m_useAdapter && m_pTrackerAdapter) {
                // Bumpless-передача от SETPOS/HOLD к кадровому трекеру:
                // сбросить скрытое состояние и выбросить кадр, снятый во
                // время позиционного хода, иначе он даст толчок из покоя.
                m_pTrackerAdapter->resetControlState();
                m_pTrackerAdapter->clearStaleFrame();
                m_trackerBlankUntilMs =
                    QDateTime::currentMSecsSinceEpoch() + 2 * m_adapterStepMs;
                m_pTrackerAdapter->startTracking();
                // Во время автонастройки шагает только controlStep(); watchdog
                // adapterStep() здесь НЕ запускаем, иначе два шага за такт по
                // stale-рамке уводят платформу в упоры.
                if (!m_autotuner.active())
                    m_pTimerAdapter->start(m_adapterStepMs);
            }
        }
    }
}
void GyroPlatformHandler::updateTrackerObject(uint32_t cx_out, uint32_t cy_out,
                                              uint32_t w_out, uint32_t h_out)
{
    if (m_traceSpeedCmd && (cx_out || cy_out)) {
        qInfo().noquote() << QString("[PLATFORM] updateTrackerObject cx=%1 cy=%2 w=%3 h=%4 tracking=%5 useAdapter=%6")
            .arg(cx_out).arg(cy_out).arg(w_out).arg(h_out)
            .arg(m_tracking ? "ON" : "OFF")
            .arg(m_useAdapter ? "ON" : "OFF");
    }
    if (m_tracking == false && !m_positionModeActive && !m_autotuner.active())
        return;
    // Bumpless: первые 1–2 кадра после включения трекера сняты ещё до
    // передачи управления — не даём им сформировать команду.
    if (m_tracking && QDateTime::currentMSecsSinceEpoch() < m_trackerBlankUntilMs)
        return;

    // Потеря объекта — держим компенсацию
    // При активном SETPOS/автонастройке рамка не нужна — работаем по
    // виртуальной уставке, поэтому не уходим по ветке «потери цели».
    if (cx_out == 0 && cy_out == 0 && !m_positionModeActive && !m_autotuner.active()) {
        // Debounce: lockedOn часто мигает на 1 опрос (10 мс). Раньше это
        // приводило к stopTracking() → сброс PID/фильтров/slew и нулевой
        // команде, что выглядело как секундная задержка старта. Теперь
        // останавливаем контур только после 3 подряд потерянных кадров.
        // Адаптер сбрасываем один раз (после 3 кадров), чтобы не дёргать
        // PID/фильтры на каждом мигании. НО команду удержания шлём КАЖДЫЙ
        // кадр потери — иначе ГСП продолжает выполнять последнюю скорость.
        // Нуль уходит В ПЕРВОМ кадре потери, ещё до остановки адаптера:
        // onTrackingLossFrame() не портит ПИД (debounce 3 кадров жив),
        // но запрещает экстраполяцию старой скоростью.
        m_trackingLossActive = true;
        if (m_useAdapter && m_pTrackerAdapter) {
            if (m_lostFrames == 1)
                m_pTrackerAdapter->onTrackingLossFrame();
            else if (m_lostFrames >= 3)
                m_pTrackerAdapter->stopTracking();
        }
        // Активно удерживаем: реальный ноль (и, если явно разрешено, свежую
        // компенсацию дрейфа) КАЖДЫМ кадром потери.
        holdOnTargetLoss();
        return;
    }
    m_lostFrames = 0;
    m_trackingLossActive = false;   // живой кадр: дрейф-биас снова возможен

    int32_t frameW = 1920;
    int32_t frameH = 1080;
    float fieldWGrad = 0.0f;
    float fieldHGrad = 0.0f;

    switch (m_ChannelId) {
    case 0x80:  // TV
        frameW = 1920;
        frameH = 1080;
        { QMutexLocker lock(&m_tvFieldMutex);
            fieldWGrad = m_tvFieldWGrad;
            fieldHGrad = m_tvFieldHGrad; }
        break;
    case 0x81:  // IR
        frameW = 640;
        frameH = 512;
        { QMutexLocker lock(&m_tvFieldMutex);
            fieldWGrad = m_irFieldWGrad;
            fieldHGrad = m_irFieldHGrad; }
        break;
    default:
        return;
    }
    // Fallback FOV, если J200/камера не дали телеметрию (иначе ошибка =
    // нулевая скорость и платформа не движется в ИК).
    if (fieldWGrad <= 0.0f || fieldHGrad <= 0.0f) {
        if (m_ChannelId == 0x81) {
            fieldWGrad = 26.99f; fieldHGrad = 21.73f;   // ИК (TPV)
        } else {
            fieldWGrad = 58.1f;  fieldHGrad = 45.1f;    // TV
        }
    }

    // Ошибка рамки в градусах — для диагностики в RESERV3 телеметрии.
    m_diagErrYaw   = ((static_cast<float>(cx_out) - 0.5f * static_cast<float>(frameW)) /
                      static_cast<float>(frameW)) * fieldWGrad;
    m_diagErrPitch = ((static_cast<float>(cy_out) - 0.5f * static_cast<float>(frameH)) /
                      static_cast<float>(frameH)) * fieldHGrad;

    // Автонастройка: сценарии выставляет controlStep() по независимому
    // таймеру. Здесь только перезаписываем диагностическую ошибку рамки,
    // чтобы в RESERV3 шла уставка сценария — feed() НЕ вызываем, иначе
    // сценарий продвигается дважды за такт и замеры схождения неверны.
    if (m_autotuner.active()) {
        const float err = m_autotuner.error();
        if (m_autotuner.yawPhase()) m_diagErrYaw = err;
        else m_diagErrPitch = err;
        // Сценарии шагаются только из controlStep() по своему таймеру.
        // Если сюда ещё и позвать adapter.step() по рамке, получим два
        // расчёта за такт и залипшую команду после завершения автотюна.
        return;
    }

    // Режим SETPOS/HOLDPOS: виртуальная уставка из S-профиля (1.1) → ошибка
    // в системе координат PID через PositionController (1.2). Кадр здесь
    // нужен только для телеметрии; шагает адаптер из controlStep().
    if (m_positionModeActive) {
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        float py = 0, vy = 0, ay = 0, pp = 0, vp = 0, ap = 0;
        m_profYaw.sample(now, py, vy, ay);
        m_profPitch.sample(now, pp, vp, ap);
        bool clampedYaw = false, clampedPitch = false;
        // Тот же контракт, что в controlStep(): кламп конечной цели, а не
        // виртуальной уставки (иначе диаг-ошибка расходится с контуром).
        m_diagErrYaw   = m_posYaw.profileError(m_setPosCmdYaw,   py, m_yawAngle,   clampedYaw);
        m_diagErrPitch = m_posPitch.profileError(m_setPosCmdPitch, pp, m_pitchAngle, clampedPitch);
        if (!m_holdMode && m_profYaw.done(now) && m_profPitch.done(now) &&
            setPosReadyToHold(now)) {
            // Профиль мог завершиться и здесь (по рамке), а не в controlStep();
            // в SETTLE финал по-прежнему ждёт довозки до полосы 0.4°.
            finishPositionMetrics(m_diagErrYaw, m_diagErrPitch);
            finishSetPosition();   // держим КОНЕЧНУЮ цель, не текущий угол
            return;   // не скармливаем кадр адаптеру в том же такте
        }
        // Реальный кадровый путь ниже остаётся без изменений для обычного
        // сопровождения; в позиционном режиме он не должен шагать адаптером
        // (иначе frame + stepWithError удваивают шаг и смещают цель).
        return;
    }

    // ═══ Новый контур: vdb_vrt_tracker_adapter ═══
    // Кормим рамкой и выходим — СТАРЫЙ Pid-контур ниже не выполняется.
    // Расчёт и отправка скорости — в adapterStep() (таймер m_adapterStepMs).
    if (m_useAdapter && m_pTrackerAdapter) {
        TrackerAdapter::PldTrackerStatus st{};
        // Конвенция адаптера: dist = ЛЕВЫЙ ВЕРХНИЙ угол рамки в [0;1]
        st.distX = (static_cast<float>(cx_out) - 0.5f * static_cast<float>(w_out))
                   / static_cast<float>(frameW);
        st.distY = (static_cast<float>(cy_out) - 0.5f * static_cast<float>(h_out))
                   / static_cast<float>(frameH);
        if (m_positionModeActive || m_autotuner.active() || m_platformId.isRunning()) {
            st.distX = m_diagErrYaw / fieldWGrad;
            st.distY = m_diagErrPitch / fieldHGrad;
        }
        // TrackerControl.Use_Hold_Deadband: подавляем шум квантования рамки
        // только в РЕАЛЬНОМ кадровом слежении (после ветки виртуальных
        // уставок выше). Диагностика m_diagErrYaw/Pitch остаётся честной.
        if (m_pSettings && m_pSettings->settings_store.trackerCtl.useHoldDeadband) {
            const qint32 dbPx = qBound(0, m_pSettings->settings_store.trackerCtl.holdDeadbandPx, 100);
            if (dbPx > 0) {
                const float db = static_cast<float>(dbPx);
                const float dbX = db / static_cast<float>(frameW);
                const float dbY = db / static_cast<float>(frameH);
                const float dxPix = static_cast<float>(cx_out) - 0.5f * static_cast<float>(frameW);
                const float dyPix = static_cast<float>(cy_out) - 0.5f * static_cast<float>(frameH);
                // Мягкий deadband: |d|<=db → 0; |d|>=2db → d - sign(d)*db
                // (сдвиг ровно на db, шум ±db исчезает); между — smoothstep
                // на [db, 2db], непрерывный по значению и по производной.
                const auto holdDeadband = [db](float d) {
                    const float ad = std::fabs(d);
                    if (ad <= db) return 0.0f;
                    const float over = ad - db;
                    if (over >= db) return d - std::copysign(db, d);
                    const float t = over / db;                  // 0..1
                    const float w = t * t * (3.0f - 2.0f * t);   // smoothstep
                    return std::copysign(over * w, d);
                };
                // Адаптер видит centerDist = dist + size/2 - 0.5, т.е. ровно
                // dxPix/frameW. Вносим поправку к dist, сохраняя size-конвенцию
                // исходного кадра; при выключенном флаге этот блок не работает.
                const float corrX = (holdDeadband(dxPix) - dxPix) / db;
                const float corrY = (holdDeadband(dyPix) - dyPix) / db;
                st.distX += corrX * dbX;
                st.distY += corrY * dbY;
            }
        }
        st.sizeX = static_cast<float>(w_out) / static_cast<float>(frameW);
        st.sizeY = static_cast<float>(h_out) / static_cast<float>(frameH);
        st.fov   = fieldWGrad;
        st.fovY  = fieldHGrad;   // вертикальный FOV — корректный масштаб ошибки тангажа
        st.curChannel = (m_ChannelId == 0x81) ? Channel::TPV : Channel::TV;
        st.trackerPrepareScoreNorm      = 0.0f;   // метрики готовности у нашего трекера нет
        st.enableSlowdownByPrepareScore = 0;

        m_pTrackerAdapter->startTracking();       // идемпотентно: рестарт после потери
        m_pTrackerAdapter->setLossDrift(m_yawCorr, m_pitchCorr);
        m_pTrackerAdapter->setTrackerStatusUpdate(st);

        // P1-1: прямой шаг контура сразу после новой рамки — без ожидания
        // таймера Step_MS и без лишнего цикла с гейтом newValDist.
        // Периодический m_pTimerAdapter в этом режиме остановлен (см.
        // setActiveLockTracking / adapterStep), поэтому шаг не удваивается.
        if (m_eventDrivenStep && m_pHost && !m_platformId.isRunning()) {
            m_pTrackerAdapter->step();
            m_lastAdapterStep = std::chrono::steady_clock::now();
            m_lastAdapterStepValid = true;
        }
        return;
    }

    // ═══ СТАРЫЙ контур (m_useAdapter == false) ═══
    const int32_t wCenter = frameW / 2;
    const int32_t hCenter = frameH / 2;

    const int32_t errorWPix = (static_cast<int32_t>(cx_out) - wCenter);
    const int32_t errorHPix = (static_cast<int32_t>(cy_out) - hCenter);

    // ★ СТАРОЕ масштабирование — НЕ МЕНЯТЬ ★
    const float kW = -50.0f;
    const float kH = -50.0f;

    const float errorWGrad = ((fieldWGrad / frameW) * errorWPix) * kW;
    const float errorHGrad = ((fieldHGrad / frameH) * errorHPix) * kH;

    const float pidW = m_pPidW->getPidOutput(errorWGrad);
    const float pidH = m_pPidH->getPidOutput(errorHGrad);

    // ★ Компенсация дрейфа как bias ★
    m_lockCompensateGyroDrift = true;

    // Диагностика команд скорости — по флагу GyroPlatform.Trace_Speed_Cmd.
    if (m_traceSpeedCmd) {
        qInfo().noquote() << QString("[PLATFORM] PID->host setControlSpeed yaw=%1 pitch=%2 ch=0x%3 host=%4")
            .arg(pidW + m_yawCorr, 0, 'f', 4)
            .arg(pidH + m_pitchCorr, 0, 'f', 4)
            .arg(m_ChannelId, 0, 16)
            .arg(m_pHost ? "OK" : "NULL");
    }

    if (trackerDriftBiasAllowed(m_stabilization, m_compensateGyroDrift,
                                m_trackingLossActive)) {
        m_pHost->setControlSpeed(pidW + m_yawCorr, pidH + m_pitchCorr);
    } else {
        m_pHost->setControlSpeed(pidW, pidH);
    }
}

void GyroPlatformHandler::setTvField( const float tvFieldWGrad, const float tvFieldHGrad)
{
    // const float k = 2.0f;

    // {
    //     QMutexLocker mutex( &m_tvFieldMutex);
    //     if( qFuzzyCompare( tvFieldWGrad, m_tvFieldWGrad) == false)
    //         m_tvFieldWGrad = (tvFieldWGrad / k);

    //     if( qFuzzyCompare( tvFieldHGrad, m_tvFieldHGrad) == false)
    //         m_tvFieldHGrad = tvFieldHGrad / k;
    // }


    QMutexLocker mutex(&m_tvFieldMutex);
    m_tvFieldWGrad = tvFieldWGrad;   // 58.1° ... 0.19°
    m_tvFieldHGrad = tvFieldHGrad;   // 45.1° ... 0.14°

    // qDebug() << Q_FUNC_INFO << tvFieldHGrad << tvFieldWGrad;
}

void GyroPlatformHandler::setIrField(const float irFieldWGrad, const float irFieldHGrad)
{
    // const float k = 2.0f;

    // QMutexLocker mutex(&m_tvFieldMutex);
    // if (!qFuzzyCompare(irFieldWGrad, m_irFieldWGrad))
    //     m_irFieldWGrad = irFieldWGrad / k;

    // if (!qFuzzyCompare(irFieldHGrad, m_irFieldHGrad))
    //     m_irFieldHGrad = irFieldHGrad / k;

    QMutexLocker mutex(&m_tvFieldMutex);
    m_irFieldWGrad = irFieldWGrad;   // 26.99° ... 2.75°
    m_irFieldHGrad = irFieldHGrad;   // 21.73° ... 2.20°

}



void GyroPlatformHandler::enableCompensateGyroDrift( const bool enable)
{
    m_compensateGyroDrift = enable;
}


void GyroPlatformHandler::setGyroDrift( const float yaw, const float pitch)
{
    m_yawCorr   = yaw;
    m_pitchCorr = pitch;
}


// ═══════════════════════════════════════════════════════════════════
//  TRACKER ADAPTER (vdb_vrt_tracker_adapter)
//  Конфигурация — ТОЛЬКО через SettingsManager (settings_store.trackerCtl).
// ═══════════════════════════════════════════════════════════════════
void GyroPlatformHandler::initTrackerAdapter()
{
    if (m_pTrackerAdapter != nullptr)
        return;
    if (m_pSettings == nullptr) {
        qWarning() << Q_FUNC_INFO << "SettingsManager not set — adapter disabled";
        return;
    }

    m_useAdapter    = m_pSettings->settings_store.trackerCtl.useAdapter;
    m_adapterStepMs = static_cast<int>(m_pSettings->settings_store.trackerCtl.stepMs);
    if (!m_useAdapter)
        return;

    m_pTrackerAdapter = new TrackerAdapter(buildMultiplexors());
    m_pTrackerAdapter->setSpeedSink(this);
    m_pTrackerAdapter->setSlewLimit(m_pSettings->settings_store.trackerCtl.slewLimit);
    applyTrackerControlFlags();
    // SetPos.Use_Legacy_PID: новый SETPOS-маршрут остаётся в коде, но обходится
    // обычным трёхкомпонентным P+I+D (точная копия отправителя из HEAD).
    m_pTrackerAdapter->setUseLegacyPid(m_pSettings->settings_store.setPos.useLegacyPid);
    m_pTrackerAdapter->setUseSmoothRef2(m_pSettings->settings_store.setPos.useSmoothRef2);
    m_pTrackerAdapter->setUseTrackLeadBrake(m_pSettings->settings_store.trackerCtl.useTrackLeadBrake);
    m_pTrackerAdapter->setUseGainSched(m_pSettings->settings_store.trackerCtl.useGainSched);
    m_pTrackerAdapter->setUseLossDrift(m_pSettings->settings_store.trackerCtl.useLossDrift);
    m_pTrackerAdapter->setUseFastBrake(m_pSettings->settings_store.trackerCtl.useFastBrake);

    qInfo().noquote() << Q_FUNC_INFO << "TrackerAdapter enabled: step" << m_adapterStepMs << "ms"
                      << "legacyPID=" << (m_pSettings->settings_store.setPos.useLegacyPid ? "ON" : "OFF")
                      << "slew=" << m_pSettings->settings_store.trackerCtl.slewLimit
                      << "mode=" << (m_eventDrivenStep
                                     ? "EVENT-DRIVEN (direct step in updateTrackerObject)"
                                     : "TIMER (Step_MS + newValDist gate)");
}


void GyroPlatformHandler::stopTrackerAdapter()
{
    if (m_pTimerAdapter != nullptr)
        m_pTimerAdapter->stop();

    if (m_pTrackerAdapter != nullptr)
        m_pTrackerAdapter->stopTracking();
}


// Конвертация настроек SettingsManager → структуры адаптера.
// Индексы идентичны: Channel TV=0/TPV=1, Axis X=0/Y=1, FOV wide=0/tele=1.
TrackerAdapter::ChannelsPidMultiplexors GyroPlatformHandler::buildMultiplexors() const
{
    const SettingsManager::TrackerCtlCfg &tc = m_pSettings->settings_store.trackerCtl;

    TrackerAdapter::ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
            k.oneChannelK[ch].basePidK[ax].Kp     = tc.Channel[ch].Axis[ax].Kp;
            k.oneChannelK[ch].basePidK[ax].Ki     = tc.Channel[ch].Axis[ax].Ki;
            k.oneChannelK[ch].basePidK[ax].Kd     = tc.Channel[ch].Axis[ax].Kd;
            k.oneChannelK[ch].basePidK[ax].iLim   = tc.Channel[ch].Axis[ax].ILim;
            k.oneChannelK[ch].basePidK[ax].outLim = tc.Channel[ch].Axis[ax].OutLim;
        }

        const SettingsManager::FovPointCfg *fovPts[int(FOVType::fovCounter)] =
            { &tc.Channel[ch].Wide, &tc.Channel[ch].Tele };

        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            k.oneChannelK[ch].multiAxisK[f].fovVal = fovPts[f]->FovVal;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax) {
                k.oneChannelK[ch].multiAxisK[f].oneAxisPIDFov[ax].kKp    = fovPts[f]->kKp;
                k.oneChannelK[ch].multiAxisK[f].oneAxisPIDFov[ax].kKi    = fovPts[f]->kKi;
                k.oneChannelK[ch].multiAxisK[f].oneAxisPIDFov[ax].kKd    = fovPts[f]->kKd;
                k.oneChannelK[ch].multiAxisK[f].oneAxisPIDFov[ax].kKiLim = fovPts[f]->kKiLim;
            }
        }
    }
    return k;
}


// Слот таймера: периодический шаг адаптера (20 мс по умолчанию).
void GyroPlatformHandler::adapterStep()
{
    // Во время автонастройки и SETPOS/HOLDPOS контур шагается только из
    // controlStep(): здесь не должен шагать адаптер по stale-рамке.
    if (m_autotuner.active() || m_positionModeActive || m_platformId.isRunning())
        return;
    if (m_eventDrivenStep) {
        // Event-driven шаг делает updateTrackerObject(). Таймер здесь только
        // watchdog: если с последнего шага прошло > 3*Step_MS — главный поток
        // залип, и контур надо подтолкнуть принудительно.
        if (!m_useAdapter || m_pTrackerAdapter == nullptr || !m_tracking || !m_pHost)
            return;
        const auto now = std::chrono::steady_clock::now();
        if (m_lastAdapterStepValid &&
            now - m_lastAdapterStep < std::chrono::milliseconds(3 * m_adapterStepMs))
            return;
        m_pTrackerAdapter->step();
        m_lastAdapterStep = now;
        m_lastAdapterStepValid = true;
        return;
    }

    if (m_traceSpeedCmd && m_tracking) {
        static int cnt = 0;
        if (++cnt % 50 == 1)
            qInfo() << "[PLATFORM] adapterStep tick, useAdapter=" << m_useAdapter
                    << "adapter=" << (m_pTrackerAdapter ? "OK" : "NULL")
                    << "host=" << (m_pHost ? "OK" : "NULL");
    }
    if (!m_useAdapter || m_pTrackerAdapter == nullptr)
        return;
    if (!m_tracking || m_pHost == nullptr)
        return;

    m_pTrackerAdapter->step();
    m_lastAdapterStep = std::chrono::steady_clock::now();
    m_lastAdapterStepValid = true;
}


// ITrackerSpeedSink: адаптер → гироплатформа.
// Аргументы: pitch (тангаж), yaw (курс), °/с. Ось X адаптера = yaw, Y = pitch.
// Компенсация дрейфа — аддитивным bias, как в старом контуре.
void GyroPlatformHandler::onTrackerSpeed(const float pitch, const float yaw)
{
    // Метрики качества: «сырая» команда адаптера (до компенсации дрейфа и
    // трапецеидального пути). Копируется без всяких вычислений и не меняет
    // саму команду, уходящую на ГСП.
    m_metricCmdYaw = yaw;
    m_metricCmdPitch = pitch;

    // Если не гейтить, этот лог печатается на КАЖДОМ шаге адаптера (25-50 Гц)
    // даже при GyroPlatform.Trace_Speed_Cmd=false. fprintf(stderr) в критическом
    // контуре управления даёт дрожание шага и лишнюю задержку реакции.
    if (m_traceSpeedCmd) {
        qInfo().noquote() << QString("[PLATFORM] onTrackerSpeed pitch=%1 yaw=%2 ch=0x%3 host=%4")
            .arg(pitch, 0, 'f', 4).arg(yaw, 0, 'f', 4)
            .arg(m_ChannelId, 0, 16).arg(m_pHost ? "OK" : "NULL");
    }
    if (m_pHost == nullptr)
        return;

    // Пока трекер активен — обновляем lock (держит updateSpeed() выключенным)
    if (m_tracking)
        m_lockCompensateGyroDrift = true;

    // При активном сопровождении адаптер ЗАМЫКАЕТ контур по рамке и сам
    // компенсирует дрейф. Добавлять bias поверх — двойная компенсация.
    // Но во время АВТОТЮНА трекер снят, контур замыкается по motor-angle,
    // и без bias платформа монотонно уезжает (замер: 0.3° за 0.9 с выдержки).
    // Поэтому bias применяем и в автотюне — это не двойная компенсация.
    // При срыве захвата bias НЕ подмешивается даже к нулевой команде адаптера:
    // GSP обязана получить реальный ноль, а не «старую скорость + дрейф».
    // Раньше биас НЕ подмешивался в SETPOS. Но во время SETPOS трекер снят
    // (setPosition() вызывает setActiveLockTracking(true,false)), т.е. контур
    // замкнут по motor-angle ровно как в AUTOTUNE: без аддитивного биаса
    // П-контур с Ki=0 держит постоянную ошибку ≈ bias/Kp и «висит» на границе
    // полосы 0.4° — отсюда космический хвост установления. Двойной компенсации
    // нет: при m_tracking=true биас по-прежнему запрещён.
    // HOME_ZERO: SETPOS при старте снимает трекер и выставляет
    // m_trackingLossActive=true, из-за чего общий gate запрещал биас и ноль
    // становился пассивным. Пока идёт активный compensated drive к (0,0),
    // дрейф-биас подмешивается в команду контура вопреки tracking-loss gate
    // (но по-прежнему только в стабилизации и только если компенсация включена).
    const bool zeroHold = m_platformIdSink.zeroHoldActive();
    // SetPos.Use_Legacy_PID: полный возврат к правилу HEAD —
    // applyBias = compensate && !tracking && !positionModeActive.
    // Новые gates (stabilization/trackingLoss/folded) в legacy не действуют.
    const bool legacyFull = m_pSettings &&
                            m_pSettings->settings_store.setPos.useLegacyPid;
    // SETPOS SETTLE/Hold: тот же биас уже вшит в команду адаптером — складывать
    // второй раз нельзя. Флаг выставляется в controlStep() на этом же такте.
    const bool biasFolded = m_setposBiasFolded;
    m_setposBiasFolded = false;
    const bool applyBias = legacyFull
        ? (m_compensateGyroDrift && !m_tracking && !m_positionModeActive)
        : (!m_tracking && !biasFolded &&
           (trackerDriftBiasAllowed(m_stabilization, m_compensateGyroDrift,
                                    m_trackingLossActive) ||
            (zeroHold && m_stabilization && m_compensateGyroDrift)));
    float outYaw   = applyBias ? yaw   + m_yawCorr   : yaw;
    float outPitch = applyBias ? pitch + m_pitchCorr : pitch;
    TRACE_PATH("[PATH] onTrackerSpeed bias=" << (applyBias ? "ON" : "OFF")
               << " homeZeroHold=" << (zeroHold ? 1 : 0)
               << " corr=" << m_yawCorr << "/" << m_pitchCorr);

    const bool trapezoid = m_pSettings != nullptr &&
                           m_pSettings->settings_store.trackerCtl.useTrapezoid;
    // На срыве захвата CONTROL_TRACKING с залипшей ошибкой подменил бы нуль —
    // запрещаем его, даже если трапеция включена в конфиге.
    if (trapezoid && m_tracking && !m_trackingLossActive) {
        // Трапецеидальное перемещение: команда CONTROL_TRACKING (0x04) несёт
        // рассогласование и ограничения ускорения; ГСП сам строит профиль
        // разгон → ровный ход → торможение в цель.
        const auto &tc = m_pSettings->settings_store.trackerCtl;
        m_pHost->setControlTracking(m_diagErrYaw, m_diagErrPitch,
                                    tc.trapAccelYaw, tc.trapAccelPitch);
        // В диагностике cmd* — это заданное рассогласование градусах.
        outYaw   = m_diagErrYaw;
        outPitch = m_diagErrPitch;
    } else {
        m_lastCmdYaw = outYaw; m_lastCmdPitch = outPitch;
        TRACE_PATH("[PATH] onTrackerSpeed -> host.setControlSpeed yaw=" << outYaw
                   << " pitch=" << outPitch);
        m_pHost->setControlSpeed(outYaw, outPitch);
    }

    // Диагностика: реальная команда + всё внутреннее состояние адаптера → RESERV3.
    TrackDiag d{};
    d.magic = 0x4744;
    d.version = 2;
    d.cmdYaw = outYaw; d.cmdPitch = outPitch;
    d.errYaw = m_diagErrYaw; d.errPitch = m_diagErrPitch;
    d.seq = ++m_diagSeq;
    if (m_pTrackerAdapter) {
        const auto ad = m_pTrackerAdapter->diag();
        d.aErrYaw = ad.errYaw;   d.aErrPitch = ad.errPitch;
        d.aRawYaw = ad.rawYaw;   d.aRawPitch = ad.rawPitch;
        d.pidYaw = ad.pidYaw;    d.pidPitch = ad.pidPitch;
        d.slewYaw = ad.slewYaw;  d.slewPitch = ad.slewPitch;
        d.velYaw = ad.velYaw;    d.velPitch = ad.velPitch;
        d.steps = ad.steps;      d.fresh = ad.fresh;  d.extrapolate = ad.extrapolate;
    }
    emit trackerDiag(d);
}


// ITrackerSpeedSink::onTrackerLoss(): адаптер уведомляет о срыве захвата.
// В отличие от onTrackerSpeed(), здесь ЗАПРЕЩЕНЫ и дрейф-биас, и трапеция —
// ГСП получает CONTROL_SPEED с нулевыми скоростями в первом же кадре потери.
void GyroPlatformHandler::onTrackerLoss()
{
    if (m_platformId.isRunning() &&
        m_platformId.phase() == PlatformIdentifier::Phase::SETTLE) {
        qWarning() << "[PLATFORM_ID] SETTLE: tracker-loss zero rejected — setpoint held";
        return;
    }
    m_metricCmdYaw   = 0.0f;
    m_metricCmdPitch = 0.0f;
    m_trackingLossActive = true;
    m_lockCompensateGyroDrift = false;
    if (!m_pHost)
        return;
    TRACE_PATH("[PATH] onTrackerLoss -> host.setControlSpeed yaw=0 pitch=0 (real zero)");
    m_pHost->setControlSpeed(0.0f, 0.0f);
}


bool GyroPlatformHandler::keepAliveBlocked() const
{
    // В движении дрейф НЕ отключается — он уже подмешан к команде в
    // onTrackerSpeed()/SETPOS-контуре. Здесь запрещён только ДУБЛИРУЮЩИЙ
    // голый bias, который затирает активную команду.
    if (m_tracking || m_positionModeActive || m_autotuner.active() ||
        m_platformId.isRunning())
        return true;

    // Свежая внешняя команда скорости (0x24 / 0xA7) держит окно 1.5 с.
    return m_speedHold.active(QDateTime::currentMSecsSinceEpoch());
}

void GyroPlatformHandler::publishActivity()
{
    quint8 flags = 0;
    const std::int64_t now = QDateTime::currentMSecsSinceEpoch();
    if (m_stabilization || m_gspRawMode == 0xC1 || m_gspRawMode == 126)
        flags |= ActStabilization;
    if (m_tracking || m_positionModeActive || m_autotuner.active() ||
        m_speedHold.active(now))
        flags |= ActMotion;
    if (m_platformId.isRunning())
        flags |= ActIdentification;
    s_activityFlags.store(flags, std::memory_order_release);
}

const char *GyroPlatformHandler::modeName(int mode)
{
    // Goen220GyroPlatformHost::Mode: Dummy, Stabilization, RotaryPlatform,
    // Parkin, Off (значения 0..4).
    switch (mode) {
    case 0:  return "Dummy";
    case 1:  return "Stabilization";
    case 2:  return "RotaryPlatform";
    case 3:  return "Parkin";
    case 4:  return "Off";
    default: return "Unknown";
    }
}

void GyroPlatformHandler::requestMode(int mode, const char *reason)
{
    if (!m_pHost)
        return;

    const std::int64_t now = QDateTime::currentMSecsSinceEpoch();
    if (m_modeDedup.duplicate(mode, now)) {
        qWarning().noquote() << QString("[MODE] duplicate %1 after %2 ms ignored, reason=%3")
            .arg(modeName(mode)).arg(now - m_modeDedup.lastMs)
            .arg(QString::fromLatin1(reason));
        return;
    }

    m_modeDedup.accept(mode, now);
    m_lastModeReason = QString::fromLatin1(reason);
    m_gspModeAckSeen    = false;
    m_gspModeAckPending = true;

    m_pHost->setMode(static_cast<Goen220GyroPlatformHost::Mode>(mode));
    qInfo().noquote() << QString("[MODE] %1 reason=%2")
        .arg(modeName(mode), QString::fromLatin1(reason));
}

void GyroPlatformHandler::abortPlatformIdForExternalCommand()
{
    if (!m_platformId.isRunning())
        return;
    qWarning() << "[PLATFORM_ID] external command wins: abort identification"
                  "(reason=external_command)";
    m_platformId.stop("external_command");
    if (m_pControlTimer)
        m_pControlTimer->stop();
    if (m_pTimerAdapter && m_tracking)
        m_pTimerAdapter->start(m_adapterStepMs);
    publishActivity();
}

void GyroPlatformHandler::updateSpeed()
{
    // После срыва захвата ГСП удерживает последнюю скорость ~2 с. Один ноль
    // в первом кадре потери этого не снимает — держим команду (дрейф/ноль)
    // каждым тактом, пока не включился трекер или SETPOS.
    if (m_trackingLossActive && !m_tracking && !m_positionModeActive &&
        !m_autotuner.active() && !m_platformId.isRunning() &&
        !keepAliveBlocked() && m_pHost) {
        if (m_pSettings && m_pSettings->settings_store.trackerCtl.useLossDrift)
            m_pHost->setControlSpeed(m_yawCorr, m_pitchCorr);
        else
            m_pHost->setControlSpeed(0.0f, 0.0f);
        return;
    }
    // SetPos.Use_Legacy_PID: полный возврат к HEAD — только дрейф-компенсация,
    // никакого keep-alive внешней скорости и новых gates.
    if (m_pSettings && m_pSettings->settings_store.setPos.useLegacyPid) {
        if (m_pHost == nullptr)
            return;
        if (m_lockCompensateGyroDrift)
            return;
        if (m_compensateGyroDrift)
            m_pHost->setControlSpeed(m_yawCorr, m_pitchCorr);
        return;
    }
    // ВНЕШНЕЕ движение: ГСП удерживает скорость лишь около 2 с, поэтому
    // повторяем САМУ КОМАНДУ (с дрейфом внутри) каждый keep-alive такт.
    // Отдельный дрейф-контур при этом подавлен m_lockCompensateGyroDrift и
    // НЕ подменяет движение голым bias. Нуль/останов снимает повтор.
    const bool otherOwner = m_tracking || m_positionModeActive ||
                            m_autotuner.active() || m_platformId.isRunning();
    if (m_stabilization && m_pHost != nullptr &&
        m_extSpeedReplay.shouldRefresh(otherOwner)) {
        float yaw = 0.0f, pitch = 0.0f;
        externalSpeedToGsp(m_extSpeedReplay.z, m_extSpeedReplay.x, yaw, pitch);
        TRACE_PATH("[KEEPALIVE] replay external movement z=" << m_extSpeedReplay.z
                   << " x=" << m_extSpeedReplay.x << " -> yaw=" << yaw
                   << " pitch=" << pitch << " (drift inside, no separate bias)");
        m_pHost->setControlSpeed(yaw, pitch);
        return;
    }

    if( m_lockCompensateGyroDrift)
        return;

    // Пока есть активная команда движения/контур с дрейф-добавкой — молчим.
    // После истечения окна внешней команды keep-alive сам возвращается
    // (компенсация дрейфа не отключается навсегда).
    if (keepAliveBlocked()) {
        TRACE_PATH("[KEEPALIVE] suppressed: active motion/owner or fresh speed command");
        return;
    }

//    qDebug() << Q_FUNC_INFO;
    //  курс (Yaw) Z, тангаж (Pitch) X. Это НЕ «тренинговая» компенсация,
    // подмешанная к скорости сопровождения, а отдельный keep-alive контур:
    // держим его ТОЛЬКО в стабилизации и ТОЛЬКО если он явно разрешён.
    // На срыве захвата он переинициализируется заново (свежим кадром bias).
    if (trackerDriftBiasAllowed(m_stabilization, m_compensateGyroDrift,
                                /*trackingLoss=*/false))
        m_pHost->setControlSpeed( m_yawCorr, m_pitchCorr);
}


void GyroPlatformHandler::initGyroPlatform()
{
    if( m_pHost == nullptr)
        return;

    connect( m_pHost, &Goen220GyroPlatformHost::stateConnectToSerialPortChanged, this,
        [this]( const bool con)
        {
            qDebug() << "GSP:  Подключение к TTY: " << (con ? QString::fromUtf8( "Установлено") : QString::fromUtf8( "Отсутствует"));
        }
    );

    connect( m_pHost, &Goen220GyroPlatformHost::stateConnectToRemoteDeviceChanged, this,
        [this]( const bool con)
        {
            qDebug() << "GSP: Связь с ГироПлатформой: " << (con ? QString::fromUtf8( "Установлена") : QString::fromUtf8( "Потеряна"));
            if( con)
            {
                // Раньше здесь было Off → Parkin: после переподключения платформа
                // уходила в парковку и потом НЕ исполняла команды скорости,
                // пока не придёт отдельный STAB_EN. Теперь при установке связи
                // сразу включаем стабилизацию тем же путём, что и команда 0x21.
                setStabilization( true);
            }
        }
    );

    connect( m_pHost, &Goen220GyroPlatformHost::serialPortErrorStringChanged, this,
        [this]()
        {
            const QString error = m_pHost->getSerialPortErrorString();
            if( error.isEmpty() == true || error.isNull() == true)
                return;

            qWarning() << "************************************************************************ SERIAL PORT ERROR: " << error;
            m_pHost->connect( false);
        }
    );


    // ВНИМАНИЕ: connect'ы stateConnectToSerialPortChanged / stateConnectToRemoteDeviceChanged /
    // serialPortErrorStringChanged уже выполнены выше (строки ~389-421). Ранее здесь шёл
    // повторяющийся блок на те же сигналы — из-за этого каждое событие (подключение TTY,
    // потеря связи, переходы setMode(Off)/setMode(Parkin)) выполнялось ДВАЖДЫ. Ниже остаются
    // только уникальные моторные обработчики, которых в первом блоке нет.

    connect(m_pHost, &Goen220GyroPlatformHost::yawMotorStatusChanged, this,
            [this](const MotorStatus &motorStatus) {
                // STATUS-кадр — единственный источник угла И скорости по этой
                // оси. Метка обновляется КАЖДЫЙ кадр (даже если значения не
                // изменились), иначе возраст оценки «залипнет» на старом кадре.
                m_yawStatusMs = QDateTime::currentMSecsSinceEpoch();
                m_yawStatusValid = true;
                // Нативный STATUS-угол этой оси (не кэш другой оси, не лог):
                // основа для робастной оценки dv/dt после фронта команды.
                m_platformIdSink.noteAxisAngle(0, m_yawStatusMs, motorStatus.angle);
                // Свежий [GSP] angle raw в детектор угла: Z=yaw, X=-pitch.
                // Берём угол из ЭТОГО кадра STATUS, а не из кэша observe().
                // Метка обновляется КАЖДЫМ кадром, даже если угол не изменился.
                m_platformIdSink.onGspMotorAngle(-m_pitchAngle, motorStatus.angle);
                if (qFuzzyCompare(m_yawAngle, motorStatus.angle) == false) {
                    m_yawAngle = motorStatus.angle;

                    // ★ Сбор развёрнутых отсчётов угла для LS-регрессии ★
                    if (m_calState == CalMeasuring) {
                        calAddYawAngle(QDateTime::currentMSecsSinceEpoch(), motorStatus.angle);
                    }

                    emit motorAngleChanged(-m_pitchAngle, m_yawAngle);
                }

                if (qFuzzyCompare(m_yawSpeed, motorStatus.speed) == false) {
                    m_yawSpeed = motorStatus.speed;

                    // ★ Сбор выборок скорости для калибровки ★
                    if (m_calState == CalMeasuring) {
                        m_yawSpeedSamples.append(motorStatus.speed);
                    }

                    emit motorSpeedChanged(m_yawSpeed, m_pitchSpeed);
                }
            });

    // Внутри connect(pitchMotorStatusChanged):
    connect(m_pHost, &Goen220GyroPlatformHost::pitchMotorStatusChanged, this,
            [this](const MotorStatus &motorStatus) {
                // То же для тангажа: угол/скорость приходят в одном кадре.
                m_pitchStatusMs = QDateTime::currentMSecsSinceEpoch();
                m_pitchStatusValid = true;
                // Нативный STATUS-угол этой оси: метка КАЖДОГО кадра.
                m_platformIdSink.noteAxisAngle(1, m_pitchStatusMs, motorStatus.angle);
                // То же для второго кадра STATUS (угол тангажа в rawX = -pitch).
                m_platformIdSink.onGspMotorAngle(-motorStatus.angle, m_yawAngle);
                if (qFuzzyCompare(m_pitchAngle, motorStatus.angle) == false) {
                    m_pitchAngle = motorStatus.angle;

                    // ★ Сбор развёрнутых отсчётов угла для LS-регрессии ★
                    if (m_calState == CalMeasuring) {
                        calAddPitchAngle(QDateTime::currentMSecsSinceEpoch(), motorStatus.angle);
                    }

                    emit motorAngleChanged(-m_pitchAngle, m_yawAngle);
                }

                if (qFuzzyCompare(m_pitchSpeed, motorStatus.speed) == false) {
                    m_pitchSpeed = motorStatus.speed;

                    // ★ Сбор выборок скорости для калибровки ★
                    if (m_calState == CalMeasuring) {
                        m_pitchSpeedSamples.append(motorStatus.speed);
                    }

                    emit motorSpeedChanged(m_yawSpeed, m_pitchSpeed);
                }
            });

    // ── BUSY-детектор: сырой STATUS/MODE (126 = платформа ещё выходит) ───
    connect(m_pHost, &Goen220GyroPlatformHost::statusModeObserved, this,
            [this](const std::uint8_t mode) {
                const std::int64_t now = QDateTime::currentMSecsSinceEpoch();
                // Внутренний счётчик STATUS TX/RX без трассировки UART и логов.
                m_platformIdSink.onGspStatusFrame(now);
                m_gspRawMode = mode;
                m_gspRawModeMs = now;
                // 0xC1 = SetModeCommand::Stabilization (SetModeCommand.h:16).
                if (mode == 0xC1) ++m_gspStabStreak;
                else m_gspStabStreak = 0;
                // Лог троттлится BUSY-детектором, не здесь (STATUS ~16 мс).
            });
    connect(m_pHost, &Goen220GyroPlatformHost::setModeCommandCompleted, this,
            [this]() {
                m_gspModeAckSeen = true;
                m_gspModeAckPending = false;
                // Подтверждение в journal: команда реально исполнена платой.
                qInfo().noquote() << QString("[MODE] ACK %1 reason=%2")
                    .arg(modeName(m_modeDedup.lastMode), m_lastModeReason);
            });

    connect(m_pTimerForUpdateSpeed, &QTimer::timeout, this, &GyroPlatformHandler::updateSpeed);
    m_pTimerForUpdateSpeed->setSingleShot(false);
    // Было 2000 мс → до 1.2° устаревшей поправки при дрейфе ~0.6 °/с.
    // 200 мс = 10 тактов контура (ExternalSpeedHold::kKeepAliveIntervalMs).
    m_pTimerForUpdateSpeed->setInterval(ExternalSpeedHold::kKeepAliveIntervalMs);
}

// ─────────────────────────────────────────────────────────────────────────────
// СТАРТ КАЛИБРОВКИ — фаза 1: Warmup
// ─────────────────────────────────────────────────────────────────────────────
void GyroPlatformHandler::startGyroDriftCalibration()
{
    if (m_calState != CalIdle) {
        qWarning() << Q_FUNC_INFO << "Calibration already in progress!";
        return;
    }

    qDebug() << Q_FUNC_INFO << "=== GYRO CALIBRATION START ===";

    // ═══ КРИТИЧНО: обнулить целевую скорость ДО переключения режима ═══
    m_pHost->setControlSpeed(0.0f, 0.0f);

    // Останавливаем всё активное управление
    if (m_tracking) {
        setActiveLockTracking(false, false);
    }
    m_pTimerForUpdateSpeed->stop();
    stopTrackerAdapter();

    // Переводим в стабилизацию
    requestMode(Goen220GyroPlatformHost::Stabilization, "GYRO_CALIBRATION");
    m_stabilization = true;
    m_zero  = false;
    m_pohod = false;
    m_pilot = false;
    m_park  = false;

    // Отключаем компенсацию
    m_compensateGyroDrift     = false;
    m_lockCompensateGyroDrift = false;

    emit positionModeChanged(m_zero, m_pohod, m_pilot, m_park, m_stabilization);

    // Фаза 1: Warmup — ждём завершения переходного процесса
    m_calState = CalWarmup;
    m_yawSpeedSamples.clear();
    m_pitchSpeedSamples.clear();

    // Сброс накоплений многопрогонной калибровки (LS + медиана)
    m_calRunIndex = 0;
    m_calYawDriftRuns.clear();
    m_calPitchDriftRuns.clear();
    m_calYawAngleSamples.clear();
    m_calPitchAngleSamples.clear();

    qDebug() << Q_FUNC_INFO << "Phase 1: warmup" << CAL_WARMUP_MS << "ms"
             << "runs=" << CAL_NUM_RUNS << "measure=" << CAL_MEASURE_MS << "ms";
    m_pCalWarmupTimer->start(CAL_WARMUP_MS);
}


// ─────────────────────────────────────────────────────────────────────────────
// ФАЗА 2: Начало измерения (после warmup)
// ─────────────────────────────────────────────────────────────────────────────
void GyroPlatformHandler::onCalWarmupFinished()
{
    if (m_calState != CalWarmup)
        return;

    // ═══ Ещё раз обнуляем целевую скорость на случай если что-то ушло ═══
    m_pHost->setControlSpeed(0.0f, 0.0f);

    qDebug() << Q_FUNC_INFO << "Phase 2: measuring run" << (m_calRunIndex + 1)
             << "/" << CAL_NUM_RUNS << "" << CAL_MEASURE_MS << "ms";

    // Буферы отсчётов угла — чистим на каждый прогон; unwrap-цепочку стартуем заново
    m_calYawAngleSamples.clear();
    m_calPitchAngleSamples.clear();
    m_calYawPrevRaw   = m_yawAngle;
    m_calPitchPrevRaw = m_pitchAngle;

    // Стартовый угол — только для лога (LS считается по всем точкам окна)
    m_calStartYawAngle   = m_yawAngle;
    m_calStartPitchAngle = m_pitchAngle;
    m_calCurrentYawAngle   = m_yawAngle;
    m_calCurrentPitchAngle = m_pitchAngle;

    qDebug() << Q_FUNC_INFO << "Start angles: yaw="
             << shownAngle(m_calStartYawAngle, m_pSettings)
             << "pitch=" << shownAngle(m_calStartPitchAngle, m_pSettings);

    m_calStartTimeMs = QDateTime::currentMSecsSinceEpoch();
    m_calState       = CalMeasuring;

    // Запускаем таймер окончания измерения
    m_pCalDurationTimer->start(CAL_MEASURE_MS);
}


// ─────────────────────────────────────────────────────────────────────────────
// ФАЗА 3: Вычисление результата
// ─────────────────────────────────────────────────────────────────────────────
void GyroPlatformHandler::onCalMeasureFinished()
{
    if (m_calState != CalMeasuring)
        return;

    // ═══ Сбрасываем целевую скорость — измерение прогона окончено ═══
    m_pHost->setControlSpeed(0.0f, 0.0f);

    const qint64 elapsedMs = QDateTime::currentMSecsSinceEpoch() - m_calStartTimeMs;

    // LS-наклон по всем отсчётам угла этого прогона (°/s); NAN — если точек мало.
    const float yawDrift   = calSlopeDegreesPerSec(m_calYawAngleSamples);
    const float pitchDrift = calSlopeDegreesPerSec(m_calPitchAngleSamples);

    const int nYaw   = m_calYawAngleSamples.size();
    const int nPitch = m_calPitchAngleSamples.size();

    qDebug() << Q_FUNC_INFO << QString("=== RUN %1/%2 ===").arg(m_calRunIndex + 1).arg(CAL_NUM_RUNS)
             << "\n  Elapsed:      " << elapsedMs << "ms"
             << "\n  N(yaw/pitch): " << nYaw << "/" << nPitch
             << "\n  yawDrift:     " << yawDrift   << "°/s"
             << "\n  pitchDrift:   " << pitchDrift << "°/s";

    const bool enoughPoints = (nYaw >= CAL_MIN_SAMPLES) && (nPitch >= CAL_MIN_SAMPLES);
    const bool finite       = !std::isnan(yawDrift) && !std::isnan(pitchDrift);
    const bool notMoved     = std::fabs(yawDrift) <= CAL_MAX_VALID_DRIFT
                              && std::fabs(pitchDrift) <= CAL_MAX_VALID_DRIFT;

    if (!enoughPoints || !finite || !notMoved) {
        qWarning() << Q_FUNC_INFO << "Run invalid — aborting calibration."
                   << "enoughPoints=" << enoughPoints
                   << "finite=" << finite
                   << "notMoved=" << notMoved;
        m_calState    = CalIdle;
        m_calRunIndex = 0;
        m_calYawDriftRuns.clear();
        m_calPitchDriftRuns.clear();
        m_pTimerForUpdateSpeed->start();
        emit calibrationCompleted(0.0f, 0.0f, false);
        return;
    }

    // Прогон валиден — копить оценку
    m_calYawDriftRuns.append(yawDrift);
    m_calPitchDriftRuns.append(pitchDrift);
    ++m_calRunIndex;

    // Если прогонов ещё не набрано — следующий warmup → измерение
    if (m_calRunIndex < CAL_NUM_RUNS) {
        m_calState = CalWarmup;
        qDebug() << Q_FUNC_INFO << "Next run: warmup" << CAL_WARMUP_MS << "ms";
        m_pCalWarmupTimer->start(CAL_WARMUP_MS);
        return;
    }

    // ═══ Все прогоны набраны — медиана устойчива к выбросам/покачиванию ═══
    const float yawMed   = medianOf(m_calYawDriftRuns);
    const float pitchMed = medianOf(m_calPitchDriftRuns);

    m_calState    = CalIdle;
    m_calRunIndex = 0;

    // ★ ИНВЕРТИРУЕМ: drift>0 (уходит в+) → corr<0 (тянем в-) ★
    m_yawCorr   = -yawMed;
    m_pitchCorr = -pitchMed;
    m_compensateGyroDrift = true;

    qDebug() << Q_FUNC_INFO << QString("=== CALIBRATION APPLIED (median of %1 runs) ===").arg(CAL_NUM_RUNS)
             << "\n  yawDrift median:   " << yawMed   << "°/s → yawCorr="   << m_yawCorr
             << "\n  pitchDrift median: " << pitchMed << "°/s → pitchCorr=" << m_pitchCorr;

    saveCalibrationToFile(m_yawCorr, m_pitchCorr);  // ← сохраняем С ИНВЕРСИЕЙ
    m_pTimerForUpdateSpeed->start();

    emit calibrationCompleted(m_yawCorr, m_pitchCorr, true);
}




// ─────────────────────────────────────────────────────────────────────────────
// СОХРАНЕНИЕ В ФАЙЛ
// ─────────────────────────────────────────────────────────────────────────────
void GyroPlatformHandler::saveCalibrationToFile(const float yaw, const float pitch)
{
    // Раньше здесь был свой QSettings с синхронным sync() — он мог повесить
    // поток и переписать config.ini без комментариев. Теперь всё идёт через
    // SettingsManager и его общую очередь полей/поток сохранения.
    if (!m_pSettings) {
        qWarning() << Q_FUNC_INFO << "no SettingsManager — calibration NOT saved";
        return;
    }

    m_pSettings->saveGyroCalibration(yaw, pitch);
    qDebug() << Q_FUNC_INFO << "queued via SettingsManager"
             << "YawGyroDrift="   << yaw
             << "PitchGyroDrift=" << pitch;
}

// ─────────────────────────────────────────────────────────────────────────────
// ХЕЛПЕРЫ ОЦЕНКИ ДРЕЙФА: unwrap-накопление + LS-регрессия + медиана
// ─────────────────────────────────────────────────────────────────────────────
void GyroPlatformHandler::calAddYawAngle(qint64 tMs, float angle)
{
    if (m_calYawAngleSamples.isEmpty()) {
        m_calYawPrevRaw = angle;
        m_calYawAngleSamples.append(qMakePair(tMs, angle));
        return;
    }
    float d = angle - m_calYawPrevRaw;          // unwrap через приращение
    if (d >  180.0f) d -= 360.0f;
    if (d < -180.0f) d += 360.0f;
    const float prev = m_calYawAngleSamples.last().second;
    m_calYawAngleSamples.append(qMakePair(tMs, prev + d));
    m_calYawPrevRaw = angle;
}

void GyroPlatformHandler::calAddPitchAngle(qint64 tMs, float angle)
{
    if (m_calPitchAngleSamples.isEmpty()) {
        m_calPitchPrevRaw = angle;
        m_calPitchAngleSamples.append(qMakePair(tMs, angle));
        return;
    }
    float d = angle - m_calPitchPrevRaw;
    if (d >  180.0f) d -= 360.0f;
    if (d < -180.0f) d += 360.0f;
    const float prev = m_calPitchAngleSamples.last().second;
    m_calPitchAngleSamples.append(qMakePair(tMs, prev + d));
    m_calPitchPrevRaw = angle;
}

// МНК: slope = Σ(t−t̄)(a−ā) / Σ(t−t̄)². Оптимальная оценка наклона при шуме угла.
// Возвращает °/s либо NAN, если точек недостаточно / вырожденная выборка.
float GyroPlatformHandler::calSlopeDegreesPerSec(const QVector<QPair<qint64,float>> &s)
{
    const int n = s.size();
    if (n < 2)
        return std::numeric_limits<float>::quiet_NaN();

    const qint64 t0 = s.first().first;
    double sumT = 0.0, sumA = 0.0;
    for (const auto &p : s) {
        sumT += static_cast<double>(p.first - t0) / 1000.0;   // t в секундах
        sumA += static_cast<double>(p.second);
    }
    const double mt = sumT / n;
    const double ma = sumA / n;

    double num = 0.0, den = 0.0;
    for (const auto &p : s) {
        const double dt = static_cast<double>(p.first - t0) / 1000.0 - mt;
        num += dt * (static_cast<double>(p.second) - ma);
        den += dt * dt;
    }
    if (den <= 0.0)
        return std::numeric_limits<float>::quiet_NaN();
    return static_cast<float>(num / den);
}

float GyroPlatformHandler::medianOf(QVector<float> v)
{
    if (v.isEmpty())
        return std::numeric_limits<float>::quiet_NaN();
    std::sort(v.begin(), v.end());
    const int n = v.size();
    if (n % 2 == 1)
        return v[n / 2];
    return 0.5f * (v[n / 2 - 1] + v[n / 2]);
}


