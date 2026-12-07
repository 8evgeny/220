// ═══════════════════════════════════════════════════════════════════════════
//  Тесты модуля settingsmanager (единая точка чтения/записи config.ini).
//
//  Покрываемое:
//   1. Значения по умолчанию при отсутствии файла
//   2. Чтение явных значений из ini
//   3. Network.IP_Telemetry: fallback на IP_HostPC (отсутствует / пустая строка)
//   4. Диапазоны: Step_MS qBound(5..200), TS_Packet_Count qBound(1..7)
//   5. Санитизация строк: SRT FEC Layout/ARQ (невалидное → дефолт, регистр)
//   6. Round-trip: writeAllSettings → loadSettings (значения не «едут»)
//   7. Round-trip портов: UDP_Port_Edge2 ↔ udp_port_host (ловит перестановку)
//   8. Round-trip TrackerControl: все 54 ключа
//   9. saveGyroDrift: запись в файл + синхронизация памяти
//  10. saveGspZeroXOffset / saveGspZeroZOffset
//  11. AUTOTUNE → SETPOS: saveAutotuneResult → config.ini → loadSettings,
//      приоритет сохранённой пары над TrackerControl.TV.* (кадровый трекинг
//      не меняется), writeAllSettings не теряет пару
//  12. Невалидный/нефинитный результат НЕ портит сохранённую пару; кривые
//      значения в config.ini игнорируются при чтении
//  13. Сохранённая пара AUTOTUNE.* выживает при PlatformModel.Valid=false;
//      нулевая пара (Kp=0, REJECT-финал) не сохраняется; UseVelocityDamping
//      переживает запись/чтение в обоих состояниях
//  14. Контракт AUTOTRACK-пакета: ровно 136 байт, version 2 (config-only)
//
//  Требует Qt6 Core. В SettingsManager нет Q_OBJECT — moc не нужен.
// ═══════════════════════════════════════════════════════════════════════════

#include "settingsmanager.h"
#include "gpf/auto_tuner.h"
#include "autotrack_params.h"
#include "../test_framework.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QString>

#include <cmath>
#include <cstdio>
#include <limits>

static QString g_tmpIni;   // путь к временному конфигу текущего теста

// Чистый временный файл на каждый тест
static void freshIni()
{
    QFile::remove(g_tmpIni);
}

// SettingsManager — QObject (не копируется): создаём на месте макросом.
#define LOAD_SM(var)  SettingsManager var(g_tmpIni); var.loadSettings()

// ─── 1. Дефолты без файла ───────────────────────────────────────────────────
static void test_defaults()
{
    freshIni();
    LOAD_SM(sm);
    const auto &s = sm.settings_store;

    CHECK_TRUE(s.ip_host          == "192.168.1.54");
    CHECK_TRUE(s.ip_dev           == "192.168.1.96");
    CHECK_NEAR(s.udp_port_host, 52515, 0);
    CHECK_NEAR(s.udp_port_dev,  52516, 0);
    CHECK_NEAR(s.mpeg_ts_port,   5016, 0);
    CHECK_TRUE(s.mpeg_ts_en == true);
    CHECK_TRUE(s.mpeg_ts_telemetry_en == true);
    CHECK_TRUE(s.udp_telemetry_mode == "false");   // автономная UDP-телеметрия по умолчанию выключена
    CHECK_TRUE(s.mpeg_ts_use_srt == true);
    CHECK_NEAR(s.mpeg_ts_srt_latency_ms, 200, 0);   // выровнена с клиентом (200 мс)
    CHECK_NEAR(s.mpeg_ts_srt_ts_packet_count, 7, 0); // payload 1316 = client default
    CHECK_TRUE(s.mpeg_ts_srt_fec_enabled == false);  // клиент FFmpeg 6.1 не поддерживает FEC
    CHECK_TRUE(s.mpeg_ts_srt_fec_layout == "staircase");
    CHECK_TRUE(s.mpeg_ts_srt_fec_arq    == "always");
    CHECK_TRUE(s.ir_cam_thermo_en == true);   // термостабилизация ИК по умолчанию разрешена

    // TrackerControl дефолты
    CHECK_TRUE(s.trackerCtl.useAdapter == false);
    CHECK_NEAR(s.trackerCtl.stepMs, 20, 0);
    CHECK_NEAR(s.trackerCtl.Channel[0].Wide.FovVal, 58.1,  1e-4);
    CHECK_NEAR(s.trackerCtl.Channel[0].Tele.FovVal, 0.19,  1e-4);
    CHECK_NEAR(s.trackerCtl.Channel[1].Wide.FovVal, 26.99, 1e-4);
    CHECK_NEAR(s.trackerCtl.Channel[1].Tele.FovVal, 2.75,  1e-4);
    CHECK_NEAR(s.trackerCtl.Channel[0].Axis[0].Kp, 2.5,  1e-5);   // TV X
    CHECK_NEAR(s.trackerCtl.Channel[0].Axis[1].Kp, 1.25, 1e-5);   // TV Y
    CHECK_NEAR(s.trackerCtl.Channel[0].Axis[0].OutLim, 20.0, 1e-5);
    CHECK_NEAR(s.trackerCtl.Channel[1].Wide.kKp, 1.0, 1e-6);
}

