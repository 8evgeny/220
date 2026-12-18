#include "udp_packet_router.h"

#include <QDebug>
#include <QVariant>

namespace {

const QHostAddress kRawPassthroughSource(QStringLiteral("169.254.0.51"));
const QHostAddress kRawPassthroughDestination(QStringLiteral("169.254.0.3"));

} // namespace

UdpPacketRouter::UdpPacketRouter(const quint16 inputPort, const quint16 videoRelayPort,
                                 const QHostAddress &outputAddress, const quint16 outputPort,
                                 std::atomic_bool &stopRequested)
    : m_inputPort(inputPort),
      m_videoRelayPort(videoRelayPort),
      m_outputAddress(outputAddress),
      m_outputPort(outputPort),
      m_stopRequested(stopRequested)
{
}

bool UdpPacketRouter::start()
{
    if (m_inputPort == m_videoRelayPort) {
        qCritical() << "UDP input port and local video relay port must be different";
        return false;
    }

    if (!m_socket.bind(QHostAddress::AnyIPv4, m_inputPort)) {
        qCritical() << "Cannot bind UDP input port" << m_inputPort << ":"
                    << m_socket.errorString();
        return false;
    }

    m_socket.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption,
                             QVariant(1024 * 1024));
    m_inputPort = m_socket.localPort();
    qInfo() << "Listening for UDP packets on port" << m_inputPort
            << "and relaying video to localhost:" << m_videoRelayPort;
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
            QHostAddress sourceAddress;
            if (m_socket.readDatagram(datagram.data(), datagram.size(),
                                      &sourceAddress) != datagram.size()) {
                qWarning() << "Could not read complete UDP datagram:"
                           << m_socket.errorString();
                continue;
            }

            routeDatagram(datagram, sourceAddress);
        }
    }

    return 0;
}

quint16 UdpPacketRouter::inputPort() const
{
    return m_inputPort;
}

bool UdpPacketRouter::isRtpMpegTsDatagram(const QByteArray &datagram)
{
    if (datagram.size() < 12)
        return false;

    const auto *data = reinterpret_cast<const quint8 *>(datagram.constData());
    if ((data[0] >> 6) != 2 || (data[1] & 0x7F) != 33)
        return false;

    qsizetype payloadOffset = 12 + (data[0] & 0x0F) * 4;
    if (payloadOffset > datagram.size())
        return false;

    if ((data[0] & 0x10) != 0) {
        if (datagram.size() - payloadOffset < 4)
            return false;

        const quint16 extensionWords = static_cast<quint16>(
            (static_cast<quint16>(data[payloadOffset + 2]) << 8)
            | data[payloadOffset + 3]);
        const qsizetype extensionSize = 4 + static_cast<qsizetype>(extensionWords) * 4;
        if (extensionSize > datagram.size() - payloadOffset)
            return false;
        payloadOffset += extensionSize;
    }

    qsizetype payloadEnd = datagram.size();
    if ((data[0] & 0x20) != 0) {
        const quint8 paddingSize = data[datagram.size() - 1];
        if (paddingSize == 0 || paddingSize > payloadEnd - payloadOffset)
            return false;
        payloadEnd -= paddingSize;
    }

    return payloadEnd - payloadOffset >= 188 && data[payloadOffset] == 0x47;
}

bool UdpPacketRouter::isRawPassthroughSource(const QHostAddress &address)
{
    return address == kRawPassthroughSource;
}

bool UdpPacketRouter::routeDatagram(const QByteArray &datagram,
                                    const QHostAddress &sourceAddress)
{
    const bool rawPassthrough = isRawPassthroughSource(sourceAddress);
    const bool isVideo = !rawPassthrough && isRtpMpegTsDatagram(datagram);
    const QHostAddress destination = rawPassthrough
        ? kRawPassthroughDestination
        : (isVideo ? QHostAddress::LocalHost : m_outputAddress);
    const quint16 port = isVideo ? m_videoRelayPort : m_outputPort;

    if (m_socket.writeDatagram(datagram, destination, port) != datagram.size()) {
        qWarning().noquote() << QStringLiteral("UDP forwarding failed to %1:%2: %3")
                                    .arg(destination.toString())
                                    .arg(port)
                                    .arg(m_socket.errorString());
        return false;
    }

    return true;
}
