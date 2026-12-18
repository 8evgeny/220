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

    QUdpSocket outputReceiver;
    if (!check(outputReceiver.bind(QHostAddress::LocalHost, 0), "Cannot bind output test socket"))
        return 1;

    std::atomic_bool stopRequested{false};
    UdpPacketRouter router(0, 0, QHostAddress::LocalHost, outputReceiver.localPort(),
                           stopRequested);
    if (!check(router.start(), "Cannot start UDP packet router"))
        return 1;

    const QByteArray firstOtherPacket = QByteArray::fromHex("0a00120000000000000000000102");
    const QByteArray secondOtherPacket = QByteArray::fromHex("010203040506");
    const QByteArray thirdPacket = QByteArray::fromHex("80012147000000000000000047000000");

    std::thread source([&] {
        QUdpSocket sender;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        sender.writeDatagram(firstOtherPacket, QHostAddress::LocalHost, router.inputPort());
        sender.writeDatagram(secondOtherPacket, QHostAddress::LocalHost, router.inputPort());
        sender.writeDatagram(thirdPacket, QHostAddress::LocalHost, router.inputPort());
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        stopRequested.store(true, std::memory_order_relaxed);
    });

    const int result = router.run();
    source.join();
    if (!check(result == 0, "UDP packet router should stop successfully"))
        return 1;

    QByteArray received;
    if (!check(readDatagram(outputReceiver, received) && received == firstOtherPacket,
               "first datagram should be forwarded unchanged"))
        return 1;
    if (!check(readDatagram(outputReceiver, received) && received == secondOtherPacket,
               "second datagram should be forwarded unchanged"))
        return 1;
    if (!check(readDatagram(outputReceiver, received) && received == thirdPacket,
               "third datagram should be forwarded unchanged"))
        return 1;

    return 0;
}
