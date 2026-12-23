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

bool readBoolean(QSettings &settings, const QString &key, bool defaultValue, bool &value,
                 QString &error)
{
    const QString text = settings.value(key, defaultValue ? QStringLiteral("true")
                                                           : QStringLiteral("false"))
                             .toString()
                             .trimmed()
                             .toLower();
    if (text == QStringLiteral("true") || text == QStringLiteral("1")
        || text == QStringLiteral("yes") || text == QStringLiteral("on")) {
        value = true;
        return true;
    }
    if (text == QStringLiteral("false") || text == QStringLiteral("0")
        || text == QStringLiteral("no") || text == QStringLiteral("off")) {
        value = false;
        return true;
    }

    error = QStringLiteral("Invalid boolean '%1' in config.ini").arg(key);
    return false;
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
        || !readPort(settings, QStringLiteral("Output/UDP_Port"), config.outputPort, error))
        return false;

    const QString address = settings.value(QStringLiteral("Output/Address")).toString().trimmed();
    if (!config.outputAddress.setAddress(address)) {
        error = QStringLiteral("Output/Address must be a numeric IP address in config.ini");
        return false;
    }

    if (!readBoolean(settings, QStringLiteral("Video/ConvertToRaw"), true,
                     config.convertVideoToRaw, error)) {
        return false;
    }
    if (!readBoolean(settings, QStringLiteral("Video/testRAW"), false,
                     config.testRaw, error)) {
        return false;
    }

    bool burstDelayOk = false;
    const int burstDelay = settings.value(QStringLiteral("Video/RawBurstDelayUs"), 100)
                               .toInt(&burstDelayOk);
    if (!burstDelayOk || burstDelay < 0 || burstDelay > 100000) {
        error = QStringLiteral("Invalid Video/RawBurstDelayUs in config.ini");
        return false;
    }
    config.rawBurstDelayUs = static_cast<quint32>(burstDelay);

    bool channelOk = false;
    const int rawChannel = settings.value(QStringLiteral("Video/RawChannel"), 4)
                               .toInt(&channelOk);
    if (!channelOk || rawChannel < 0 || rawChannel > 65535) {
        error = QStringLiteral("Invalid Video/RawChannel in config.ini");
        return false;
    }
    config.rawChannel = static_cast<quint16>(rawChannel);
    return true;
}
