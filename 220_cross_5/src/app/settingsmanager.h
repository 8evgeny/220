#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QVariant>
#include <QMetaType>
#include <QList>
#include <QPair>
#include <qsettings.h>

// Мост конфиг → PositionController (1.2). Заголовок содержит только POD-структуры.
#include "gpf/position_controller.h"
// Дефолты пределов виртуального S-профиля (1.1) берём из самого профиля,
// чтобы config и MotionProfile не расходились при правке одного из них.
#include "gpf/motion_profile.h"
#include "gpf/platform_identifier.h"

#include <cmath>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

// ═══════════════════════════════════════════════════════════════════
//  Единая нормализация углов на ГРАНИЦЕ вывода.
//  Telemetry.Angle_Mode=unsigned → [0; 360), signed → [-180; 180).
//  Вызывается ТОЛЬКО перед телеметрией/логом/отображением команды.
//  Внутренние вычисления (разности углов, кратчайший путь, ошибки PID)
//  остаются знаковыми — здесь ничего не клипуется и не меняется знак.
//  Одно преобразование на значение: повторный вызов идемпотентен.
// ═══════════════════════════════════════════════════════════════════
namespace GoenAngle {

// Приведение к беззнаковому углу [0; 360) — циклическое, без клипа:
// -1.3° → 358.7°, 360° → 0°.
inline double lon180_to_360(double lon)
{
    if (!std::isfinite(lon)) return lon;   // нефинитные значения отбрасывает вызывающий
    double r = std::fmod(lon, 360.0);
    if (r < 0.0) r += 360.0;               // fmod может вернуть отрицательное
    if (r >= 360.0) r = 0.0;               // страховка от границы
    return r;
}

// Приведение к знаковому углу [-180; 180) — тоже циклическое:
// 279° → -81°, 181° → -179°. Прежнее поведение signed-режима сохранено.
inline double lon360_to_180(double lon)
{
    if (!std::isfinite(lon)) return lon;
    double r = std::fmod(lon + 180.0, 360.0);
    if (r < 0.0) r += 360.0;
    return r - 180.0;
}

// Единая точка выбора формата (Telemetry.Angle_Mode).
inline double forMode(double deg, bool unsignedMode)
{
    return unsignedMode ? lon180_to_360(deg) : lon360_to_180(deg);
}

} // namespace GoenAngle

// Неполный тип: SettingsManager хранит только результат автонастройки, а не сам
// Autotuner. Полное определение подключается в settingsmanager.cpp.
struct AutotuneResult;


