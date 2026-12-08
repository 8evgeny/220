#ifndef ADAPTIVETRACKERADAPTERIMPL_HPP
#define ADAPTIVETRACKERADAPTERIMPL_HPP

// ─────────────────────────────────────────────────────────────────────────────
//  vdb_vrt_tracker_adapter — интеграция в GyroPlatformHandler (RK3588 daemon).
//
//  Отличия от исходника tracker_adapter/vdb_vrt_tracker_adapter:
//   1. Убран detached-поток с while(1)+sleep(1ms) из конструктора:
//      расчёт вызывает внешний владелец через step() из таймера Qt
//      (тот же поток, что и GyroPlatformHandler — мьютексы не нужны).
//   2. Пустая send_speed_to_gsp() заменена на sink-интерфейс
//      ITrackerSpeedSink (виртуальный метод, без std::function/лябмд).
//   3. interpolateAndpreparePIDKoefs(): защита от деления на ноль при
//      совпадении wide/tele FOV в конфигурации.
//   4. Удалён мёртвый дубликат enum class axis (ниже был Axis).
// ─────────────────────────────────────────────────────────────────────────────

#include "stdint.h"
#include "simple_exponential_filter.hpp"
#include "pid_regulator.hpp"
#include "slewRatelimiter.hpp"
#include <algorithm>    // std::min
#include <chrono>
#include <cmath>        // std::isfinite
#include <memory>

inline constexpr int FOV_COUNT = 2;

// Приёмник скоростей от адаптера (реализует GyroPlatformHandler).
class ITrackerSpeedSink
{
public:
    virtual ~ITrackerSpeedSink() = default;
    virtual void onTrackerSpeed(float pitch, float yaw) = 0;
    // Срыв захвата — ОТДЕЛЬНЫЙ путь: команда обязана быть честным нулём.
    // Нельзя посылать её через onTrackerSpeed(), т.к. там к нулю подмешивается
    // компенсация дрейфа и/или трапецеидальный CONTROL_TRACKING. Базовая
    // реализация для совместимости просто отдаёт ноль; хендлер перекрывает
    // метод и шлёт CONTROL_SPEED(0,0) напрямую, минуя bias.
    virtual void onTrackerLoss() { onTrackerSpeed(0.0f, 0.0f); }
};

