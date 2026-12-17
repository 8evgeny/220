#include "raw_video_sender.h"

#include <QDebug>

namespace {

constexpr int VIDEO_FRAGMENT_SIZE = 5120;
constexpr qsizetype SERVICE_HEADER_SIZE = 12;
constexpr qsizetype VIDEO_HEADER_SIZE = 6;
constexpr qint64 MAX_TERMINAL_FRAME_SIZE = 1920LL * 1080LL;

void appendLe16(QByteArray &packet, quint16 value)
{
    packet.append(static_cast<char>(value & 0xFF));
    packet.append(static_cast<char>((value >> 8) & 0xFF));
}

} // namespace

RawVideoSender::RawVideoSender(const QHostAddress &address, const quint16 port)
    : m_address(address),
      m_port(port)
{
}

bool RawVideoSender::sendDatagram(const QByteArray &datagram)
{
    const qint64 written = m_socket.writeDatagram(datagram, m_address, m_port);
    if (written == datagram.size())
        return true;

    qWarning().noquote() << QStringLiteral("RawVideo UDP send failed to %1:%2: %3")
                                .arg(m_address.toString())
                                .arg(m_port)
                                .arg(m_socket.errorString());
    return false;
}

bool RawVideoSender::sendGrayFrame(const quint16 channelId, const int width, const int height,
                                   const QByteArray &grayFrame)
{
    if (width <= 0 || height <= 0 || width > 65535 || height > 65535) {
        qWarning() << "Dropping raw frame with invalid dimensions:" << width << height;
        return false;
    }

    const qint64 frameSize = static_cast<qint64>(width) * height;
    if (frameSize > MAX_TERMINAL_FRAME_SIZE || frameSize != grayFrame.size()
        || frameSize % VIDEO_FRAGMENT_SIZE != 0) {
        qWarning() << "Dropping raw frame incompatible with the Terminal UDP protocol:"
                   << width << "x" << height << "bytes:" << grayFrame.size();
        return false;
    }

    const quint16 frameNumber = m_frameNumber++;
    QByteArray serviceHeader;
    serviceHeader.reserve(SERVICE_HEADER_SIZE);
    appendLe16(serviceHeader, 0);
    appendLe16(serviceHeader, 0x0200);
    appendLe16(serviceHeader, frameNumber);
    appendLe16(serviceHeader, static_cast<quint16>(width));
    appendLe16(serviceHeader, static_cast<quint16>(height));
    appendLe16(serviceHeader, channelId);
    if (!sendDatagram(serviceHeader))
        return false;

    const int fragmentCount = static_cast<int>(frameSize / VIDEO_FRAGMENT_SIZE);
    for (int fragment = 0; fragment < fragmentCount; ++fragment) {
        QByteArray packet;
        packet.reserve(VIDEO_HEADER_SIZE + VIDEO_FRAGMENT_SIZE);
        appendLe16(packet, 0);
        appendLe16(packet, 0x0300);
        appendLe16(packet, static_cast<quint16>(fragment));
        packet.append(grayFrame.constData() + fragment * VIDEO_FRAGMENT_SIZE,
                      VIDEO_FRAGMENT_SIZE);
        if (!sendDatagram(packet))
            return false;
    }

    return true;
}