class SettingsManager: public QObject
{
public:
    // --- TrackerControl (vdb_vrt_tracker_adapter) ---
    // Коэффициенты PID-мультиплексора адаптера трекера. Индексы:
    //   Channel[0]=TV (0x80), Channel[1]=TPV/IR (0x81)
    //   Axis[0]=X (yaw),  Axis[1]=Y (pitch)
    struct PidAxisCfg {
        float Kp;
        float Ki;
        float Kd;
        float ILim;
        float OutLim;
    };
    struct FovPointCfg {
        float FovVal;     // опорная точка FOV, град
        float kKp;
        float kKi;
        float kKd;
        float kKiLim;
    };
    // ── Преобразование оси КОМАНДА → PID (исполнитель 1.2) ──────────────
    // Ключи: TrackerControl.<TV|TPV>.<X|Y>.{Scale,Invert,MinDeg,MaxDeg,Forbidden_Zones}.
    // Дефолты: scale=1, invert=false, зон нет; пределы ЗАВИСЯТ ОТ ОСИ —
    // X (курс, без остановов) [-359;+359] (совпадает с 0x3C),
    // Y/Z (тангаж, с остановами) [-90;+90]. Явные ключи конфига перекрывают
    // дефолты (обратная совместимость).
    // Forbidden_Zones — строка "lo1:hi1;lo2:hi2" в ГРАДУСАХ PID, разбирается
    // защитно (невалидные токены отбрасываются), нормализованное значение
    // сохраняется обратно в конфиг.
    //
    // ВНИМАНИЕ: это КОНФИГ-ONLY параметры. AUTOTRACK-пакет остаётся ровно
    // 136 байт, version=2: свободного места под scale/invert/пределы/зоны
    // НЕТ, поэтому по проводу (0x36/0x37) они не передаются. Для применения
    // вызвать m_posYaw.setTransform(SettingsManager::axisTransformFromCfg(...))
    // (и m_posPitch...) после loadSettings()/при применении параметров.
    struct AxisTransformCfg {
        float   scale = 1.0f;
        bool    invert = false;
        float   minDeg = -90.0f;
        float   maxDeg =  90.0f;
        QString forbiddenZones;                     // строка для конфига (может быть пустой)
        QList<QPair<float, float>> forbiddenRanges; // разобранные зоны lo<=hi
    };
    struct ChannelCtlCfg {
        PidAxisCfg  Axis[2];
        FovPointCfg Wide;
        FovPointCfg Tele;
        AxisTransformCfg Transform[2];   // [0]=X/yaw, [1]=Y/pitch
    };
    struct TrackerCtlCfg {
        bool          useAdapter;   // true — новый адаптер, false — старый Pid-контур
        qint32        stepMs;       // период step() таймера, мс (часть tuning PID — без dt)
        // Период такта автонастройки (Autotune_Period_MS), мс. По умолчанию 20 —
        // прежнее поведение; допуск 5..100. Применяется в startAutoTune() через
        // GyroPlatformHandler::setAutotunePeriodMs().
        int           autotunePeriodMs = 20;
        qint32        trackerFps;   // 0 — частота камеры (native), >0 — videorate в ветке трекера.
                                  // Период опроса рамки выводится отсюда же.
        // --- Экспериментальные режимы скорости/точности реакции ---
        // Все флаги по умолчанию false — поведение демона остаётся прежним.
        // Смысл и ожидаемый эффект — в CONTROL_IMPROVEMENT_PLAN.md.
        bool          useDtPid;         // Use_Dt_PID: dt в I/D + фильтр D + conditional integration.
                                        // Убирает чувствительность контура к Step_MS.
        bool          useVelocityFF;    // Use_Velocity_FF: α–β оценка скорости + lead-feedforward.
        bool          useTwoDof;        // Use_TwoDOF: 2-DOF PID (P по ошибке, D по измерению).
        bool          eventDrivenStep;  // Event_Driven_Step: прямой step() по новой рамке + экстраполяция.
                                        // Включать только вместе с useDtPid (иначе ломает Ki/Kd без dt).
        qint32        pollFastMs;       // Poll_Fast_MS: период быстрого опроса координат, мс (2..100).
                                        // 10 — текущий период; 2 — быстрый режим.
        // Slew_Limit: максимальный прирост скорости ГСП за один шаг контура, °/с.
        // 10 — старое захардкоженное значение; 30 — резкая реакция, 100 — почти без ограничения.
        float         slewLimit;
        // TrackerControl.Use_Track_Lead_Brake: в активном слежении вычитать
        // пройденный путь из смещения рамки и ограничивать запрос скорости
        // тормозной огибающей. По умолчанию выключено (старый путь).
        bool          useTrackLeadBrake = false;
        // TrackerControl.Use_Gain_Sched: чем ближе к центру, тем выше Kp/Ki
        // и потолок интеграла; на больших шагах усиление снижено.
        bool          useGainSched = false;
        // TrackerControl.Use_Fast_Brake: при подходе к центру разрешить
        // быстрый сброс накопленной скорости сближения (без медленной рампы).
        bool          useFastBrake = false;
        bool          useLossDrift = false;
        // TrackerControl.Use_Hold_Deadband: мягкий deadband по пиксельной
        // ошибке рамки в кадровом слежении (только реальный кадр, не SETPOS/
        // автотюнер/идентификатор). false — прежний путь байт-в-байт.
        bool          useHoldDeadband = false;
        // TrackerControl.Hold_Deadband_Px: полуширина пояса подавления шума
        // квантования рамки, px; допуск 0..100, по умолчанию 10.
        qint32        holdDeadbandPx = 10;
        // Трапецеидальное перемещение через CONTROL_TRACKING ГСП (0x04):
        // команда задаёт рассогласование и ограничения ускорения, привод
        // сам строит профиль разгон→ровный→торможение.
        // Диагональные сценарии автотюнера: обе оси одновременно (+D,+D)→0→(−D,−D)→0.
        bool          diagonalAutotune;
        bool          useTrapezoid;
        float         trapAccelYaw;     // °/с²
        float         trapAccelPitch;   // °/с²

        ChannelCtlCfg Channel[2];
    };

