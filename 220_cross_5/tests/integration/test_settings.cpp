// SettingsManager: публичный API (loadSettings / writeSetting / writeAllSettings).
// Тест НЕ заглядывает в приватный writer: агент A1 меняет его параллельно.
// ВАЖНО: формат проекта — плоские ключи вида "Network.Telemetry_Period_MS" в
// секции [General] (см. prebuild/config.ini). QSettings использует '/' как
// разделитель групп, поэтому секции вида [Network] здесь НЕ подходят.
#include "test_harness.hpp"

#include "settingsmanager.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSettings>
#include <QString>
#include <QTemporaryDir>
#include <QThread>
#include <QVector>
#include <iostream>

namespace {

#define ICHECK_QSTR(got, expected) do { \
    auto &&g_ = (got); \
    ::itest::checkValue(g_ == QString::fromLatin1(expected), \
                        #got " == " #expected, g_.toStdString(), \
                        std::string(expected), __FILE__, __LINE__); \
} while (0)

void writeIni(const QString &path, const QByteArray &content)
{
    QFile f(path);
    ICHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    if (f.isOpen()) {
        f.write(content);
        f.close();
    }
}

QString readIniValue(const QString &path, const QString &key)
{
    QSettings s(path, QSettings::IniFormat);
    return s.value(key).toString();
}

bool waitForValues(const QString &path,
                   const QVector<QPair<QString, QString>> &expected,
                   int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (!timer.hasExpired(timeoutMs)) {
        bool all = true;
        for (const auto &kv : expected) {
            if (readIniValue(path, kv.first) != kv.second) {
                all = false;
                break;
            }
        }
        if (all) return true;
        QThread::msleep(25);
    }
    return false;
}

// Считаем и «плоскую» форму KEY=... (A1), и секционную [GyroPlatform] KEY=... (QSettings).
int countKeyLines(const QString &path, const QString &key)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return -1;
    const QString leaf = key.section('.', -1);
    int n = 0;
    while (!f.atEnd()) {
        const QString line = QString::fromUtf8(f.readLine()).trimmed();
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const QString lhs = line.left(eq).trimmed();
        if (lhs == key || lhs == leaf) ++n;
    }
    return n;
}

void checkNoDuplicates(const QString &path, const QStringList &keys)
{
    for (const QString &key : keys) {
        const int n = countKeyLines(path, key);
        ::itest::checkValue(n == 1, "no duplicate key " + key.toStdString(),
                            n, "1", __FILE__, __LINE__);
    }
}

} // namespace

