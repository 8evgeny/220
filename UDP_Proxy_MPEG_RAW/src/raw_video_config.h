#ifndef RAW_VIDEO_CONFIG_H
#define RAW_VIDEO_CONFIG_H

#include <QHostAddress>
#include <QString>
#include <QtGlobal>

struct RawVideoConfig
{
    quint16 inputPort = 52516;
    QHostAddress outputAddress;
    quint16 outputPort = 52516;
    bool convertVideoToRaw = false;
    bool testRaw = false;
    quint16 rawChannel = 0;
    quint32 rawBurstDelayUs = 100;

    static bool load(const QString &path, RawVideoConfig &config, QString &error);
};

#endif // RAW_VIDEO_CONFIG_H
