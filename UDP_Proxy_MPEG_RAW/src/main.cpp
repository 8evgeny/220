#include "raw_video_config.h"
#include "raw_video_generator.h"
#include "raw_video_sender.h"
#include "rtp_mpegts_receiver.h"
#include "udp_packet_router.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>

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

    RawVideoSender sender(config.outputAddress, config.outputPort, config.rawBurstDelayUs);
    if (config.testRaw) {
        RawVideoGenerator generator(sender, stopRequested);
        return generator.run();
    }

    std::unique_ptr<RtpMpegTsReceiver> receiver;
    int receiverResult = 0;
    std::thread receiverThread;
    if (config.convertVideoToRaw)
        receiver = std::make_unique<RtpMpegTsReceiver>(
            sender, &stopRequested, config.rawChannel);

    UdpPacketRouter router(config.inputPort, config.outputAddress, config.outputPort,
                           receiver.get(), stopRequested);
    if (!router.start()) {
        stopRequested.store(true, std::memory_order_relaxed);
        if (receiverThread.joinable())
            receiverThread.join();
        return 1;
    }
    if (receiver) {
        receiverThread = std::thread([&receiver, &receiverResult] {
            receiverResult = receiver->run();
            stopRequested.store(true, std::memory_order_relaxed);
        });
    }
    router.run();
    stopRequested.store(true, std::memory_order_relaxed);
    if (receiverThread.joinable())
        receiverThread.join();
    return receiverResult;
}
