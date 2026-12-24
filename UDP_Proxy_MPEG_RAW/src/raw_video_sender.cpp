#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "raw_video_sender.h"

#include <QDebug>
#include <QUdpSocket>

#if defined(__linux__)
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/uio.h>
#endif

#include <array>
#include <chrono>
#include <cstring>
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
constexpr int VIDEO_BURST_SIZE = 16;

void appendLe16(QByteArray &packet, const quint16 value)
{
    packet.append(static_cast<char>(value & 0xFF));
    packet.append(static_cast<char>((value >> 8) & 0xFF));
}

#if defined(__linux__)
void writeLe16(char *destination, const quint16 value)
{
    destination[0] = static_cast<char>(value & 0xFF);
    destination[1] = static_cast<char>((value >> 8) & 0xFF);
}
#endif

QUdpSocket &rawVideoSocket()
{
    static thread_local QUdpSocket socket;
    return socket;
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
    QUdpSocket &socket = rawVideoSocket();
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
    ++m_timedFrames;
    const quint64 frameNumber = m_timedFrames;
    quint64 sendmmsgUs = 0;
    quint64 burstSleepUs = 0;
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
#if defined(__linux__)
    QUdpSocket &socket = rawVideoSocket();
    sockaddr_in destination {};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(m_port);
    destination.sin_addr.s_addr = htonl(m_address.toIPv4Address());
    const int socketDescriptor = static_cast<int>(socket.socketDescriptor());
    std::array<std::array<char, VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE>,
               VIDEO_BURST_SIZE> burstBuffers {};
    std::array<mmsghdr, VIDEO_BURST_SIZE> messages {};
    std::array<iovec, VIDEO_BURST_SIZE> vectors {};
#endif
#if !defined(__linux__)
    QByteArray packet(VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE, Qt::Uninitialized);
#endif
    for (int fragment = 0; fragment < fragmentCount; ) {
#if defined(__linux__)
        const int burstCount = qMin(VIDEO_BURST_SIZE, fragmentCount - fragment);
        for (int index = 0; index < burstCount; ++index) {
            char *buffer = burstBuffers[static_cast<size_t>(index)].data();
            writeLe16(buffer, 0);
            writeLe16(buffer + 2, 0x0300);
            writeLe16(buffer + 4, static_cast<quint16>(fragment + index));
            memcpy(buffer + VIDEO_HEADER_SIZE,
                   grayFrame.constData()
                       + static_cast<qsizetype>(fragment + index) * VIDEO_FRAGMENT_SIZE,
                   VIDEO_FRAGMENT_SIZE);
            vectors[static_cast<size_t>(index)] = {
                buffer, static_cast<size_t>(VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE)
            };
            messages[static_cast<size_t>(index)] = {};
            messages[static_cast<size_t>(index)].msg_hdr.msg_name = &destination;
            messages[static_cast<size_t>(index)].msg_hdr.msg_namelen = sizeof(destination);
            messages[static_cast<size_t>(index)].msg_hdr.msg_iov =
                &vectors[static_cast<size_t>(index)];
            messages[static_cast<size_t>(index)].msg_hdr.msg_iovlen = 1;
        }

        const auto sendStarted = std::chrono::steady_clock::now();
        int sent = static_cast<int>(
            ::sendmmsg(socketDescriptor, messages.data(), burstCount, 0));
        sendmmsgUs += static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - sendStarted).count());
        if (sent < 0)
            sent = 0;
        for (int index = sent; index < burstCount; ++index) {
            const QByteArray fallback = QByteArray::fromRawData(
                burstBuffers[static_cast<size_t>(index)].data(),
                VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE);
            if (!sendDatagram(fallback))
                return false;
        }
        fragment += burstCount;
#else
        packet.clear();
        appendLe16(packet, 0);
        appendLe16(packet, 0x0300);
        appendLe16(packet, static_cast<quint16>(fragment));
        packet.append(grayFrame.constData() + fragment * VIDEO_FRAGMENT_SIZE,
                      VIDEO_FRAGMENT_SIZE);
        if (!sendDatagram(packet))
            return false;
        ++fragment;
#endif
        if (m_burstDelayUs != 0 && fragment % VIDEO_BURST_SIZE == 0
            && fragment < fragmentCount) {
            const auto sleepStarted = std::chrono::steady_clock::now();
            std::this_thread::sleep_for(std::chrono::microseconds(m_burstDelayUs));
            burstSleepUs += static_cast<quint64>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - sleepStarted).count());
        }
    }

    m_sendmmsgUs += sendmmsgUs;
    m_burstSleepUs += burstSleepUs;
    if ((frameNumber % 25) == 0) {
        qInfo() << "Timing RAW sender frames" << frameNumber
                << "sendmmsg_avg_us" << m_sendmmsgUs / frameNumber
                << "burst_sleep_avg_us" << m_burstSleepUs / frameNumber;
    }
    return true;
}
