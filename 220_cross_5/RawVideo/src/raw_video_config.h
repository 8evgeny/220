#ifndef RAW_VIDEO_CONFIG_H
#define RAW_VIDEO_CONFIG_H

#include <QHostAddress>
#include <QString>
#include <QtGlobal>

struct RawVideoConfig
{
    quint16 inputPort = 5016;
    quint16 videoRelayPort = 5017;
    QHostAddress outputAddress;
    quint16 outputPort = 52515;

    static bool load(const QString &path, RawVideoConfig &config, QString &error);
};

#endif // RAW_VIDEO_CONFIG_H
