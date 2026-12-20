#include "udp_packet_router.h"

#include <QDebug>
#include <QVariant>

namespace {

constexpr qsizetype PACKET_TYPE_OFFSET = 2;
constexpr qsizetype PACKET_TYPE_SIZE = 2;
constexpr quint16 VIDEO_PACKET_TYPE = 0x0300;

bool isVideoPacket(const QByteArray &datagram)
{
    if (datagram.size() < PACKET_TYPE_OFFSET + PACKET_TYPE_SIZE)
        return false;

    const auto low = static_cast<quint8>(datagram.at(PACKET_TYPE_OFFSET));
    const auto high = static_cast<quint8>(datagram.at(PACKET_TYPE_OFFSET + 1));
    const quint16 packetType = static_cast<quint16>(low | (high << 8));
    return packetType == VIDEO_PACKET_TYPE;
}

} // namespace

UdpPacketRouter::UdpPacketRouter(const quint16 inputPort,
                                 const QHostAddress &outputAddress, const quint16 outputPort,
                                 std::atomic_bool &stopRequested)
    : m_inputPort(inputPort),
      m_outputAddress(outputAddress),
      m_outputPort(outputPort),
      m_stopRequested(stopRequested)
{
}

bool UdpPacketRouter::start()
{
    if (!m_socket.bind(QHostAddress::AnyIPv4, m_inputPort)) {
        qCritical() << "Cannot bind UDP input port" << m_inputPort << ":"
                    << m_socket.errorString();
        return false;
    }

    m_socket.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption,
                             QVariant(1024 * 1024));
    m_inputPort = m_socket.localPort();
    qInfo() << "Listening for UDP packets on port" << m_inputPort
            << "and forwarding them unchanged to" << m_outputAddress << ':' << m_outputPort;
    return true;
}

int UdpPacketRouter::run()
{
    while (!m_stopRequested.load(std::memory_order_relaxed)) {
        if (!m_socket.waitForReadyRead(100))
            continue;

        while (m_socket.hasPendingDatagrams()) {
            const qint64 datagramSize = m_socket.pendingDatagramSize();
            if (datagramSize < 0) {
                qWarning() << "Cannot read pending UDP datagram:" << m_socket.errorString();
                continue;
            }

            QByteArray datagram(datagramSize, Qt::Uninitialized);
            if (m_socket.readDatagram(datagram.data(), datagram.size()) != datagram.size()) {
                qWarning() << "Could not read complete UDP datagram:"
                           << m_socket.errorString();
                continue;
            }

            routeDatagram(datagram);
        }
    }

    qInfo() << "Forwarded video packets:" << m_forwardedVideoPackets
            << "other packets:" << m_forwardedOtherPackets;
    return 0;
}

quint16 UdpPacketRouter::inputPort() const
{
    return m_inputPort;
}

quint64 UdpPacketRouter::forwardedVideoPackets() const
{
    return m_forwardedVideoPackets;
}

quint64 UdpPacketRouter::forwardedOtherPackets() const
{
    return m_forwardedOtherPackets;
}

bool UdpPacketRouter::routeDatagram(const QByteArray &datagram)
{
    if (m_socket.writeDatagram(datagram, m_outputAddress, m_outputPort) != datagram.size()) {
        qWarning().noquote() << QStringLiteral("UDP forwarding failed to %1:%2: %3")
                                    .arg(m_outputAddress.toString())
                                    .arg(m_outputPort)
                                    .arg(m_socket.errorString());
        return false;
    }

    if (isVideoPacket(datagram))
        ++m_forwardedVideoPackets;
    else
        ++m_forwardedOtherPackets;

    qInfo() << "Forwarded video packets:" << m_forwardedVideoPackets
            << "other packets:" << m_forwardedOtherPackets;

    return true;
}
