#include "eth/goenserver.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QUdpSocket>

#include <chrono>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

namespace {

void appendLe16(QByteArray &packet, const uint16_t value)
{
    packet.append(static_cast<char>(value & 0xFF));
    packet.append(static_cast<char>((value >> 8) & 0xFF));
}

bool check(const bool condition, const char *message)
{
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    Socket::init_sockets();

    QUdpSocket portProbe;
    if (!check(portProbe.bind(QHostAddress::LocalHost, 0), "Cannot reserve test UDP port"))
        return 1;
    const uint16_t port = portProbe.localPort();
    portProbe.close();

    GoenServer server;
    if (!check(server.opn(SocketAddress(port, std::string("0.0.0.0"))),
               "Cannot start GOEN UDP receiver"))
        return 1;

    QUdpSocket sender;
    const QByteArray frame(5120, 'R');
    QByteArray serviceHeader;
    appendLe16(serviceHeader, 0);
    appendLe16(serviceHeader, 0x0200);
    appendLe16(serviceHeader, 73);
    appendLe16(serviceHeader, 80);
    appendLe16(serviceHeader, 64);
    appendLe16(serviceHeader, 4);

    QByteArray videoFragment;
    appendLe16(videoFragment, 0);
    appendLe16(videoFragment, 0x0300);
    appendLe16(videoFragment, 0);
    videoFragment.append(frame);

    if (!check(sender.writeDatagram(serviceHeader, QHostAddress::LocalHost, port)
                   == serviceHeader.size(),
               "Cannot send GOEN raw-video service header")
        || !check(sender.writeDatagram(videoFragment, QHostAddress::LocalHost, port)
                      == videoFragment.size(),
                  "Cannot send GOEN raw-video fragment"))
        return 1;

    uint8_t *receivedFrame = nullptr;
    int width = 0;
    int height = 0;
    int channelId = 0;
    int frameNumber = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (std::chrono::steady_clock::now() < deadline) {
        receivedFrame = server.rcv_frame(width, height, channelId, frameNumber);
        if (receivedFrame)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    const bool frameReceived = check(receivedFrame != nullptr,
                                     "GOEN receiver did not assemble the raw frame");
    const bool metadataMatches = check(width == 80 && height == 64
                                           && channelId == 4 && frameNumber == 73,
                                       "GOEN receiver returned incorrect frame metadata");
    const bool pixelsMatch = receivedFrame
                             && check(std::memcmp(receivedFrame, frame.constData(),
                                                  static_cast<size_t>(frame.size())) == 0,
                                      "GOEN receiver returned incorrect grayscale pixels");

    server.cls();
    Socket::deinit_sockets();
    return frameReceived && metadataMatches && pixelsMatch ? 0 : 1;
}
