#ifndef UDP_PACKET_ROUTER_H
#define UDP_PACKET_ROUTER_H

#include <QHostAddress>
#include <QByteArray>
#include <QUdpSocket>
#include <QtGlobal>

#include <atomic>

class UdpPacketRouter
{
public:
    UdpPacketRouter(quint16 inputPort, const QHostAddress &outputAddress, quint16 outputPort,
                    const QHostAddress &videoAddress, quint16 videoPort,
                    bool transformVideoToRaw,
                    std::atomic_bool &stopRequested);

    bool start();
    int run();
    quint16 inputPort() const;
    quint64 forwardedVideoPackets() const;
    quint64 forwardedOtherPackets() const;

private:
    bool routeDatagram(const QByteArray &datagram);

    quint16 m_inputPort;
    QHostAddress m_outputAddress;
    quint16 m_outputPort;
    QHostAddress m_videoAddress;
    quint16 m_videoPort;
    bool m_transformVideoToRaw;
    std::atomic_bool &m_stopRequested;
    QUdpSocket m_socket;
    quint64 m_forwardedVideoPackets = 0;
    quint64 m_forwardedOtherPackets = 0;
};

#endif // UDP_PACKET_ROUTER_H