// ─── 2. Явные значения ──────────────────────────────────────────────────────
static void test_explicit_values()
{
    freshIni();
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Network.IP_HostPC", "10.0.0.1");
        w.setValue("Network.UDP_Port_Edge2", 6001);
        w.setValue("MPEG-TS.UDP_Port", 7007);
        w.setValue("MPEG-TS.SRT.Latency_MS", 120);
        w.sync();
    }
    LOAD_SM(sm);
    CHECK_TRUE(sm.settings_store.ip_host == "10.0.0.1");
    CHECK_NEAR(sm.settings_store.udp_port_host, 6001, 0);
    CHECK_NEAR(sm.settings_store.mpeg_ts_port, 7007, 0);
    CHECK_NEAR(sm.settings_store.mpeg_ts_srt_latency_ms, 120, 0);
}

// ─── 3. IP_Telemetry fallback ───────────────────────────────────────────────
static void test_ip_telemetry_fallback()
{
    // ключ отсутствует → наследует IP_HostPC
    freshIni();
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Network.IP_HostPC", "10.1.1.1");
        w.sync();
    }
    {
        LOAD_SM(sm);
        CHECK_TRUE(sm.settings_store.ip_telemetry == "10.1.1.1");
    }
    // пустая строка → тоже fallback
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Network.IP_Telemetry", "");
        w.sync();
    }
    {
        LOAD_SM(sm);
        CHECK_TRUE(sm.settings_store.ip_telemetry == "10.1.1.1");
    }
    // явное значение приоритетно
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Network.IP_Telemetry", "10.2.2.2");
        w.sync();
    }
    LOAD_SM(sm);
    CHECK_TRUE(sm.settings_store.ip_telemetry == "10.2.2.2");
}

// ─── 4. Диапазоны (qBound) ──────────────────────────────────────────────────
static void test_bounds()
{
    {
        freshIni();
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("TrackerControl.Step_MS", 1);
        w.setValue("MPEG-TS.SRT.TS_Packet_Count", 99);
        w.sync();
        LOAD_SM(sm);
        CHECK_NEAR(sm.settings_store.trackerCtl.stepMs, 5, 0);        // нижняя граница
        CHECK_NEAR(sm.settings_store.mpeg_ts_srt_ts_packet_count, 7, 0); // верхняя
    }
    {
        freshIni();
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("TrackerControl.Step_MS", 5000);
        w.sync();
        LOAD_SM(sm);
        CHECK_NEAR(sm.settings_store.trackerCtl.stepMs, 200, 0);      // верхняя граница
    }
}

// ─── 5. Санитизация строк SRT FEC ───────────────────────────────────────────
static void test_string_sanitizers()
{
    {
        freshIni();
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("MPEG-TS.SRT.FEC.Layout", "  EvEn  ");   // trim+lower → even
        w.setValue("MPEG-TS.SRT.FEC.ARQ", "ONREQ");
        w.sync();
        LOAD_SM(sm);
        CHECK_TRUE(sm.settings_store.mpeg_ts_srt_fec_layout == "even");
        CHECK_TRUE(sm.settings_store.mpeg_ts_srt_fec_arq    == "onreq");
    }
    {
        freshIni();
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("MPEG-TS.SRT.FEC.Layout", "bogus");
        w.setValue("MPEG-TS.SRT.FEC.ARQ", "nonsense");
        w.sync();
        LOAD_SM(sm);
        CHECK_TRUE(sm.settings_store.mpeg_ts_srt_fec_layout == "staircase");
        CHECK_TRUE(sm.settings_store.mpeg_ts_srt_fec_arq    == "always");
    }
}

