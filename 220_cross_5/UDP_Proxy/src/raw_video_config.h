#ifndef RAW_VIDEO_CONFIG_H
#define RAW_VIDEO_CONFIG_H

#include <QHostAddress>
#include <QString>
#include <QtGlobal>

struct RawVideoConfig
{
    quint16 inputPort = 5016;
    QHostAddress outputAddress;
    quint16 outputPort = 5016;
    bool convertVideoToRaw = true;
    bool testRaw = false;

    static bool load(const QString &path, RawVideoConfig &config, QString &error);
};

#endif // RAW_VIDEO_CONFIG_H
