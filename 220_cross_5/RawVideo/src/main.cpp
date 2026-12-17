#include "raw_video_config.h"
#include "raw_video_sender.h"
#include "rtp_mpegts_receiver.h"
#include "udp_packet_router.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>

#include <atomic>
#include <csignal>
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
    QCoreApplication::setApplicationName(QStringLiteral("RawVideo"));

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

    UdpPacketRouter router(config.inputPort, config.videoRelayPort,
                           config.outputAddress, config.outputPort, stopRequested);
    if (!router.start())
        return 1;

    int receiverResult = 1;
    std::thread receiverThread([&] {
        RawVideoSender sender(config.outputAddress, config.outputPort);
        RtpMpegTsReceiver receiver(config.videoRelayPort, sender, &stopRequested);
        receiverResult = receiver.run();
        if (receiverResult != 0)
            stopRequested.store(true, std::memory_order_relaxed);
    });

    const int routerResult = router.run();
    stopRequested.store(true, std::memory_order_relaxed);
    receiverThread.join();
    return routerResult != 0 ? routerResult : receiverResult;
}