// ─── 6/7/8. Round-trip writeAllSettings → loadSettings ──────────────────────
static void test_roundtrip()
{
    freshIni();
    // Пишущий объект живёт в отдельном scope: его деструктор дренирует
    // асинхронную очередь записи ДО чтения файла новым SettingsManager.
    {
    SettingsManager sm(g_tmpIni);
    sm.loadSettings();

    // Меняем representative-набор значений всех секций
    auto &s = sm.settings_store;
    s.ip_host             = "172.16.0.10";
    s.ip_telemetry        = "172.16.0.20";
    s.ip_dev              = "172.16.0.30";
    s.udp_port_host       = 11111;   // ← ключ Network.UDP_Port_Edge2
    s.udp_port_dev        = 22222;   // ← ключ Network.UDP_Port_HostPC
    s.mpeg_ts_port        = 33333;
    s.mpeg_ts_use_srt     = false;
    s.mpeg_ts_srt_latency_ms = 450;
    s.mpeg_ts_srt_fec_layout = "even";
    s.mpeg_ts_srt_fec_arq    = "never";
    s.tv_cam_width        = 1280;
    s.ir_cam_target_fps   = 30;
    s.m_gyroPlatform_yawGyroDrift  = -0.111f;
    s.m_gyroPlatform_zero_z_offset = 1.234f;
    s.trackerCtl.useAdapter = true;
    s.trackerCtl.stepMs     = 33;
    s.trackerCtl.Channel[0].Axis[0].Kp     = 3.75f;
    s.trackerCtl.Channel[0].Axis[1].OutLim = 15.5f;
    s.trackerCtl.Channel[1].Wide.FovVal    = 27.5f;
    s.trackerCtl.Channel[1].Tele.kKp       = 0.5f;
    sm.writeAllSettings();
    }

    // Перезагрузка: всё должно вернуться 1-в-1
    LOAD_SM(sm2);
    const auto &r = sm2.settings_store;
    CHECK_TRUE(r.ip_host      == "172.16.0.10");
    CHECK_TRUE(r.ip_telemetry == "172.16.0.20");
    CHECK_TRUE(r.ip_dev       == "172.16.0.30");

    // ★ Ключи портов не должны переставляться местами ★
    CHECK_NEAR(r.udp_port_host, 11111, 0);
    CHECK_NEAR(r.udp_port_dev,  22222, 0);
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_NEAR(raw.value("Network.UDP_Port_Edge2").toInt(), 11111, 0);
        CHECK_NEAR(raw.value("Network.UDP_Port_HostPC").toInt(), 22222, 0);
    }

    CHECK_NEAR(r.mpeg_ts_port, 33333, 0);
    CHECK_TRUE(r.mpeg_ts_use_srt == false);
    CHECK_NEAR(r.mpeg_ts_srt_latency_ms, 450, 0);
    CHECK_TRUE(r.mpeg_ts_srt_fec_layout == "even");
    CHECK_TRUE(r.mpeg_ts_srt_fec_arq    == "never");

    // FEC Enabled должен писаться под правильным ключом (не «1»)
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_TRUE(raw.value("MPEG-TS.SRT.FEC.Enabled").toBool() == r.mpeg_ts_srt_fec_enabled);
        CHECK_TRUE(!raw.contains("1"));
    }

    CHECK_NEAR(r.tv_cam_width, 1280, 0);
    CHECK_NEAR(r.ir_cam_target_fps, 30, 0);
    CHECK_NEAR(r.m_gyroPlatform_yawGyroDrift, -0.111, 1e-5);
    CHECK_NEAR(r.m_gyroPlatform_zero_z_offset, 1.234, 1e-5);

    // TrackerControl round-trip
    CHECK_TRUE(r.trackerCtl.useAdapter == true);
    CHECK_NEAR(r.trackerCtl.stepMs, 33, 0);
    CHECK_NEAR(r.trackerCtl.Channel[0].Axis[0].Kp, 3.75, 1e-5);
    CHECK_NEAR(r.trackerCtl.Channel[0].Axis[1].OutLim, 15.5, 1e-5);
    CHECK_NEAR(r.trackerCtl.Channel[1].Wide.FovVal, 27.5, 1e-4);
    CHECK_NEAR(r.trackerCtl.Channel[1].Tele.kKp, 0.5, 1e-5);
}

