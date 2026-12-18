#include "raw_video_config.h"
#include "udp_packet_router.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>

#include <atomic>
#include <csignal>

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

    UdpPacketRouter router(config.inputPort, config.videoRelayPort,
                           QHostAddress(QStringLiteral("169.254.0.3")),
                           config.outputPort, stopRequested);
    if (!router.start())
        return 1;

    const int routerResult = router.run();
    stopRequested.store(true, std::memory_order_relaxed);
    return routerResult;
}
