#include "raw_video_sender.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QUdpSocket>

#include <iostream>

namespace {

quint16 readLe16(const QByteArray &packet, qsizetype offset)
{
    return static_cast<quint8>(packet[offset])
         | (static_cast<quint16>(static_cast<quint8>(packet[offset + 1])) << 8);
}

bool check(bool condition, const char *message)
{
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QUdpSocket receiver;
    if (!receiver.bind(QHostAddress::LocalHost, 0)) {
        std::cerr << "Could not bind test receiver\n";
        return 1;
    }

    RawVideoSender sender(QHostAddress::LocalHost, receiver.localPort());
    QByteArray frame(5120, 'R');
    if (!check(sender.sendGrayFrame(4, 80, 64, frame), "valid frame should send"))
        return 1;

    if (!check(receiver.waitForReadyRead(1000), "service header should arrive"))
        return 1;
    QByteArray serviceHeader;
    serviceHeader.resize(static_cast<qsizetype>(receiver.pendingDatagramSize()));
    receiver.readDatagram(serviceHeader.data(), serviceHeader.size());
    if (!check(serviceHeader.size() == 12, "service header should be 12 bytes"))
        return 1;
    if (!check(readLe16(serviceHeader, 0) == 0
                && readLe16(serviceHeader, 2) == 0x0200
                && readLe16(serviceHeader, 4) == 0
                && readLe16(serviceHeader, 6) == 80
                && readLe16(serviceHeader, 8) == 64
                && readLe16(serviceHeader, 10) == 4,
                "service header fields should match the GOEN protocol"))
        return 1;

    if (!check(receiver.waitForReadyRead(1000), "video fragment should arrive"))
        return 1;
    QByteArray videoPacket;
    videoPacket.resize(static_cast<qsizetype>(receiver.pendingDatagramSize()));
    receiver.readDatagram(videoPacket.data(), videoPacket.size());
    if (!check(videoPacket.size() == 5126, "video fragment should be 5126 bytes"))
        return 1;
    if (!check(readLe16(videoPacket, 0) == 0
                && readLe16(videoPacket, 2) == 0x0300
                && readLe16(videoPacket, 4) == 0,
                "video fragment header should match the GOEN protocol"))
        return 1;
    if (!check(videoPacket.mid(6) == frame, "video fragment payload should match the raw frame"))
        return 1;

    if (!check(!sender.sendGrayFrame(4, 81, 64, QByteArray(81 * 64, 'X')),
                "non-fragment-aligned frames should be rejected"))
        return 1;

    return 0;
}