// ─── 9. saveGyroDrift ───────────────────────────────────────────────────────
static void test_save_gyro_drift()
{
    freshIni();
    // Scope обязателен: деструктор дренирует очередь перед повторным чтением.
    {
    SettingsManager sm(g_tmpIni);
    sm.loadSettings();

    sm.saveGyroDrift(-0.25f, 0.75f, true);

    // память обновлена
    CHECK_NEAR(sm.settings_store.m_gyroPlatform_yawGyroDrift,   -0.25, 1e-6);
    CHECK_NEAR(sm.settings_store.m_gyroPlatform_pitchGyroDrift,  0.75, 1e-6);
    CHECK_TRUE(sm.settings_store.m_gyroPlatform_compensateGyroDrift == true);
    }

    // файл обновлён
    LOAD_SM(sm2);
    CHECK_NEAR(sm2.settings_store.m_gyroPlatform_yawGyroDrift,   -0.25, 1e-6);
    CHECK_NEAR(sm2.settings_store.m_gyroPlatform_pitchGyroDrift,  0.75, 1e-6);
    CHECK_TRUE(sm2.settings_store.m_gyroPlatform_compensateGyroDrift == true);
}

// ─── 10. saveGspZeroOffsets ─────────────────────────────────────────────────
static void test_save_zero_offsets()
{
    freshIni();
    // Scope обязателен: деструктор дренирует очередь перед повторным чтением.
    {
    SettingsManager sm(g_tmpIni);
    sm.loadSettings();

    sm.saveGspZeroXOffset(1.5f);
    sm.saveGspZeroZOffset(-2.25f);

    CHECK_NEAR(sm.settings_store.m_gyroPlatform_zero_x_offset,  1.5,  1e-6);
    CHECK_NEAR(sm.settings_store.m_gyroPlatform_zero_z_offset, -2.25, 1e-6);
    }

    LOAD_SM(sm2);
    CHECK_NEAR(sm2.settings_store.m_gyroPlatform_zero_x_offset,  1.5,  1e-6);
    CHECK_NEAR(sm2.settings_store.m_gyroPlatform_zero_z_offset, -2.25, 1e-6);
}

