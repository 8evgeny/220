#ifndef RAW_VIDEO_SENDER_H
#define RAW_VIDEO_SENDER_H

#include <QHostAddress>
#include <QByteArray>
#include <QUdpSocket>
#include <QtGlobal>

class RawVideoSender
{
public:
    RawVideoSender(const QHostAddress &address, quint16 port);

    bool sendDatagram(const QByteArray &datagram);
    bool sendGrayFrame(quint16 channelId, int width, int height,
                       const QByteArray &grayFrame);

private:
    QHostAddress m_address;
    quint16 m_port;
    quint16 m_frameNumber = 0;
    QUdpSocket m_socket;
};

#endif // RAW_VIDEO_SENDER_H
