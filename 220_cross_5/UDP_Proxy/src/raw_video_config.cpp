#include "raw_video_config.h"

#include <QFileInfo>
#include <QSettings>

namespace {

bool readPort(QSettings &settings, const QString &key, quint16 &port, QString &error)
{
    bool ok = false;
    const int value = settings.value(key).toInt(&ok);
    if (!ok || value < 1 || value > 65535) {
        error = QStringLiteral("Invalid UDP port '%1' in config.ini").arg(key);
        return false;
    }

    port = static_cast<quint16>(value);
    return true;
}

} // namespace

bool RawVideoConfig::load(const QString &path, RawVideoConfig &config, QString &error)
{
    error.clear();
    if (!QFileInfo::exists(path)) {
        error = QStringLiteral("Configuration file not found: %1").arg(path);
        return false;
    }

    QSettings settings(path, QSettings::IniFormat);
    if (!readPort(settings, QStringLiteral("Input/UDP_Port"), config.inputPort, error)
        || !readPort(settings, QStringLiteral("Input/Video_Relay_Port"),
                     config.videoRelayPort, error)
        || !readPort(settings, QStringLiteral("Output/UDP_Port"), config.outputPort, error))
        return false;

    if (config.inputPort == config.videoRelayPort) {
        error = QStringLiteral("Input/UDP_Port and Input/Video_Relay_Port must be different");
        return false;
    }

    const QString address = settings.value(QStringLiteral("Output/Address")).toString().trimmed();
    if (!config.outputAddress.setAddress(address)) {
        error = QStringLiteral("Output/Address must be a numeric IP address in config.ini");
        return false;
    }

    return true;
}
