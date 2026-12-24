#ifndef RAW_VIDEO_SENDER_H
#define RAW_VIDEO_SENDER_H

#include <QByteArray>
#include <QHostAddress>
#include <QtGlobal>
#include <cstdint>

class RawVideoSender
{
public:
    RawVideoSender(const QHostAddress &address, quint16 port, quint32 burstDelayUs);

    bool sendGrayFrame(quint16 channelId, int width, int height,
                       const QByteArray &grayFrame);

private:
    bool sendDatagram(const QByteArray &datagram);

    QHostAddress m_address;
    quint16 m_port;
    quint32 m_burstDelayUs;
    quint16 m_frameNumber = 0;
    quint64 m_timedFrames = 0;
    quint64 m_sendmmsgUs = 0;
    quint64 m_burstSleepUs = 0;
};

#endif // RAW_VIDEO_SENDER_H