    // ── SetPos (1.1): три НЕЗАВИСИМЫЕ ручки виртуального S-профиля ───────
    // Ключи config.ini: SetPos.MaxSpeed / SetPos.MaxAccel / SetPos.MaxJerk.
    // Дефолты = MotionProfileConfig (20 °/s, 200 °/s², 2000 °/s³), т.е. при
    // отсутствии ключей поведение профиля не меняется.
    //
    // СЕМАНТИКА 0x3C: 3-й float команды (jerkScale) масштабирует ТОЛЬКО
    // maxJerk — крутизну ФРОНТА трапеции. Раньше accelScale умножал И
    // maxAccel, И maxJerk (глобальный масштаб времени); теперь заваливание
    // фронта не трогает пределы скорости/ускорения.
    //
    // ВАЖНО: это КОНФИГ-ONLY параметры. AUTOTRACK-пакет остаётся ровно
    // 136 байт / version 2, по проводу (0x36/0x37) ключи НЕ передаются.
    // Применяются в GyroPlatformHandler::setPosition() при каждом SETPOS.
    struct SetPosCfg {
        float maxSpeed = MotionProfileConfig{}.maxSpeed;   // °/s
        float maxAccel = MotionProfileConfig{}.maxAccel;   // °/s²
        float maxJerk  = MotionProfileConfig{}.maxJerk;    // °/s³
        // SetPos.Use_Legacy_PID — обход НОВОГО маршрута управления (2-DOF,
        // эталон, FF G(0)=2, Смит-предиктор, демпфирование по скорости,
        // кросс-поправка, двухфазный доезд). true → SETPOS идёт через обычный
        // трёхкомпонентный P+I+D с конфигными TV.* усилиями, как в HEAD.
        // Дефолт false: новый маршрут остаётся включённым по умолчанию.
        bool  useLegacyPid = false;
        // SetPos.Use_Smooth_Ref2: гладкий эталон 2-го порядка и FF из него.
        // По умолчанию выключено (прежний эталон 1-го порядка, зелёные тесты).
        bool  useSmoothRef2 = false;
    };

    // ── AUTOTUNE → SETPOS (config-only, НЕ в AUTOTRACK-пакете) ───────────
    // Устойчивая пара усилений, найденная автонастройкой. Ключи config.ini:
    //   Autotune.KpYaw / Autotune.KdYaw / Autotune.KpPitch / Autotune.KdPitch
    //   Autotune.UseVelocityDamping / Autotune.Valid
    // valid=false (или отсутствие ключей) = «нет сохранённой пары» → SETPOS
    // работает как раньше (конфиг TV.X/Y 5/0.5 и 5/0). Кадровый трекинг
    // НЕ читает эти ключи: он по-прежнему берёт TrackerControl.TV.*.
    // Kp<=0 — НЕ усиление (REJECT-финал автотюнера даёт нулевую пару при
    // valid=true): такая пара отвергается и при чтении, и при записи.
    // Чтение/запись пары НЕ зависят от PlatformModel.Valid: сохранённая пара
    // доступна SETPOS даже когда модель не сертифицирована.
    struct AutotuneGainsCfg {
        float kpYaw = 0.0f, kdYaw = 0.0f;
        float kpPitch = 0.0f, kdPitch = 0.0f;
        // Демпфирование по скорости факта — часть выбранного режима автотюна.
        bool  useVelocityDamping = true;
        // Autotune.Enabled (default true): false запрещает AUTOTUNE_START.
        // Сохранённая пара при этом остаётся доступной SETPOS.
        bool  enabled = true;
        bool  valid = false;
    };

    // ── PLATFORM MODEL → автотюнер (config-only, НЕ в AUTOTRACK-пакете) ────
    // PlatformModel.Valid=false (key absent) ⇒ при старте демона выполняется
    // цикл идентификации; true ⇒ сохранённые параметры загружаются, цикла нет.
    // Key set: PlatformModel.Valid / .Delay_Ms / .Tau_Ms / ... (см. .cpp).
    using PlatformModelCfg = ::PlatformModelCfg;

private:
    QString settings_file_name;

