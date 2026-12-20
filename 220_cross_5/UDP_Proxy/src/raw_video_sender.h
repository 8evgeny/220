#ifndef RAW_VIDEO_SENDER_H
#define RAW_VIDEO_SENDER_H

#include <QByteArray>
#include <QHostAddress>
#include <QUdpSocket>
#include <QtGlobal>

class RawVideoSender
{
public:
    RawVideoSender(const QHostAddress &address, quint16 port);

    bool sendGrayFrame(quint16 channelId, int width, int height,
                       const QByteArray &grayFrame);

private:
    bool sendDatagram(const QByteArray &datagram);

    QHostAddress m_address;
    quint16 m_port;
    quint16 m_frameNumber = 0;
    QUdpSocket m_socket;
};

#endif // RAW_VIDEO_SENDER_H
