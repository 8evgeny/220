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
    UdpPacketRouter(quint16 inputPort, quint16 videoRelayPort,
                    const QHostAddress &outputAddress, quint16 outputPort,
                    std::atomic_bool &stopRequested);

    bool start();
    int run();
    quint16 inputPort() const;

    static bool isRtpMpegTsDatagram(const QByteArray &datagram);
    static bool isRawPassthroughSource(const QHostAddress &address);

private:
    bool routeDatagram(const QByteArray &datagram, const QHostAddress &sourceAddress);

    quint16 m_inputPort;
    quint16 m_videoRelayPort;
    QHostAddress m_outputAddress;
    quint16 m_outputPort;
    std::atomic_bool &m_stopRequested;
    QUdpSocket m_socket;
};

#endif // UDP_PACKET_ROUTER_H