    typedef struct {
        // IP назначения видео (MPEG-TS / RTP / SRT, gst srtsink/udpsink).
        // Старое имя сохранено: Network.IP_HostPC.
        QString ip_host;
        qint32  udp_port_host;

        // IP назначения автономной UDP-телеметрии (25 Гц), Network.IP_Telemetry.
        // Если ключ не задан (старый конфиг) — наследуется ip_host.
        QString ip_telemetry;

        QString ip_dev;
        qint32  udp_port_dev;
        // Отдельный TCP-порт для команд управления/автокалибровки,
        // чтобы не конфликтовать с UDP-портом приёма команд.
        qint32  ctrlAutoCalibPort;
        qint32  mpeg_ts_port;

        bool    mpeg_ts_en;
        bool    mpeg_ts_telemetry_en;
        // Режим автономной UDP-телеметрии (25 Гц, udp_service_pack):
        //   "false"     — выключена (KLV в MPEG-TS),
        //   "true"      — обычный unicast на Network.IP_Telemetry (текущая реализация),
        //   "multicast" — multicast на Network.IP_Telemetry (должен быть 224.0.0.0/4).
        // Здесь хранится нормализованное значение: false / true / multicast.
        QString udp_telemetry_mode;
        // Период отправки телеметрии и опроса состояния трекера, мс.
        // 40 мс = 25 Гц (старое поведение). Меньше — выше частота контура,
        // но больше сетевой трафик. Диапазон 10..1000 мс.
        qint32  telemetry_period_ms;
        // Периодическая диагностика моста encode→transport ([Bridge]/[Diag] в логах).
        // false — тихо (по умолчанию), true — печатать раз в ~2 с (для отладки).
        bool    mpeg_ts_diag_logs;
        // Плагин видео-энкодера MPEG-TS (MPEG-TS.Encoder_Plugin):
        //   "mpph265enc"  — Rockchip MPP, аппаратный H.265 (по умолчанию, прод);
        //   "x265enc"     — программный H.265 (libgstx265), fallback для QEMU;
        //   "openh264enc" — программный H.264 (libgstopenh264), fallback для QEMU.
        // Значение проходит whitelist при чтении конфига: всё неизвестное
        // нормализуется в "mpph265enc". Имена элементов tv_enc/ir_enc в пайплайне
        // не зависят от плагина — по ним ищутся энкодеры для key unit и диагностики.
        QString mpeg_ts_encoder_plugin;
        // Формат углов в телеметрии: "unsigned" → [0;360), "signed" → [-180;180].
        // Нормализованное значение из Telemetry.Angle_Mode.
        QString telemetry_angle_mode;

        // --- SRT transport (only when mpeg_ts_use_srt == true) ---
        bool    mpeg_ts_use_srt;
        qint32  mpeg_ts_srt_latency_ms;       // 20..5000 ms
        bool    mpeg_ts_srt_tlpktdrop;
        qint32  mpeg_ts_srt_ts_packet_count;  // 1..7, payload = count * 188

        // --- SRT FEC (only when mpeg_ts_use_srt == true) ---
        bool    mpeg_ts_srt_fec_enabled;
        qint32  mpeg_ts_srt_fec_cols;         // 2..255
        qint32  mpeg_ts_srt_fec_rows;         // 1..255
        QString mpeg_ts_srt_fec_layout;       // "staircase" | "even"
        QString mpeg_ts_srt_fec_arq;          // "always" | "onreq" | "never"

        // --- TrackerControl (vdb_vrt_tracker_adapter) ---
        // Типы PidAxisCfg/FovPointCfg/ChannelCtlCfg/TrackerCtlCfg объявлены
        // на уровне класса SettingsManager (public), см. начало файла.
        TrackerCtlCfg trackerCtl;

        // --- SetPos (1.1): независимые пределы S-профиля (config-only) ---
        // Тип SetPosCfg объявлен в public-секции SettingsManager. Дефолты
        // совпадают с MotionProfileConfig; читаются ключами SetPos.* .
        SetPosCfg setPos;

        // --- AUTOTUNE → SETPOS: сохранённая пара усилений (config-only) ---
        // Читается ключами Autotune.* ; по умолчанию valid=false.
        AutotuneGainsCfg autotuneGains;

        // --- PLATFORM MODEL: результат идентификации (config-only) ---
        PlatformModelCfg platformModel;

        // --- Camera watchdog / check ---
        qint32 tv_cam_first_frame_timeout_ms;   // 1000..60000, wait for first TV frame (ms)
        qint32 ir_cam_first_frame_timeout_ms;   // 1000..60000, wait for first IR frame (ms)
        qint32 cam_frame_retry_timeout_ms;      // 500..30000, per-attempt timeout in v4l2ctl check (ms)
        qint32 cam_frame_restart_count;         // 0..10, number of retries before giving up

        // --- TV Cam ---
        QString tv_cam_video_device;
        qint32  tv_cam_width;
        qint32  tv_cam_height;
        qint32  tv_cam_timeout;
        qint32  tv_cam_bpp;
        bool    tv_cam_en;
        bool    tv_cam_flip_180;

        QString tv_cam_uart_port;
        qint32  tv_cam_uart_baudrate;
        QString tv_cam_enc_mode;
        qint32  tv_cam_enc_target_bps;
        qint32  tv_cam_target_fps;
        // Уровни шумоподавления EV9500M, -1 = не отправлять команду при подключении,
        // 0..5 = уровень (0 = выкл, 5 = макс). Package VISCA: 2D в младшем полубайте,
        // 3D в старшем (команда Nr2D3D).
        qint32  tv_cam_2dnr;
        qint32  tv_cam_3dnr;
        // true — при подключении включить Wide-D и проверять NR исходя из этого:
        // по спецификации Wide-D и 3DNR не работают одновременно, поэтому
        // ожидаемый 3DNR level = 0.
        bool    tv_cam_wide_d_en;
        // Отладочный лог [PLATFORM] updateTrackerObject / PID->host setControlSpeed.
        // false — выключен (по умолчанию).
        bool    platform_trace_speed_cmd;

        // --- IR Cam ---
        QString ir_cam_video_device;
        QString ir_cam_isp_video_device;
        qint32  ir_cam_width;
        qint32  ir_cam_height;
        qint32  ir_cam_timeout;
        qint32  ir_cam_bpp;
        bool    ir_cam_en;
        bool    ir_cam_flip_180;
        // Разрешение термостабилизации ИК-камеры (команда на Говин '+' / MINI640_COOLER_ON).
        // false — запрещать включение термостабилизации по команде терминала.
        bool    ir_cam_thermo_en;

        QString ir_cam_uart_port;
        qint32  ir_cam_uart_baudrate;
        qint32  ir_cam_period;
        qint32  ir_cam_exp;
        double  ir_cam_gpol;

        QString ir_cam_enc_mode;
        qint32  ir_cam_enc_target_bps;
        qint32  ir_cam_target_fps;

        // --- IR Lens ---
        QString ir_lens_uart_port;
        qint32  ir_lens_uart_baudrate;

        // --- LDC20I ---
        QString ldc_uart_port;
        qint32  ldc_uart_baudrate;

        // --- GyroPlatform ---
        QString m_gyroPlatform_uartPort;
        bool    m_gyroPlatform_uartDebug;
        quint32 m_gyroPlatform_deviceId;
        bool    m_gyroPlatform_compensateGyroDrift;
        float   m_gyroPlatform_yawGyroDrift;
        float   m_gyroPlatform_pitchGyroDrift;
        float   m_gyroPlatform_zero_x_offset;
        float   m_gyroPlatform_zero_z_offset;
        // Период опроса статуса ГСП (GyroPlatform.Status_Poll_MS), мс.
        // Диапазон 10..1000, по умолчанию 50 мс (20 Гц).
        qint32  m_gyroPlatform_statusPollMs;
        // Таймаут ожидания ответа ГСП (GyroPlatform.Response_Timeout_MS), мс.
        // Диапазон 5..500, по умолчанию 30 мс. Прежний инвариант «меньше периода
        // опроса» ослаблен: допускается до Status_Poll_MS + 20 мс (с warning в
        // [CFG]) — иначе при poll=16 мс на 57-Б STATUS-кадр остаётся слишком
        // узкое окно и пропуск ответа добавляет ~41 мс повтора.
        qint32  m_gyroPlatform_responseTimeoutMs;
        // GyroPlatform.Status_Retry_MS НЕ хранится намеренно: 30 мс повтора
        // захардкожены в DeviceCommunicator::m_attemptTimer. Зарезервировано
        // под будущую правку (см. AUTOTUNE_NEXT_STEPS.md, STATUS timeout experiment).

    } SettingsStore;




public:
    SettingsManager(QString settings_file_name, QObject *parent  = nullptr);
    ~SettingsManager() override;
    void loadSettings();
    void writeAllSettings();
    void writeSetting(const QString &key, const QVariant &variant);
    // Точечная запись параметров автомата сопровождения (без остального конфига).
    void saveAutotrackParams();