void test_settings()
{
    // ── 1. Значения по умолчанию и qBound на верхней/нижней границе ──
    {
        QTemporaryDir dir;
        ICHECK(dir.isValid());
        const QString path = dir.filePath("config.ini");
        writeIni(path,
                 "[General]\n"
                 "Network.Telemetry_Period_MS=99999\n"
                 "Network.UDP_Telemetry_Enable=multicast\n"
                 "MPEG-TS.Encoder_Plugin=x265enc\n"
                 "Telemetry.Angle_Mode=signed\n"
                 "TrackerControl.Step_MS=9999\n"
                 "TrackerControl.Tracker_FPS=9999\n"
                 "MPEG-TS.SRT.TS_Packet_Count=99\n"
                 "MPEG-TS.SRT.FEC.Cols=1\n"
                 "CameraCheck.TV_First_Frame_Timeout_MS=1\n"
                 "CameraCheck.Restart_Count=99\n");

        SettingsManager sm(path);
        sm.loadSettings();
        ICHECK_EQ(sm.settings_store.telemetry_period_ms, 1000);       // qBound 10..1000
        ICHECK_EQ(sm.settings_store.trackerCtl.stepMs, 200);          // qBound 5..200
        ICHECK_EQ(sm.settings_store.trackerCtl.trackerFps, 120);       // qBound 0..120
        ICHECK_EQ(sm.settings_store.mpeg_ts_srt_ts_packet_count, 7);   // qBound 1..7
        ICHECK_EQ(sm.settings_store.mpeg_ts_srt_fec_cols, 2);          // qBound 2..255
        ICHECK_EQ(sm.settings_store.tv_cam_first_frame_timeout_ms, 1000); // 1000..60000
        ICHECK_EQ(sm.settings_store.cam_frame_restart_count, 10);      // 0..10
        ICHECK_QSTR(sm.settings_store.mpeg_ts_encoder_plugin, "x265enc");
        ICHECK_QSTR(sm.settings_store.telemetry_angle_mode, "signed");
        ICHECK_QSTR(sm.settings_store.udp_telemetry_mode, "multicast");

        // Нижняя граница и whitelist с fallback.
        writeIni(path,
                 "[General]\n"
                 "Network.Telemetry_Period_MS=-5\n"
                 "Network.UDP_Telemetry_Enable=bogus\n"
                 "MPEG-TS.Encoder_Plugin=typo-encoder\n"
                 "TrackerControl.Step_MS=-1\n"
                 "TrackerControl.Tracker_FPS=-7\n"
                 "MPEG-TS.SRT.TS_Packet_Count=0\n"
                 "CameraCheck.TV_First_Frame_Timeout_MS=999999\n");
        sm.loadSettings();
        ICHECK_EQ(sm.settings_store.telemetry_period_ms, 10);
        ICHECK_EQ(sm.settings_store.trackerCtl.stepMs, 5);
        ICHECK_EQ(sm.settings_store.trackerCtl.trackerFps, 0);
        ICHECK_EQ(sm.settings_store.mpeg_ts_srt_ts_packet_count, 1);
        ICHECK_EQ(sm.settings_store.tv_cam_first_frame_timeout_ms, 60000);
        ICHECK_QSTR(sm.settings_store.mpeg_ts_encoder_plugin, "mpph265enc");
        ICHECK_QSTR(sm.settings_store.udp_telemetry_mode, "false");
    }

    // ── 1b. Новые ключи A1: defaults и qBound через публичный loadSettings() ──
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("poll.ini");
        writeIni(path, "[General]\n");
        SettingsManager sm(path);
        sm.loadSettings();
        ICHECK_EQ(sm.settings_store.m_gyroPlatform_statusPollMs, 50);
        ICHECK_EQ(sm.settings_store.m_gyroPlatform_responseTimeoutMs, 30);

        writeIni(path,
                 "[General]\n"
                 "GyroPlatform.Status_Poll_MS=9999\n"
                 "GyroPlatform.Response_Timeout_MS=1\n");
        sm.loadSettings();
        ICHECK_EQ(sm.settings_store.m_gyroPlatform_statusPollMs, 1000);
        ICHECK_EQ(sm.settings_store.m_gyroPlatform_responseTimeoutMs, 5);
    }

    // ── 2. Дефолты пустого конфига ──
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("empty.ini");
        writeIni(path, "# only a comment\n");
        SettingsManager sm(path);
        sm.loadSettings();
        ICHECK_EQ(sm.settings_store.telemetry_period_ms, 40);
        ICHECK_EQ(sm.settings_store.trackerCtl.stepMs, 20);
        ICHECK_EQ(sm.settings_store.trackerCtl.trackerFps, 0);
        ICHECK_QSTR(sm.settings_store.mpeg_ts_encoder_plugin, "mpph265enc");
        ICHECK_QSTR(sm.settings_store.telemetry_angle_mode, "unsigned");
        ICHECK(sm.settingsFilePath() == path);
    }

    // ── 3. Новые ключи: round-trip через публичный writeSetting() ──
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("new_keys.ini");
        writeIni(path,
                 "# сохраняемый комментарий\n"
                 "[General]\n"
                 "GyroPlatform.Status_Poll_MS=1\n"
                 "GyroPlatform.Response_Timeout_MS=1\n"
                 "MPEG-TS.Encoder_Plugin=mpph265enc\n"
                 "TrackerControl.Tracker_FPS=1\n");

        SettingsManager sm(path);
        sm.writeSetting("GyroPlatform.Status_Poll_MS", 50);
        sm.writeSetting("GyroPlatform.Response_Timeout_MS", 30);
        sm.writeSetting("MPEG-TS.Encoder_Plugin", QStringLiteral("x265enc"));
        sm.writeSetting("TrackerControl.Tracker_FPS", 60);

        const QVector<QPair<QString, QString>> expected {
            { QStringLiteral("GyroPlatform.Status_Poll_MS"), QStringLiteral("50") },
            { QStringLiteral("GyroPlatform.Response_Timeout_MS"), QStringLiteral("30") },
            { QStringLiteral("MPEG-TS.Encoder_Plugin"), QStringLiteral("x265enc") },
            { QStringLiteral("TrackerControl.Tracker_FPS"), QStringLiteral("60") },
        };
        ICHECK(waitForValues(path, expected, 15000));
        checkNoDuplicates(path, {"GyroPlatform.Status_Poll_MS",
                                 "GyroPlatform.Response_Timeout_MS",
                                 "MPEG-TS.Encoder_Plugin",
                                 "TrackerControl.Tracker_FPS"});

        // Читаем обратно уже через loadSettings() — тот же путь, что у демона.
        SettingsManager reread(path);
        reread.loadSettings();
        ICHECK_QSTR(reread.settings_store.mpeg_ts_encoder_plugin, "x265enc");
        ICHECK_EQ(reread.settings_store.trackerCtl.trackerFps, 60);
        ICHECK_EQ(reread.settings_store.m_gyroPlatform_statusPollMs, 50);
        ICHECK_EQ(reread.settings_store.m_gyroPlatform_responseTimeoutMs, 30);
    }

    // ── 4. load → изменить → writeAllSettings → load (round-trip) ──
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("roundtrip.ini");
        writeIni(path,
                 "# cfg header\n"
                 "[General]\n"
                 "Network.Telemetry_Period_MS=40\n"
                 "MPEG-TS.Encoder_Plugin=mpph265enc\n"
                 "MPEG-TS.UDP_Port=5016\n"
                 "Telemetry.Angle_Mode=unsigned\n"
                 "TrackerControl.Step_MS=20\n"
                 "TrackerControl.Tracker_FPS=0\n"
                 "TrackerControl.Use_Adapter=false\n"
                 "GyroPlatform.YawGyroDrift=-0.355\n"
                 "GyroPlatform.CompensateGyroDrift=false\n");

        SettingsManager sm(path);
        sm.loadSettings();
        sm.settings_store.telemetry_period_ms = 55;
        sm.settings_store.mpeg_ts_encoder_plugin = QStringLiteral("x265enc");
        sm.settings_store.telemetry_angle_mode = QStringLiteral("signed");
        sm.settings_store.trackerCtl.stepMs = 25;
        sm.settings_store.trackerCtl.trackerFps = 60;
        sm.settings_store.m_gyroPlatform_yawGyroDrift = -1.25f;
        sm.settings_store.m_gyroPlatform_compensateGyroDrift = true;
        sm.writeAllSettings();

        const QVector<QPair<QString, QString>> expected {
            { QStringLiteral("Network.Telemetry_Period_MS"), QStringLiteral("55") },
            { QStringLiteral("MPEG-TS.Encoder_Plugin"), QStringLiteral("x265enc") },
            { QStringLiteral("Telemetry.Angle_Mode"), QStringLiteral("signed") },
            { QStringLiteral("TrackerControl.Step_MS"), QStringLiteral("25") },
            { QStringLiteral("TrackerControl.Tracker_FPS"), QStringLiteral("60") },
        };
        ICHECK(waitForValues(path, expected, 20000));
        checkNoDuplicates(path, {"Network.Telemetry_Period_MS",
                                 "MPEG-TS.Encoder_Plugin",
                                 "Telemetry.Angle_Mode",
                                 "TrackerControl.Step_MS",
                                 "TrackerControl.Tracker_FPS",
                                 "GyroPlatform.YawGyroDrift"});

        SettingsManager reread(path);
        reread.loadSettings();
        ICHECK_EQ(reread.settings_store.telemetry_period_ms, 55);
        ICHECK_QSTR(reread.settings_store.mpeg_ts_encoder_plugin, "x265enc");
        ICHECK_QSTR(reread.settings_store.telemetry_angle_mode, "signed");
        ICHECK_EQ(reread.settings_store.trackerCtl.stepMs, 25);
        ICHECK_EQ(reread.settings_store.trackerCtl.trackerFps, 60);
        ICHECK_NEAR(reread.settings_store.m_gyroPlatform_yawGyroDrift, -1.25f, 0.001f);
        ICHECK(reread.settings_store.m_gyroPlatform_compensateGyroDrift);
    }
}
