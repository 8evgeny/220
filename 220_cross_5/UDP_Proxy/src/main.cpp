#include "raw_video_config.h"
#include "raw_video_sender.h"
#include "rtp_mpegts_receiver.h"
#include "udp_packet_router.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QUdpSocket>

#include <atomic>
#include <csignal>
#include <memory>
#include <thread>

namespace {

std::atomic_bool stopRequested{false};
static_assert(std::atomic_bool::is_always_lock_free);

void handleSignal(int)
{
    stopRequested.store(true, std::memory_order_relaxed);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("UDP_Proxy"));

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    const QString configPath = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("config.ini"));
    RawVideoConfig config;
    QString error;
    if (!RawVideoConfig::load(configPath, config, error)) {
        qCritical().noquote() << error;
        return 1;
    }

    RawVideoSender sender(config.outputAddress, config.outputPort);
    std::unique_ptr<RtpMpegTsReceiver> receiver;
    int receiverResult = 0;
    std::thread receiverThread;
    quint16 videoPort = 0;
    if (config.convertVideoToRaw) {
        QUdpSocket videoPortProbe;
        if (!videoPortProbe.bind(QHostAddress::LocalHost, 0)) {
            qCritical() << "Cannot reserve local RTP/MPEG-TS port:"
                        << videoPortProbe.errorString();
            return 1;
        }
        videoPort = videoPortProbe.localPort();
        videoPortProbe.close();

        receiver = std::make_unique<RtpMpegTsReceiver>(videoPort, sender, &stopRequested);
        receiverThread = std::thread([&receiver, &receiverResult] {
            receiverResult = receiver->run();
            stopRequested.store(true, std::memory_order_relaxed);
        });
    }

    UdpPacketRouter router(config.inputPort, config.outputAddress, config.outputPort,
                           QHostAddress::LocalHost, videoPort, config.convertVideoToRaw,
                           stopRequested);
    if (!router.start()) {
        stopRequested.store(true, std::memory_order_relaxed);
        if (receiverThread.joinable())
            receiverThread.join();
        return 1;
    }
    router.run();
    stopRequested.store(true, std::memory_order_relaxed);
    if (receiverThread.joinable())
        receiverThread.join();
    return receiverResult;
}