    // Сохранить успешно завершённую автонастройку (AutotuneResult.valid) в
    // config.ini ключами Autotune.* . Невалидный/нефинитный результат
    // НЕ пишется и НЕ портит уже сохранённую пару. Отдельно отвергается
    // «валидный результат с нулевой парой» (Kp=0 после REJECT на финале).
    // Запись не зависит от PlatformModel.Valid и идёт через общую
    // асинхронную очередь (тот же путь, что saveGyroDrift/saveAutotrackParams).
    void saveAutotuneResult(const AutotuneResult &result);

    // Сохранить честно измеренную модель платформы ключами PlatformModel.* .
    // Невалидный результат НЕ выставляет PlatformModel.Valid=true и не портит
    // уже сохранённые значения. Запись идёт через общую асинхронную очередь.
    void savePlatformModel(const PlatformIdentifier::Result &result);

    // Чтение рассчитанной модели для тестов/автотюнера:
    //  readPlatformModel()   — снимок уже загруженной в память модели;
    //  loadPlatformModel()   — перечитать с диска (PlatformModel.* и, если
    //                         флаг сброшен, platform_model.json рядом с конфигом).
    // При Valid=false ВСЕ поля остаются fitted/measured=false — подмены нет.
    PlatformModelCfg readPlatformModel() const;
    bool loadPlatformModel(PlatformModelCfg &out) const;

