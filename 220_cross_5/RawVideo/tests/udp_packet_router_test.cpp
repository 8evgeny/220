#include "udp_packet_router.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QUdpSocket>

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace {

bool check(const bool condition, const char *message)
{
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}

bool readDatagram(QUdpSocket &socket, QByteArray &datagram)
{
    if (!socket.waitForReadyRead(1000))
        return false;

    datagram.resize(static_cast<qsizetype>(socket.pendingDatagramSize()));
    return socket.readDatagram(datagram.data(), datagram.size()) == datagram.size();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    if (!check(UdpPacketRouter::isRawPassthroughSource(
                   QHostAddress(QStringLiteral("169.254.0.51"))),
               "configured raw passthrough source should be recognized")
        || !check(!UdpPacketRouter::isRawPassthroughSource(QHostAddress::LocalHost),
                   "other sources should not use raw passthrough"))
        return 1;

    QUdpSocket outputReceiver;
    QUdpSocket videoReceiver;
    if (!check(outputReceiver.bind(QHostAddress::LocalHost, 0), "Cannot bind output test socket")
        || !check(videoReceiver.bind(QHostAddress::LocalHost, 0), "Cannot bind video test socket"))
        return 1;

    std::atomic_bool stopRequested{false};
    UdpPacketRouter router(0, videoReceiver.localPort(), QHostAddress::LocalHost,
                           outputReceiver.localPort(), stopRequested);
    if (!check(router.start(), "Cannot start UDP packet router"))
        return 1;

    const QByteArray firstOtherPacket = QByteArray::fromHex("0a00120000000000000000000102");
    const QByteArray secondOtherPacket = QByteArray::fromHex("010203040506");
    QByteArray videoPacket(12 + 188, '\0');
    videoPacket[0] = static_cast<char>(0x80);
    videoPacket[1] = static_cast<char>(33);
    videoPacket[12] = static_cast<char>(0x47);

    std::thread source([&] {
        QUdpSocket sender;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        sender.writeDatagram(firstOtherPacket, QHostAddress::LocalHost, router.inputPort());
        sender.writeDatagram(videoPacket, QHostAddress::LocalHost, router.inputPort());
        sender.writeDatagram(secondOtherPacket, QHostAddress::LocalHost, router.inputPort());
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        stopRequested.store(true, std::memory_order_relaxed);
    });

    const int result = router.run();
    source.join();
    if (!check(result == 0, "UDP packet router should stop successfully"))
        return 1;

    QByteArray received;
    if (!check(readDatagram(outputReceiver, received) && received == firstOtherPacket,
               "first non-video datagram should be forwarded unchanged"))
        return 1;
    if (!check(readDatagram(outputReceiver, received) && received == secondOtherPacket,
               "second non-video datagram should be forwarded unchanged"))
        return 1;
    if (!check(!outputReceiver.hasPendingDatagrams(),
               "video datagram should not be sent to the configured output"))
        return 1;
    if (!check(readDatagram(videoReceiver, received) && received == videoPacket,
               "RTP/MPEG-TS datagram should be relayed unchanged to the decoder"))
        return 1;
    if (!check(!videoReceiver.hasPendingDatagrams(),
               "non-video datagrams should not be sent to the video decoder"))
        return 1;

    return 0;
}
