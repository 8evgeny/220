#include "raw_video_sender.h"

#include <QDebug>
#include <QUdpSocket>

#include <chrono>
#include <thread>

namespace {

#ifdef NEW_PROTOCOL_ENABLED
// 1280 divides both 1280x1024 and 640x480 grayscale frames and keeps the
// complete UDP datagram well below the 1500-byte Ethernet MTU.
constexpr int VIDEO_FRAGMENT_SIZE = 1280;
#else
constexpr int VIDEO_FRAGMENT_SIZE = 1024;
#endif
constexpr qsizetype SERVICE_HEADER_SIZE = 12;
constexpr qsizetype VIDEO_HEADER_SIZE = 6;
// The terminal forwards every RAW fragment synchronously. Without pacing its
// receive buffer overflows and the terminal discards the incomplete frame.
constexpr int VIDEO_BURST_SIZE = 8;

void appendLe16(QByteArray &packet, const quint16 value)
{
    packet.append(static_cast<char>(value & 0xFF));
    packet.append(static_cast<char>((value >> 8) & 0xFF));
}

} // namespace

RawVideoSender::RawVideoSender(const QHostAddress &address, const quint16 port,
                               const quint32 burstDelayUs)
    : m_address(address),
      m_port(port),
      m_burstDelayUs(burstDelayUs)
{
}

bool RawVideoSender::sendDatagram(const QByteArray &datagram)
{
    thread_local QUdpSocket socket;
    if (socket.state() == QAbstractSocket::UnconnectedState
        && !socket.bind(QHostAddress::AnyIPv4, 0,
                        QAbstractSocket::ShareAddress
                            | QAbstractSocket::ReuseAddressHint)) {
        qWarning().noquote() << QStringLiteral("RAW video socket bind failed (error %1): %2")
                                    .arg(static_cast<int>(socket.error()))
                                    .arg(socket.errorString());
        return false;
    }

    qint64 written = socket.writeDatagram(datagram, m_address, m_port);
    if (written != datagram.size()) {
        const auto firstError = socket.error();
        const QString firstErrorString = socket.errorString();
        socket.abort();
        if (socket.bind(QHostAddress::AnyIPv4, 0,
                        QAbstractSocket::ShareAddress
                            | QAbstractSocket::ReuseAddressHint)) {
            written = socket.writeDatagram(datagram, m_address, m_port);
        }
        if (written == datagram.size())
            return true;

        qWarning().noquote()
            << QStringLiteral("RAW video send failed to %1:%2, size %3 "
                              "(first error %4: %5; current error %6: %7)")
                   .arg(m_address.toString())
                   .arg(m_port)
                   .arg(datagram.size())
                   .arg(static_cast<int>(firstError))
                   .arg(firstErrorString)
                   .arg(static_cast<int>(socket.error()))
                   .arg(socket.errorString());
        return false;
    }
    return true;
}

bool RawVideoSender::sendGrayFrame(const quint16 channelId, const int width, const int height,
                                   const QByteArray &grayFrame)
{
    const qint64 frameSize = static_cast<qint64>(width) * height;
    if (width <= 0 || height <= 0 || width > 65535 || height > 65535
        || frameSize != grayFrame.size() || frameSize % VIDEO_FRAGMENT_SIZE != 0) {
        qWarning() << "Skipping RAW frame with invalid protocol dimensions:"
                   << width << 'x' << height << "bytes:" << grayFrame.size();
        return false;
    }

    QByteArray serviceHeader;
    serviceHeader.reserve(SERVICE_HEADER_SIZE);
    appendLe16(serviceHeader, 0);
    appendLe16(serviceHeader, 0x0200);
    appendLe16(serviceHeader, m_frameNumber++);
    appendLe16(serviceHeader, static_cast<quint16>(width));
    appendLe16(serviceHeader, static_cast<quint16>(height));
    appendLe16(serviceHeader, channelId);
    if (!sendDatagram(serviceHeader))
        return false;

    const int fragmentCount = static_cast<int>(frameSize / VIDEO_FRAGMENT_SIZE);
    QByteArray packet(VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE, Qt::Uninitialized);
    for (int fragment = 0; fragment < fragmentCount; ++fragment) {
        packet.clear();
        appendLe16(packet, 0);
        appendLe16(packet, 0x0300);
        appendLe16(packet, static_cast<quint16>(fragment));
        packet.append(grayFrame.constData() + fragment * VIDEO_FRAGMENT_SIZE,
                      VIDEO_FRAGMENT_SIZE);
        if (!sendDatagram(packet))
            return false;
        if (m_burstDelayUs != 0 && (fragment + 1) % VIDEO_BURST_SIZE == 0
            && fragment + 1 < fragmentCount) {
            std::this_thread::sleep_for(std::chrono::microseconds(m_burstDelayUs));
        }
    }

    return true;
}