    // Безопасное преобразование конфига в AxisTransform для PositionController.
    // Нефинитные/вырожденные значения заменяются дефолтами (identity, ±359
    // для X / ±90 для Y, нет зон).
    // axis: 0 = X/yaw (без остановов, fallback ±359), 1 = Y/pitch (±90).
    // Аргумент по умолчанию = 1 — старые вызовы сохраняют прежний fallback.
    static AxisTransform axisTransformFromCfg(const AxisTransformCfg &cfg, int axis = 1);

    // Путь к файлу конфига, из которого читаются/пишутся настройки (единый источник).
    // GyroPlatformHandler должен сохранять калибровку ровно сюда, иначе чтение после
    // перезапуска пойдёт из другого файла и значения «скачут».
    QString settingsFilePath() const { return settings_file_name; }

    // Централизованное сохранение дрейфа гироплатформы: пишет Yaw/Pitch/Compensate
    // в файл конфига и синхронизирует settings_store (память не расходится с диском).
    void saveGyroDrift(float yawGyroDrift, float pitchGyroDrift, bool compensate);

    // Сохранение результатов АВТОкалибровки (только Yaw/Pitch) — тем же
    // асинхронным механизмом полей, что и новый ноль ГСП.
    void saveGyroCalibration(float yawDrift, float pitchDrift);

    void saveGspZeroXOffset(float offset);
    void saveGspZeroZOffset(float offset);

    SettingsStore settings_store;

private:
    // ─── Единая асинхронная запись конфига ─────────────────────────
    // ВСЕ изменения конфига (writeSetting, writeAllSettings, saveGyro*,
    // saveGspZero*) идут через одну очередь и один поток сохранения.
    // QSettings для записи НЕ используется: он переписывает файл целиком,
    // теряя комментарии/отступы и превращая ключи с точками в секции.
    // Один пакет SaveReq применяется к файлу за один проход (read → patch →
    // temp → fsync → rename), поэтому writeAllSettings() не делает 100 перезаписей.
    struct SaveReq {
        QList<QPair<QString, QVariant>> items; // key → value (уже уникальные ключи)
    };
    // Состояние очереди живёт отдельно от SettingsManager: деструктор при
    // зависшем fsync может отсоединить поток, и тогда поток всё равно должен
    // иметь валидные mutex/condvar/очередь (иначе use-after-free по `this`).
    struct SaveState {
        std::mutex              mutex;
        std::condition_variable cv;
        std::deque<SaveReq>     queue;
        bool                    stop = false;
        bool                    done = false;
    };
    void enqueueSave(const QString &key, const QVariant &value);
    void enqueueSave(const QList<QPair<QString, QVariant>> &items,
                     bool replaceAll = false);
    void saveThreadFunc(const QString &cfgPath, std::shared_ptr<SaveState> state);

    // Один mutex на всю очередь и все точки входа записи. Физическая запись
    // выполняется единственным потоком сохранения, поэтому команды не ждут
    // fsync: они только коротко блокируются на enqueue().
    std::shared_ptr<SaveState> m_saveState = std::make_shared<SaveState>();
    std::thread                m_saveThread;
};

#endif // SETTINGSMANAGER_H