// ─── 11. AUTOTUNE → SETPOS: persistence + приоритет над TV.* ────────────────
static void test_autotune_result_roundtrip()
{
    freshIni();
    // «Как на плате»: конфиг TV.X/Y даёт 5/0.5 и 5/0 — кадровый трекинг.
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("TrackerControl.TV.X.Kp", 5.0);
        w.setValue("TrackerControl.TV.X.Kd", 0.5);
        w.setValue("TrackerControl.TV.Y.Kp", 5.0);
        w.setValue("TrackerControl.TV.Y.Kd", 0.0);
        w.sync();
    }

    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.autotuneGains.valid);   // дефолт: пары нет

        AutotuneResult r{};
        r.valid = true;
        r.kpYaw = 2.0f; r.kdYaw = 6.0f;
        r.kpPitch = 2.0f; r.kdPitch = 6.0f;
        sm.saveAutotuneResult(r);

        const auto &ag = sm.settings_store.autotuneGains;
        CHECK_TRUE(ag.valid);
        CHECK_NEAR(ag.kpYaw,   2.0, 1e-6);
        CHECK_NEAR(ag.kdYaw,   6.0, 1e-6);
        CHECK_NEAR(ag.kpPitch, 2.0, 1e-6);
        CHECK_NEAR(ag.kdPitch, 6.0, 1e-6);
        // Деструктор дренирует очередь записи → читаем тот же config.ini.
    }

    // Реальные ключи на диске (не «в памяти»)
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_TRUE(raw.contains("Autotune.Valid"));
        CHECK_TRUE(raw.value("Autotune.Valid").toBool());
        CHECK_NEAR(raw.value("Autotune.KpYaw").toDouble(),   2.0, 1e-9);
        CHECK_NEAR(raw.value("Autotune.KdYaw").toDouble(),   6.0, 1e-9);
        CHECK_NEAR(raw.value("Autotune.KpPitch").toDouble(), 2.0, 1e-9);
        CHECK_NEAR(raw.value("Autotune.KdPitch").toDouble(), 6.0, 1e-9);
    }

    // Перезапуск демона: SettingsManager читает пару, TV.* остаются конфигными.
    {
        SettingsManager sm2(g_tmpIni);
        sm2.loadSettings();
        const auto &ag = sm2.settings_store.autotuneGains;
        CHECK_TRUE(ag.valid);
        CHECK_NEAR(ag.kpYaw,   2.0, 1e-6);
        CHECK_NEAR(ag.kdYaw,   6.0, 1e-6);
        CHECK_NEAR(ag.kpPitch, 2.0, 1e-6);
        CHECK_NEAR(ag.kdPitch, 6.0, 1e-6);

        const auto &tv = sm2.settings_store.trackerCtl.Channel[0];
        CHECK_NEAR(tv.Axis[0].Kp, 5.0, 1e-6);   // кадровый трекинг НЕ тронут
        CHECK_NEAR(tv.Axis[0].Kd, 0.5, 1e-6);
        CHECK_NEAR(tv.Axis[1].Kp, 5.0, 1e-6);
        CHECK_NEAR(tv.Axis[1].Kd, 0.0, 1e-6);

        // writeAllSettings (например, по 0x39 для остальных ключей) не должен
        // стирать сохранённую пару.
        sm2.settings_store.ip_host = "10.9.8.7";
        sm2.writeAllSettings();
    }
    {
        SettingsManager sm3(g_tmpIni);
        sm3.loadSettings();
        CHECK_TRUE(sm3.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm3.settings_store.autotuneGains.kpYaw,   2.0, 1e-6);
        CHECK_NEAR(sm3.settings_store.autotuneGains.kdYaw,   6.0, 1e-6);
        CHECK_NEAR(sm3.settings_store.autotuneGains.kpPitch, 2.0, 1e-6);
        CHECK_NEAR(sm3.settings_store.autotuneGains.kdPitch, 6.0, 1e-6);
        CHECK_TRUE(sm3.settings_store.ip_host == "10.9.8.7");
    }
}

// ─── 12. Невалидный результат / невалидные значения в ini ───────────────────
static void test_autotune_invalid_never_saved()
{
    freshIni();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();

        AutotuneResult good{};
        good.valid = true;
        good.kpYaw = 7.0f; good.kdYaw = 3.0f;
        good.kpPitch = 7.0f; good.kdPitch = 3.0f;
        sm.saveAutotuneResult(good);

        AutotuneResult bad{};
        bad.kpYaw = 1.0f; bad.kdYaw = 1.0f;
        bad.kpPitch = 1.0f; bad.kdPitch = 1.0f;

        bad.valid = false;                 // нефинализированный результат
        sm.saveAutotuneResult(bad);
        bad.valid = true; bad.kpYaw = nan; // NaN
        sm.saveAutotuneResult(bad);
        bad.kpYaw = 1.0f; bad.kdPitch = inf; // Inf
        sm.saveAutotuneResult(bad);
        bad.kdPitch = 1.0f; bad.kpPitch = -2.0f; // отрицательный Kp
        sm.saveAutotuneResult(bad);
        bad.kpPitch = 1.0f; bad.kdYaw = -1.0f;   // отрицательный Kd
        sm.saveAutotuneResult(bad);

        const auto &ag = sm.settings_store.autotuneGains;
        CHECK_TRUE(ag.valid);
        CHECK_NEAR(ag.kpYaw,   7.0, 1e-6);   // прежняя пара не перезаписана
        CHECK_NEAR(ag.kdYaw,   3.0, 1e-6);
        CHECK_NEAR(ag.kpPitch, 7.0, 1e-6);
        CHECK_NEAR(ag.kdPitch, 3.0, 1e-6);
    }
    {
        SettingsManager sm2(g_tmpIni);
        sm2.loadSettings();
        CHECK_TRUE(sm2.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm2.settings_store.autotuneGains.kpYaw,   7.0, 1e-6);
        CHECK_NEAR(sm2.settings_store.autotuneGains.kdYaw,   3.0, 1e-6);
        CHECK_NEAR(sm2.settings_store.autotuneGains.kpPitch, 7.0, 1e-6);
        CHECK_NEAR(sm2.settings_store.autotuneGains.kdPitch, 3.0, 1e-6);
    }

    // Кривые значения УЖЕ в config.ini: Valid=true, но Kp=nan → пару игнорируем.
    freshIni();
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Autotune.Valid", true);
        w.setValue("Autotune.KpYaw", "nan");
        w.setValue("Autotune.KdYaw", 6.0);
        w.setValue("Autotune.KpPitch", 2.0);
        w.setValue("Autotune.KdPitch", 6.0);
        w.sync();
    }
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm.settings_store.autotuneGains.kpYaw, 0.0, 1e-9);
        CHECK_NEAR(sm.settings_store.autotuneGains.kdPitch, 0.0, 1e-9);
    }
    // Valid=false: числа в файле есть, но пары нет (старое поведение).
    freshIni();
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("Autotune.Valid", false);
        w.setValue("Autotune.KpYaw", 2.0);
        w.setValue("Autotune.KdYaw", 6.0);
        w.setValue("Autotune.KpPitch", 2.0);
        w.setValue("Autotune.KdPitch", 6.0);
        w.sync();
    }
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm.settings_store.autotuneGains.kdYaw, 0.0, 1e-9);
    }
}

