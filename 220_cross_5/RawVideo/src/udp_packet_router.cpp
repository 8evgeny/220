#include "udp_packet_router.h"

#include <QDebug>
#include <QVariant>

UdpPacketRouter::UdpPacketRouter(const quint16 inputPort, const quint16 videoRelayPort,
                                 const QHostAddress &outputAddress, const quint16 outputPort,
                                 std::atomic_bool &stopRequested)
    : m_inputPort(inputPort),
      m_outputAddress(outputAddress),
      m_outputPort(outputPort),
      m_stopRequested(stopRequested)
{
    Q_UNUSED(videoRelayPort);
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

    return 0;
}

quint16 UdpPacketRouter::inputPort() const
{
    return m_inputPort;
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

    return true;
}
