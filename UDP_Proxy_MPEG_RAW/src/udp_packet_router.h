#ifndef UDP_PACKET_ROUTER_H
#define UDP_PACKET_ROUTER_H

#include <QHostAddress>
#include <QByteArray>
#include <QUdpSocket>
#include <QtGlobal>

#include <atomic>

class RtpMpegTsReceiver;

class UdpPacketRouter
{
public:
    UdpPacketRouter(quint16 inputPort, const QHostAddress &outputAddress, quint16 outputPort,
                    RtpMpegTsReceiver *receiver,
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
    RtpMpegTsReceiver *m_receiver;
    std::atomic_bool &m_stopRequested;
    QUdpSocket m_socket;
    quint64 m_forwardedVideoPackets = 0;
    quint64 m_forwardedOtherPackets = 0;
};

#endif // UDP_PACKET_ROUTER_H