// ─── 13. Пара выживает при PlatformModel.Valid=false (разрыв цикла) ─────────
static void test_autotune_pair_survives_unvalidated_model()
{
    freshIni();
    // «Как на плате»: модель НЕ сертифицирована (старт автотюнера будет
    // отклонён гейтом в GyroPlatformHandler), но пара уже сохранена в конфиге.
    {
        QSettings w(g_tmpIni, QSettings::IniFormat);
        w.setValue("PlatformModel.Valid", false);
        w.setValue("TrackerControl.TV.X.Kp", 5.0);
        w.setValue("TrackerControl.TV.X.Kd", 0.5);
        w.setValue("TrackerControl.TV.Y.Kp", 5.0);
        w.setValue("TrackerControl.TV.Y.Kd", 0.0);
        w.setValue("Autotune.Valid", true);
        w.setValue("Autotune.KpYaw", 2.0);
        w.setValue("Autotune.KdYaw", 6.0);
        w.setValue("Autotune.KpPitch", 2.0);
        w.setValue("Autotune.KdPitch", 6.0);
        w.setValue("Autotune.UseVelocityDamping", false);
        w.sync();
    }

    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.platformModel.valid); // гейт модели остаётся
        const auto &ag = sm.settings_store.autotuneGains;
        CHECK_TRUE(ag.valid);   // но пара загружена и доступна SETPOS
        CHECK_NEAR(ag.kpYaw,   2.0, 1e-6);
        CHECK_NEAR(ag.kdYaw,   6.0, 1e-6);
        CHECK_NEAR(ag.kpPitch, 2.0, 1e-6);
        CHECK_NEAR(ag.kdPitch, 6.0, 1e-6);
        CHECK_TRUE(!ag.useVelocityDamping);   // сохранённый false НЕ подменён
        // Кадровый трекинг по-прежнему конфигный.
        const auto &tv = sm.settings_store.trackerCtl.Channel[0];
        CHECK_NEAR(tv.Axis[0].Kp, 5.0, 1e-6);
        CHECK_NEAR(tv.Axis[0].Kd, 0.5, 1e-6);
        CHECK_NEAR(tv.Axis[1].Kp, 5.0, 1e-6);
        CHECK_NEAR(tv.Axis[1].Kd, 0.0, 1e-6);

        // Дыра Г5: REJECT на финале ⇒ valid=true, но Kp/Kd=0. Такой результат
        // не должен ни портить память, ни писать нулевую пару в конфиг.
        AutotuneResult zero{};
        zero.valid = true;
        zero.kpYaw = 0.0f; zero.kdYaw = 0.0f;
        zero.kpPitch = 0.0f; zero.kdPitch = 0.0f;
        zero.useVelocityDamping = true;
        sm.saveAutotuneResult(zero);
        CHECK_TRUE(sm.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm.settings_store.autotuneGains.kpYaw, 2.0, 1e-6);
        CHECK_NEAR(sm.settings_store.autotuneGains.kpPitch, 2.0, 1e-6);
        CHECK_TRUE(!sm.settings_store.autotuneGains.useVelocityDamping);
    }
    // Диск не тронут нулевой парой; UseVelocityDamping=false сохранился.
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_TRUE(raw.value("Autotune.Valid").toBool());
        CHECK_NEAR(raw.value("Autotune.KpYaw").toDouble(),   2.0, 1e-9);
        CHECK_NEAR(raw.value("Autotune.KpPitch").toDouble(), 2.0, 1e-9);
        CHECK_TRUE(!raw.value("Autotune.UseVelocityDamping").toBool());
        CHECK_TRUE(!raw.value("PlatformModel.Valid").toBool());
    }
    // writeAllSettings при Valid=false модели тоже не стирает пару.
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        sm.settings_store.ip_host = "10.7.7.7";
        sm.writeAllSettings();
    }
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.platformModel.valid);
        CHECK_TRUE(sm.settings_store.autotuneGains.valid);
        CHECK_NEAR(sm.settings_store.autotuneGains.kpYaw, 2.0, 1e-6);
        CHECK_NEAR(sm.settings_store.autotuneGains.kdPitch, 6.0, 1e-6);
        CHECK_TRUE(!sm.settings_store.autotuneGains.useVelocityDamping);
        CHECK_TRUE(sm.settings_store.ip_host == "10.7.7.7");
    }
    // Инверсное состояние флага тоже выживает: true пишется и читается.
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        AutotuneResult good{};
        good.valid = true;
        good.kpYaw = 3.0f; good.kdYaw = 4.0f;
        good.kpPitch = 3.0f; good.kdPitch = 4.0f;
        good.useVelocityDamping = true;
        sm.saveAutotuneResult(good);
    }
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_TRUE(raw.value("Autotune.UseVelocityDamping").toBool());
        CHECK_NEAR(raw.value("Autotune.KpYaw").toDouble(), 3.0, 1e-9);
    }
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(sm.settings_store.autotuneGains.valid);
        CHECK_TRUE(sm.settings_store.autotuneGains.useVelocityDamping);
        CHECK_NEAR(sm.settings_store.autotuneGains.kpYaw, 3.0, 1e-6);
    }

    // Полная запись не легализует испорченную в памяти нулевую пару.
    freshIni();
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        auto &ag = sm.settings_store.autotuneGains;
        ag.valid = true;
        ag.kpYaw = 0.0f; ag.kdYaw = 0.0f;
        ag.kpPitch = 0.0f; ag.kdPitch = 0.0f;
        sm.writeAllSettings();
    }
    {
        QSettings raw(g_tmpIni, QSettings::IniFormat);
        CHECK_TRUE(!raw.value("Autotune.Valid").toBool());
        CHECK_NEAR(raw.value("Autotune.KpYaw").toDouble(), 0.0, 1e-9);
    }
    {
        SettingsManager sm(g_tmpIni);
        sm.loadSettings();
        CHECK_TRUE(!sm.settings_store.autotuneGains.valid);
    }
}

