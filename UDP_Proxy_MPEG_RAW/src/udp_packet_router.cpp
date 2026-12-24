#include "udp_packet_router.h"

#include "rtp_mpegts_receiver.h"

#include <QDebug>
#include <QVariant>

#include <cstring>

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

} // namespace

UdpPacketRouter::UdpPacketRouter(const quint16 inputPort,
                                 const QHostAddress &outputAddress, const quint16 outputPort,
                                 RtpMpegTsReceiver *receiver,
                                 std::atomic_bool &stopRequested)
    : m_inputPort(inputPort),
      m_outputAddress(outputAddress),
      m_outputPort(outputPort),
      m_receiver(receiver),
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
                             QVariant(8 * 1024 * 1024));
    m_inputPort = m_socket.localPort();
    qInfo() << "Listening for UDP packets on port" << m_inputPort
            << "and forwarding output to" << m_outputAddress << ':' << m_outputPort;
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
    constexpr auto channelCommandPrefix = "GOEN_RAW_CHANNEL=";
    if (m_receiver && datagram.startsWith(channelCommandPrefix)) {
        bool ok = false;
        const quint16 channel = datagram.mid(
                                    static_cast<qsizetype>(strlen(channelCommandPrefix)))
                                    .trimmed().toUShort(&ok);
        if (ok && (channel == 0 || channel == 3 || channel == 4)) {
            m_receiver->setRawChannel(channel);
            return true;
        }
    }

    const bool video = isVideoPacket(datagram);
    if (video && m_receiver) {
        m_receiver->pushRtpDatagram(datagram);
        ++m_forwardedVideoPackets;
        return true;
    }

    const QHostAddress &address = m_outputAddress;
    const quint16 port = m_outputPort;
    if (m_socket.writeDatagram(datagram, address, port) != datagram.size()) {
        qWarning().noquote() << QStringLiteral("UDP forwarding failed to %1:%2: %3")
                                    .arg(address.toString())
                                    .arg(port)
                                    .arg(m_socket.errorString());
        return false;
    }

    if (video)
        ++m_forwardedVideoPackets;
    else
        ++m_forwardedOtherPackets;

    qInfo() << "Forwarded video packets:" << m_forwardedVideoPackets
            << "other packets:" << m_forwardedOtherPackets;

    return true;
}