// Единственное правило подмеса дрейф-биаса. Вынесено из GyroPlatformHandler
// в Qt-независимый заголовок, чтобы проверяться host-тестами.
//   stabilization — ГСП реально в режиме стабилизации;
//   compensated   — компенсация явно разрешена (kalibrovka / конфиг / 0x??);
//   trackingLoss  — кадр срыва захвата: старый «тренинговый» bias снимается.
inline bool trackerDriftBiasAllowed(bool stabilization,
                                    bool compensated,
                                    bool trackingLoss)
{
    return stabilization && compensated && !trackingLoss;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Оценка угла, приходящего с задержкой в GSP STATUS-кадрах (эксперимент, OFF).
//
//  m_yawAngle/m_pitchAngle и motorStatus.speed обновляются ТОЛЬКО в STATUS-
//  кадрах (~16 мс), а контур шагает раз в 20 мс. Поэтому на такте управления
//  угол «старше» на age = now − t_status. Оценка (zero-order hold + скорость):
//
//      φ̂ = φ_status + v_status · clamp(age, 0, 100 мс)
//
//  Гейты безопасности: статуса ещё не было / время пошло назад / статус старше
//  200 мс (скорость из того же кадра считается просроченной) / нечисловые
//  угол или скорость → возвращается СЫРОЙ угол, экстраполяции нет.
//
//  Класс — чистый C++ без Qt: используется GyroPlatformHandler и host-тестами.
//  При выключенном флаге setExtrapolateFeedback(false) хендлер вообще не
//  вызывает at(), поэтому контур остаётся байт-в-байт прежним.
// ─────────────────────────────────────────────────────────────────────────────
struct FeedbackAngleEstimator
{
    static constexpr int64_t kMaxAgeMs     = 100;  // горизонт экстраполяции
    static constexpr int64_t kSpeedStaleMs = 200;  // старше — скорость не актуальна

    static float at(float rawAngle, float speed, int64_t statusMs,
                    int64_t nowMs, bool statusValid)
    {
        if (!statusValid || !std::isfinite(rawAngle) || !std::isfinite(speed))
            return rawAngle;
        const int64_t ageMs = nowMs - statusMs;
        if (ageMs < 0 || ageMs > kSpeedStaleMs)
            return rawAngle;
        const double ageS = std::min(static_cast<double>(ageMs) / 1000.0,
                                     static_cast<double>(kMaxAgeMs) / 1000.0);
        return rawAngle + speed * static_cast<float>(ageS);
    }
};

enum class Axis : uint8_t
{
    x,
    y,
    counterAxis
};

enum class Channel : uint8_t
{
    TV,
    TPV,
    channelsCounter
};

enum class FOVType : uint8_t
{
    wide,
    tele,
    fovCounter
};

class TrackerAdapter
{
public:
#pragma pack(push, 1)
    // текущие парметры углового поля и рамки трекера
    struct PldTrackerStatus
    {
        float sizeX{0.1f}; // размер рамки по X [относительные координаты][0;1]
        float sizeY{0.1f}; // размер рамки по Y [относительные координаты][0;1]
        float distX{0.1f}; // расстояние центра рамки от центра кадра по X [относительные координаты][-0.5;0.5]
        float distY{0.1f}; // расстояние центра рамки от центра кадра по Y [относительные координаты][-0.5;0.5]
        float fov{7};//текщее углвое поле камеры в градусах
        float fovY{0.0f};//вертикальное УП, °. 0 — использовать fov (aspect=1)
        float trackerPrepareScoreNorm{0.0f};//степень готовности полноценного двжения при захвате (дать трекеру схватиться) [0;1]
        uint8_t enableSlowdownByPrepareScore{0x00};//отклюение[0]/включени[1] использования верхнего параметра в алгоритме
        Channel curChannel{Channel::TV};//текущий канал
    };

struct BasePid
{
    float Kp{1};
    float Ki{1};
    float Kd{1};
    float iLim{1};
    float outLim{10};
};
struct PidFovMultiplexorOneAxis
{
    float kKp{1};
    float kKi{1};
    float kKd{1};
    float kKiLim{1};
};

struct PidFovMultiplexorMultiAxis
{
    PidFovMultiplexorOneAxis oneAxisPIDFov[int(Axis::counterAxis)];
    float fovVal{20};
};


struct ChannelPidMultiplexor
{
    PidFovMultiplexorMultiAxis  multiAxisK[int(FOVType::fovCounter)];
    BasePid                     basePidK[int(Axis::counterAxis)];

};

struct ChannelsPidMultiplexors
{
    ChannelPidMultiplexor oneChannelK[int(Channel::channelsCounter)];
};
#pragma pack(pop)

public:
    TrackerAdapter(ChannelsPidMultiplexors multiplexor);
    ~TrackerAdapter() = default;

    // Владеет двумя SlewRateLimiter — копирование запрещено, перемещение OK.
    TrackerAdapter(const TrackerAdapter &) = delete;
    TrackerAdapter &operator=(const TrackerAdapter &) = delete;
    TrackerAdapter(TrackerAdapter &&) noexcept = default;
    TrackerAdapter &operator=(TrackerAdapter &&) noexcept = default;

    void startTracking();
    void stopTracking();
    // Первый кадр потери захвата: честный ноль на ГСП и запрет экстраполяции
    // по старой скорости, НО без сброса PID/фильтров (debounce 3 кадров
    // сохранён). Полный сброс делает stopTracking() после 3 кадров.
    void onTrackingLossFrame();
    // Сброс только внутреннего состояния управления (интеграл/фильтры/
    // лимитеры/оценка скорости) без изменения флага tracking и без отправки
    // команды. Безопасная альтернатива stop/start для автотюнера.
    void resetControlState();
    // Сбросить только «свежесть» кадра/скорость цели: старый кадр, пришедший
    // во время позиционного хода, не должен стать первой командой трекера.
    void clearStaleFrame();
    void setTrackerStatusUpdate(PldTrackerStatus v_params);
    void calcAngles();
    void step();                                  // был runtime(); вызывается извне (таймер)
    // Прямой шаг контура по ошибке в градусах — для автотюнера/виртуальных
    // сценариев. Минует dist/raw-конвенцию (в ней FF видел бы смещение
    // +0.48*FOV и оценивал ложную скорость → уход в упоры).
    // suppressFf=true (по умолчанию) — точная старая логика: FF гасится на
    // время шага. suppressFf=false — FF видит ИСТИННУЮ производную ошибки
    // (alfa == err в исправленной конвенции кадра) и работает в автонастройке.
    //
    // Явные базовые Kp/Kd на ОДИН шаг (результат AUTOTUNE для SETPOS).
    // Без них (nullptr / valid=false) sendControl() берёт Kp/Kd из
    // m_interpPidK — точно как кадровый трекинг и все старые вызовы.
    struct ErrorStepGains
    {
        float kpX = 0.0f, kdX = 0.0f;   // курс (Axis::x → pidAlfa → GSP yaw)
        float kpY = 0.0f, kdY = 0.0f;   // тангаж (Axis::y → pidBetta → GSP pitch)
        // Полоса замораживания интеграла в SETPOS, °. 0 — прежнее поведение
        // (интеграл копит при застывшей ошибке). Задаётся хендлером
        // из StepMetrics::kBandDeg — усиления при этом НЕ меняются.
        float integralBandDeg = 0.0f;
        // Калибровочный дрейф-биас (°/с), который хендлер уже добавлял бы
        // в onTrackerSpeed(). В SETPOS он подмешивается ВНУТРИ команды
        // (SETTLE/Hold), чтобы не было второго контура и двойной компенсации;
        // вызовы без этих полей получают 0/0 и работают байт-в-байт.
        float driftBiasYawDegS = 0.0f, driftBiasPitchDegS = 0.0f;
        // Защита от реверса команды внутри полосы 0.4° — только для
        // production SETPOS; host-харнессы получают false и прежнее поведение.
        bool enableReverseGuard = false;
        // Режим демпфирования ПО ИЗМЕРЕНИЮ (скорости факта) в GENERAL
        // error-based контуре (AUTOTUNE + SETPOS). Часть результата автотюнера
        // (AutotuneResult::useVelocityDamping / Autotune.UseVelocityDamping),
        // чтобы выбранная пара Kp/Kd и сам режим не расходились между
        // сценариями автонастройки и последующим SETPOS. По умолчанию ВКЛЮЧЁН.
        bool  useVelocityDamping = true;
        bool  valid = false;
    };
    void stepWithError(float errYaw, float errPitch, float dtMs,
                       bool suppressFf = true,
                       // SETPOS: аналитическая скорость ВИРТУАЛЬНОЙ уставки
                       // S-профиля, °/с. Добавляется к команде ПОСЛЕ slew
                       // лимитера (профиль уже jerk-limited). По умолчанию 0 —
                       // автотюнер/старые вызовы работают байт-в-байт.
                       float feedYawDegS = 0.0f, float feedPitchDegS = 0.0f,
                       const ErrorStepGains *gains = nullptr,
                       // ══ Кросс-связь (Koren), НОВЫЕ НЕОБЯЗАТЕЛЬНЫЕ аргументы
                       //    в конце: все старые вызовы получают 0/0 и работают
                       //    байт-в-байт. ЗДЕСЬ ПЕРЕДАЁТСЯ УЖЕ C·e_c (°/с):
                       //    знак и коэффициент связи (C ≤ 0.2·k_n) задаёт
                       //    ВЫЗЫВАЮЩИЙ КОД, адаптер только фильтрует и
                       //    защищает от нефинита. В HoldPos вызывающий код
                       //    обязан передать 0/0. Поправка НЕ добавляется в
                       //    ошибку (её продифференцировал бы оценщик скорости
                       //    v = Δerr/dt + v_ref и ударил по Kv), а вводится
                       //    на уровне скорости после PID/D/демпфирования,
                       //    ДО slew-лимитера.
                       float ccYaw = 0.0f, float ccPitch = 0.0f,
                       // ══ НОВЫЕ аргументы (только для общего эталона H) ═══════════════
                       //    УЖЕ ПРОИНТЕГРИРОВАННАЯ поперечная поправка в ЭТАЛОН, °.
                       //    Добавляется к y_ref ДО расчёта ошибки; НЕ подмешивается в
                       //    сигнал ошибки и НЕ дифференцируется оценщиком скорости.
                       //    Старые ccYaw/ccPitch сохраняются как fallback: если
                       //    crossRef не задан, адаптер интегрирует cc сам (мёртвая
                       //    зона кванта + anti-windup). Вызовы без новых аргументов
                       //    получают 0/0 и работают байт-в-байт прежним путём.
                       float ccRefYaw = 0.0f, float ccRefPitch = 0.0f,
                       float ffOffsetScale = 1.0f);
    void setNewKoefs(ChannelsPidMultiplexors multiplexor);
    void setSpeedSink(ITrackerSpeedSink *sink);   // приёмник скоростей (вместо std::function)
    // Предел СКОРОСТИ изменения команды в °/с (1..200, аппаратный потолок
    // ГСП 30 °/с). При шаге 20 мс это 0.5°/такт для 10 °/с и 0.6°/такт
    // для 30 °/с; лимитер сам масштабирует предел на фактический dt.
    void setSlewLimit(float limit);
    void setUseTrackLeadBrake(bool use) { m_useTrackLeadBrake = use; }
    void setUseGainSched(bool use) { m_useGainSched = use; }
    void setUseFastBrake(bool use) { m_useFastBrake = use; }
    void setUseLossDrift(bool use) { m_useLossDrift = use; }
    void setLossDrift(float yaw, float pitch) { m_lossDriftYaw = yaw; m_lossDriftPitch = pitch; }
    bool useTrackLeadBrake() const { return m_useTrackLeadBrake; }

    // Внутренняя диагностика контура (для RESERV3 телеметрии).
    struct InternalDiag {
        float errYaw = 0, errPitch = 0;      // отфильтрованная ошибка адаптера
        float rawYaw = 0, rawPitch = 0;      // сырая dist*FOV
        float pidYaw = 0, pidPitch = 0;      // выход ПИД до лимитера
        float slewYaw = 0, slewPitch = 0;    // после лимитера, до инверсии
        float velYaw = 0, velPitch = 0;      // оценка скорости
        uint32_t steps = 0, fresh = 0, extrapolate = 0;
    };
    InternalDiag diag() const { return m_diag; }

    // ── Экспериментальные режимы (все выключены по умолчанию) ──────────────
    // Флаги приходят из SettingsManager::trackerCtl через GyroPlatformHandler.
    void setUseDtPid(bool use);
    void setUseDt(bool use) { setUseDtPid(use); }  // алиас, совместимый с хендлером
    void setUseVelocityFF(bool use);
    void setUseTwoDof(bool use);
    // Хендлер вызывает сеттер, если флаг Event_Driven_Step включён. Само
    // поведение шага определяется флагами ниже; метод лишь запоминает режим.
    void setEventDrivenStep(bool use) { m_eventDrivenStep = use; }

    // ═══ Общий дискретный эталон H(s)=1/(τ_H s+1) + 2-DOF ════════════════════
    // ПО УМОЛЧАНИЮ ВКЛЮЧЁН, но ДЕЙСТВУЕТ ТОЛЬКО на SETPOS-шаге
    // (gains != nullptr): кадровый трекинг и автотюнер (gains == nullptr),
    // а также явный setUseReferenceModel(false) работают байт-в-байт прежним
    // путём (никаких новых состояний/Clock/сумм). Отключение — через сеттер.
    void setUseReferenceModel(bool use);
    bool useReferenceModel() const { return m_useReferenceModel; }
    // τ_H эталона, с. Полоса эталона ≤ полосы медленной оси, без резонанса.
    // Значение по умолчанию 0.06 с (лучший PC-прогон); защита от
    // нефинита/выбросов внутри.
    void setReferenceTau(float tauS);
    float referenceTau() const;
    // Мёртвая зона поперечной ошибки e_n, °: |e_n| < q замораживает
    // fallback-интегратор кросс-поправки (квант измерения). По умолч. 0.002°.
    void setCrossQuantum(float qDeg);
    float crossQuantum() const;

    // ═══ Смит-предиктор хвоста (default ON, только SETPOS без эталона H) ═════
    // Работает на том же SETPOS-шаге (gains != nullptr), когда общий эталон H
    // выключен: подменяет задержанное измерение оценкой беззадержанного
    // состояния по известной модели G(0)=2, τ=0.06, задержке 5 тактов и
    // известной команде u. Диагностику/калибровку/пороги не трогает.
    void setUseSmithTail(bool use);
    bool useSmithTail() const { return m_useSmithTail; }

    // ═══ Обход нового маршрута (config: SetPos.Use_Legacy_PID) ═══════════════
    // true → SETPOS-шаг (gains != nullptr) идёт через обычный трёхкомпонентный
    // P+I+D из HEAD: без эталона, FF, Смит-предиктора,conditional integration,
    // демпфирования по скорости и кросс-поправки. Новый код остаётся в месте
    // и включается обратно простым сбросом флага. Кадровый трекинг и AUTOTUNE
    // (gains == nullptr) не затрагиваются. Дефолт false.
    void setUseLegacyPid(bool use) { m_useLegacyPid = use; }
    bool useLegacyPid() const { return m_useLegacyPid; }
    // SetPos.Use_Smooth_Ref2: эталон 2-го порядка (по умолчанию выключен).
    void setUseSmoothRef2(bool use) { m_useSmoothRef2 = use; }
    bool useSmoothRef2() const { return m_useSmoothRef2; }

    bool useDtPid() const { return m_useDtPid; }
    bool useVelocityFF() const { return m_useVelocityFF; }
    bool useTwoDof() const { return m_useTwoDof; }
    // Наблюдаемость оценки скорости для диагностики/тестов (°/с).
    float estimatedVelocityX() const { return m_velX.v; }
    float estimatedVelocityY() const { return m_velY.v; }

    void setDt(float dtS);                 // шаг контура, с (по умолч. 0.02)
    void setKff(float kff);                // lead-feedforward (по умолч. 1.0)
    void setTLead(float leadS);            // время опережения, с (0.05…0.1,default 0.08)
    void setVelocityAlpha(float alpha);    // вес нового значения в фильтре v̂

    // ── Структурное демпфирование вертикали (Axis::y / тангаж, камеры) ──────
    // Задаёт СУММАРНОЕ время velocity-обратной связи Kv = Kp·Td в SETPOS.
    // Уже работающий Kv (0.75·Kp·dt + опция AUTOTUNE) учитывается, поэтому
    // один и тот же контур не демпфируется дважды. Недостаток до целевого Td
    // подаётся сглаженным членом ПО ИЗМЕРЕНИЮ: u += Kp·(Td−Td_old)·v̂.
    // Td имеет размер времени, поэтому это НЕ «новый ручной Kp/Kd»: это
    // недостающий механический демпфер, выраженный через работающий контур.
    void setVelocityDampingTds(float yawTdS, float pitchTdS);
    float velocityDampingTdYaw() const { return m_targetTdYaw; }
    float velocityDampingTdPitch() const { return m_targetTdPitch; }

    // ═══ Служебный возврат в ноль (HOME_ZERO) ═══════════════════════════════
    // Хендлер включает этот режим на время applyFastZeroGains() и снимает в
    // restoreFastZeroGains(). ПО УМОЛЧАНИЮ ВЫКЛЮЧЕН: обычный SETPOS/HOLDPOS
    // и кадровый трекинг работают байт-в-байт прежним путём (slowdown и
    // bumpless-сброс FF сохранены). В режиме возврата в ноль:
    //   • stale-флаги prepareScore из снятого трекера НЕ гасят команду;
    //   • мигание vp профиля НЕ обнуляет slew-лимитер тангажа.
    void setFastZeroReturn(bool enable) { m_fastZeroReturn = enable; }
    bool fastZeroReturn() const { return m_fastZeroReturn; }

    // Шаг с известным межкадровым временем (мс). При выключенном
    // Use_Velocity_FF полностью эквивалентен step() (гейт newVal* не тронут).
    void stepWithPrediction(float dtMs);

private:
    // Состояние α–β оценки угла/скорости по одной оси (углы в градусах).
    struct VelocityState
    {
        float err{0.0f};       // последнее сырое значение ошибки, °
        float v{0.0f};         // оценка скорости, °/с
        bool init{false};
    };

    void legacyStep();                     // точная старая логика step()
    void applyExperimentalFlags();         // передача флагов в PID-ы

    // ═══ Кросс-связь (Koren): notch-фильтр поправки по скорости ═════════════
    // H(z) = k·(1 − 2cos(ω0·dt)·z⁻¹ + z⁻²)
    //             / (1 − 2r·cos(ω0·dt)·z⁻¹ + r²·z⁻²)
    // ω0 = 2π·12.5 рад/с (мода закреплённой оптики), r = exp(−ζ·ω0·dt),
    // ζ = 0.7; k нормирует DC-усиление в 1. Нуль точно на 12.5 Гц, поэтому
    //structural-мода не усиливает поправку. Состояние живёт между тактами;
    // при cc==0 фильтр НЕ вызывается — старые контуры не меняются ни битом.
    struct CcNotch
    {
        float dt{0.0f};
        float b0{1.0f}, b1{0.0f}, b2{0.0f}, a1{0.0f}, a2{0.0f};
        float x1{0.0f}, x2{0.0f}, y1{0.0f}, y2{0.0f};
        void reset();
        void design(float dtS);
        float update(float x, float dtS);
    };

private:
    // структура с информацией о рамке трекера
    struct trackerFrame
    {
        float sizeX{0.0f};
        float sizeY{0.0f};
        float area{0.00f};
        float distX{0.0f};      // преобразованный: центр рамки от центра кадра
        float distY{0.0f};
        float rawDistX{0.0f};   // исходный вход (левый верхний, [0;1]) — для детекта изменений
        float rawDistY{0.0f};
        float distTotal{0.0f};
        bool newValSize{false};
        bool newValDist{false};
    };
    // структура с информацией о FOV
    struct FOV
    {
        float x{10};
        float y{10};
        bool newVal{true};
    };
    // ошибки по углу тангажа и курса (рассогласование между центро рамки трекера и центром кадра)
    struct anglesErrors
    {
        float betta{0.f}; // угол тангажа
        float alfa{0.f};  // угол курса
    };

    // ═══ Общий эталон H + 2-DOF: состояние одного SETPOS-контура ═══════════
    // H(z): y_H[k] = y_H[k−1] + α·(y_raw[k] − y_H[k−1]), α=dt/(τ_H+dt).
    // Адаптер получает на вход УЖЕ ошибку err = y_meas − y_ref и аналитическую
    // скорость уставки feed = dy_ref/dt, но НЕ абсолютную уставку. Поэтому
    // y_raw восстанавливается инкрементально (∫feed·dt): в разности
    // y_raw − y_ref(t−τ) произвольная константа сокращается, абсолютная
    // уставка адаптеру не нужна.
    struct RefModelState
    {
        static constexpr float kTauHDefault   = 0.06f;  // с, лучший PC-прогон (τ_plant=0.06 с)
        static constexpr float kTauPlant      = 0.10f;  // с, объект для FF
        static constexpr float kQuantumDeg    = 0.002f; // °, квант e_n
        static constexpr float kCrossLimDeg   = 2.0f;   // °, anti-windup поправки
        static constexpr int   kDelayTicks    = 5;      // тактов (100 мс при 20 мс)

        float tauH{kTauHDefault};
        float quantumDeg{kQuantumDeg};
        float rawX{0.0f}, rawZ{0.0f};     // инкремент уставки (∫feed dt), °
        // Два каскада 1-го порядка = критически демпфированный эталон 2-го
        // порядка (ζ≈1): ускорение непрерывно на входе в торможение, поэтому
        // FF не бьётся в slew. Скорость берётся из того же эталона.
        float midX{0.0f}, midZ{0.0f};
        float filtX{0.0f}, filtZ{0.0f};   // сглаженный H-эталон, °
        float prevFiltX{0.0f}, prevFiltZ{0.0f};
        float filtVX{0.0f}, filtVZ{0.0f}; // скорость эталона, °/с
        float crossX{0.0f}, crossZ{0.0f}; // поправка В ЭТАЛОН (не в ошибку!), °
        float delayX[kDelayTicks]{};      // кольцевой буфер эталона
        float delayZ[kDelayTicks]{};
        int   head{0}, filled{0};
        bool  init{false};

        void reset();
        // Возвращает (err + y_raw − y_ref(t−τ)) и FF 2-DOF; error в °, ff в °/с.
        anglesErrors update(float errX, float errZ,
                            float feedX, float feedZ,
                            float ccX, float ccZ,
                            float crossRefX, float crossRefZ,
                            float dtS, float &ffX, float &ffZ,
                            bool useSmoothRef2 = false, float ffOffsetScale = 1.0f);
    };

    // ═══ Смит-предиктор ХВОСТА: оценка НЕЗАДЕРЖАНного состояния по известной
    // модели ГСП и известной команде u (эталон H в калибровке НЕ меняется) ═════
    // Модель скорости: v = G(0)·u, first-order τ (forward Euler). Задержка
    // обратной связи — 5 тактов кольцевого буфера интеграла скорости.
    //   θ̂(t) − θ(t−L) = ∫_{t−L}^{t} v(τ)dτ  →  e_ctrl = e + (θ̂−θ(t−L)).
    // Поправка срезается ФНЧ (срез высоких частот), чтобы квант телеметрии
    // и резонанс закреплённой оптики не усиливались в команду. Диагностическая
    // ошибка и оценщик скорости эту поправку НЕ видят (приходят с original err).
    struct SmithTailState
    {
        static constexpr int    kDelayTicks = 5;      // тактов (100 мс при 20 мс)
        static constexpr float  kG0         = 2.0f;   // DC-усиление ГСП по скорости
        static constexpr float  kTauS       = 0.06f;  // τ модели, с
        static constexpr float  kCorrTauS   = 0.03f;  // срез ВЧ в поправке, с
        static constexpr float  kCorrGain   = 0.4f;   // доля компенсации задержки
        static constexpr float  kCorrLimDeg = 5.0f;   // anti-windup поправки, °

        float velX{0.0f}, velZ{0.0f};       // оценённая моделью скорость, °/с
        float integX{0.0f}, integZ{0.0f};   // ∫v dt = приращение угла, °
        float ringX[kDelayTicks]{};
        float ringZ[kDelayTicks]{};
        int   head{0}, filled{0};
        float corrX{0.0f}, corrZ{0.0f};     // сглаженная поправка, °
        bool  init{false};

        void reset();
        // uX/uZ — последняя РЕАЛЬНО выданная команда ГСП (°/с), dtS — шаг (с).
        // Возвращает поправку к ошибке (°), добавляемую только в УПРАВЛЕНИЕ.
        void update(float uX, float uZ, float dtS, float &corrX, float &corrZ);
    };

private:
    void setCurFOV(float v_xFov, float v_yFOV);
    void setCurTrackerFrameSize(float sizeX, float sizeY);
    void setCurTrackerFrameDist(float distX, float distY);
    // Пересчёт производных distX/distY/distTotal из сырых координат и размера.
    void recalcFrameDist();
    void interpolateAndpreparePIDKoefs();
    anglesErrors rawAngles() const;        // ошибка из сырых dist*FOV (без α-фильтра)
    void updateVelocity(const anglesErrors &raw, float dtS);
    // diagErr / observerErr — НОВЫЕ необязательные указатели (по умолчанию nullptr).
    // diagErr    — подмена ТОЛЬКО диагностики m_diag: метрики видят исходную
    //             ошибку вызова, даже когда в PID ушла ошибка эталона H.
    // observerErr — подмена ошибки для оценщика скорости v=Δerr/dt+v_ref,
    //             чтобы добавка эталона не была продифференцирована в Kv.
    // Все старые вызовы передают nullptr → байт-в-байт прежний путь.
    void sendControl(const anglesErrors &err, float dtS,
                     const ErrorStepGains *gains = nullptr,
                     const anglesErrors *diagErr = nullptr,
                     const anglesErrors *observerErr = nullptr);
    // Точная копия отправителя из HEAD — обычный P+I+D без нового маршрута.
    void sendControlLegacy(const anglesErrors &err, float dtS,
                           const ErrorStepGains *gains);
    void send_speed_to_gsp(float pitch, float yaw);
    void send_tracking_loss_to_gsp();      // честный ноль, минуя onTrackerSpeed()

    PIDRegulator m_pidAlfa;
    PIDRegulator m_pidBetta;
    std::unique_ptr<SlewRateLimiter> m_slewRateLimitterAlfa;
    std::unique_ptr<SlewRateLimiter> m_slewRateLimitterBetta;
    FOV m_FOVCur;
    SimpleExponentialFilter m_expFiltBetta;
    SimpleExponentialFilter m_expFiltAlfa;
    trackerFrame m_trackerFrameCur;
    anglesErrors m_angErrors;
    ChannelsPidMultiplexors m_pidKoefs;
    // Уже интерполированные по FOV коэффициенты (используются и в обычном
    // контуре, и как база для масштабирования в slowdown-ветке step()).
    BasePid m_interpPidK[int(Axis::counterAxis)];
    bool tracking = {false};
    // Первый кадр потери: шаг/экстраполяция запрещены до нового кадра.
    bool m_lossMuted = {false};
    float m_k_pd_fov_x{1};
    float m_k_pd_fov_y{1};
    float m_k_lim_fov_x{1};
    float m_k_lim_fov_y{1};
    float m_trackerPrepareScoreNorm = {0.0f};
    bool m_enableSlowdownByPrepareScore = {false};
    Channel m_curChannel{Channel::TV};
    ITrackerSpeedSink *m_pSpeedSink{nullptr};

    // ── Состояние экспериментальных режимов (все по умолчанию выключены) ──
    bool m_useDtPid{false};
    bool m_useVelocityFF{false};
    bool m_useTwoDof{false};
    bool m_eventDrivenStep{false};
    float m_dtS{0.02f};        // с, базовый шаг Step_MS=20
    float m_kff{1.0f};
    // Ускорение реакции на малые/постепенные изменения цели:
    // lead 0.08→0.10 с, вес скорости 0.5→0.8 — оценка v̂ сходится за 1–2 кадра
    // вместо 3–4, поэтому не ждём несколько тактов перед сдвигом ГСП.
    float m_tLead{0.04f};      // с, время опережения feedforward
    float m_alphaV{0.15f};      // вес нового значения в фильтре скорости
    bool m_fastZeroReturn{false}; // только HOME_ZERO/Return-to-zero (см. сеттер выше)
    VelocityState m_velX;      // alfa (yaw)
    VelocityState m_velY;      // betta (pitch)
    SimpleExponentialFilter m_velFiltX;
    SimpleExponentialFilter m_velFiltY;
    float m_tSinceMeasS{0.0f}; // время с последнего свежего кадра
    // DC-усиление ГСП ПО СКОРОСТИ, измерено из STATUS (не «подогнано»):
    // angle += (m_vy + m_xr)·dt, оба состояния приводятся одной командой ⇒
    // v_факта ≈ kPlantVelocityGain · cmd в установившемся режиме.
    // Значит профильная уставка enters command КАК v_target / G(0): без
    // деления быстрая ось идёт ≈2·v и опережает медленную на 8–9° (98%
    // maxPerpDev). Мягкий FF (α=0.35) и bumpless-сброс не меняются.
    static constexpr float kPlantVelocityGain = 2.0f;
    // Feedforward по скорости виртуальной уставки SETPOS (только на время
    // одного stepWithError(); сбрасывается сразу после sendControl()).
    float m_profileFeedYaw = 0.0f, m_profileFeedPitch = 0.0f;
    bool  m_feedActiveYaw = false, m_feedActivePitch = false; // снятие FF → HoldPos
    // Кросс-связь: уже УМНОЖЕННАЯ вызывающим кодом поправка C·e_c (°/с).
    // Живёт один такт (аналог m_profileFeed*), в ошибку НЕ подмешивается.
    float m_ccX = 0.0f, m_ccZ = 0.0f;
    CcNotch m_notchX, m_notchZ;   // подавление моды 12.5 Гц перед slew

    // ── SETPOS: демпфирование по СКОРОСТИ ФАКТА (только виртуальный контур) ──
    // Сигнал ошибки в SETPOS — это (факт − виртуальная уставка), а адаптер
    // получает её с дискретным шагом. Производная ошибки плюс известная
    // скорость уставки даёт оценку скорости САМОЙ платформы:
    //     v_факта = d(err)/dt + v_уставки.
    // Legacy-дифференциал (err−prev)*Kd при Kd=0 даёт пренебрежимо малую
    // поправку: при dt=20 мс его вклад в °/с в ~50 раз меньше Kp·err,
    // поэтому на больших ходах со 100-мс задержкой контур выходит в предельный цикл.
    // Ниже — тот же D-член, пересчитанный в °/с: Kv = 0.75·Kp·dt (unit-gain D),
    // плюс FF уставки, сглаженный задержкой ~1.5 такта (возраст замера в STATUS).
    bool  m_setposVirtual = false;
    float m_prevSetposErrX = 0.0f, m_prevSetposErrZ = 0.0f;
    float m_ffFilteredX = 0.0f, m_ffFilteredZ = 0.0f;
    // Целевое СУММАРНОЕ время Kv/Kp в SETPOS: у тангажа больше из-за массы
    // камер и отсутствия демпфера (Td ≈ задержке одного STATUS-кадра).
    // Курс оставляем с уже работавшим Kv (0): лишнее демпфирование курса
    // сдвигает его дрейф за контракт 0.1 °/с при задержке STATUS.
    float m_targetTdYaw = 0.0f, m_targetTdPitch = 0.10f;
    // Адаптивно сглаженная скорость факта (derivative-on-measurement) для
    // структурного демпфирования. Не использует m_velX/m_velY (это FF трекера).
    float m_dampVelYaw = 0.0f, m_dampVelPitch = 0.0f;

    // ── Общий эталон H + 2-DOF (default ON, только SETPOS) ─────────────────
    bool m_useReferenceModel{true};
    bool m_refModelActive{false};          // выставляется на один stepWithError
    RefModelState m_refModel;
    // FF 2-DOF на один такт: (dy_ref/dt·τ_plant + y_ref_offset)/G(0).
    float m_refFfX = 0.0f, m_refFfZ = 0.0f;
    // Смит-предиктор хвоста + последняя выданная команда (°/с). Команда —
    // известный u модели; хранится с предыдущего такта (причинность).
    bool  m_useSmithTail{true};
    // SetPos.Use_Legacy_PID: обход нового SETPOS-маршрута без его удаления.
    bool  m_useLegacyPid{false};
    bool  m_useSmoothRef2{false};
    bool  m_useTrackLeadBrake{false};
    bool  m_useGainSched{false};
    bool  m_useFastBrake{false};
    bool  m_useLossDrift{false};
    float m_lossDriftYaw{0.0f}, m_lossDriftPitch{0.0f};
    float m_slewRate{10.0f};
    SmithTailState m_smith;
    float m_lastCmdYaw = 0.0f, m_lastCmdPitch = 0.0f;
    // SETPOS: знак ПОСЛЕДНЕЙ выданной команды для запрета реверса внутри
    // полосы сходимости (|err| < integralBandDeg). Мёртвая зона знака —
    // та же, что у метрики cmdFlip (0.05 °/с), порог НЕ поднимается.
    float m_lastSetposCmdYaw = 0.0f, m_lastSetposCmdPitch = 0.0f;

    std::chrono::steady_clock::time_point m_lastControlTime{};
    bool m_lastControlTimeValid{false};
    InternalDiag m_diag;
};

#endif // ADAPTIVETRACKERCONTROLLER_H//