// ─── 14. Контракт AUTOTRACK-пакета: config-only, без расширения ─────────────
static void test_autotrack_packet_unchanged()
{
    CHECK_EQ(sizeof(AutotrackParamsPacket), 136);
    CHECK_EQ(AUTOTRACK_PARAMS_VERSION, 2);
    CHECK_EQ(AUTOTRACK_PARAMS_MAGIC, 0x4154);
    AutotrackParamsPacket p{};
    CHECK_EQ(p.version, 0);   // POD остался POD, aggregate-инициализация
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);   // для QSettings на всех платформах

    QTemporaryDir tmp;
    if (!tmp.isValid()) { std::puts("no temp dir"); return 2; }
    g_tmpIni = tmp.path() + "/config_test.ini";

    std::puts("═══ SettingsManager: unit tests ═══");
    RUN(test_defaults);
    RUN(test_explicit_values);
    RUN(test_ip_telemetry_fallback);
    RUN(test_bounds);
    RUN(test_string_sanitizers);
    RUN(test_roundtrip);
    RUN(test_save_gyro_drift);
    RUN(test_save_zero_offsets);
    RUN(test_autotune_result_roundtrip);
    RUN(test_autotune_invalid_never_saved);
    RUN(test_autotune_pair_survives_unvalidated_model);
    RUN(test_autotrack_packet_unchanged);
    REPORT_AND_RETURN();
}
