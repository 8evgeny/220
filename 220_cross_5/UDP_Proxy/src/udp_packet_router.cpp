#include "udp_packet_router.h"

#include <QDebug>
#include <QVariant>

namespace {

constexpr qsizetype RTP_HEADER_MIN_SIZE = 12;
constexpr quint8 RTP_VERSION_MASK = 0xC0;
constexpr quint8 RTP_VERSION_2 = 0x80;
constexpr quint8 RTP_PAYLOAD_TYPE_MASK = 0x7F;
constexpr quint8 MPEG_TS_PAYLOAD_TYPE = 33;

bool isVideoPacket(const QByteArray &datagram)
{
    if (datagram.size() < RTP_HEADER_MIN_SIZE)
        return false;

    const auto firstByte = static_cast<quint8>(datagram.at(0));
    const auto secondByte = static_cast<quint8>(datagram.at(1));
    return (firstByte & RTP_VERSION_MASK) == RTP_VERSION_2
           && (secondByte & RTP_PAYLOAD_TYPE_MASK) == MPEG_TS_PAYLOAD_TYPE;
}

bool isNewControlPacket(const QByteArray &datagram)
{
    if (datagram.size() < 2)
        return false;

    const auto low = static_cast<quint8>(datagram.at(0));
    const auto high = static_cast<quint8>(datagram.at(1));
    const quint16 descriptor = static_cast<quint16>(low | (high << 8));

    switch (descriptor) {
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 40:
    case 41:
    case 42:
        return true;
    default:
        return false;
    }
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
            << "control packets:" << m_forwardedControlPackets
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

quint64 UdpPacketRouter::forwardedControlPackets() const
{
    return m_forwardedControlPackets;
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
    else if (isNewControlPacket(datagram))
        ++m_forwardedControlPackets;
    else
        ++m_forwardedOtherPackets;

    qInfo() << "Forwarded video packets:" << m_forwardedVideoPackets
            << "control packets:" << m_forwardedControlPackets
            << "other packets:" << m_forwardedOtherPackets;

    return true;
}
