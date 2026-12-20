#include "raw_video_generator.h"

#include "raw_video_sender.h"

#include <QDebug>
#include <QProcess>
#include <QThread>

namespace {

constexpr quint16 TEST_CHANNEL_ID = 4;
constexpr int TEST_WIDTH = 1280;
constexpr int TEST_HEIGHT = 1024;
constexpr int TEST_FRAME_SIZE = TEST_WIDTH * TEST_HEIGHT;

} // namespace

RawVideoGenerator::RawVideoGenerator(RawVideoSender &sender,
                                     std::atomic_bool &stopRequested)
    : m_sender(sender),
      m_stopRequested(stopRequested)
{
}

int RawVideoGenerator::run()
{
    QProcess gst;
    gst.setProgram(QStringLiteral("gst-launch-1.0"));
    gst.setArguments({
        QStringLiteral("-q"),
        QStringLiteral("videotestsrc"),
        QStringLiteral("is-live=true"),
        QStringLiteral("pattern=smpte"),
        QStringLiteral("!"),
        QStringLiteral("video/x-raw,format=GRAY8,width=1280,height=1024,framerate=25/1"),
        QStringLiteral("!"),
        QStringLiteral("fdsink"),
        QStringLiteral("fd=1"),
        QStringLiteral("sync=false")
    });
    gst.setProcessChannelMode(QProcess::SeparateChannels);
    gst.start();

    if (!gst.waitForStarted(3000)) {
        qCritical() << "Cannot start GStreamer test source:" << gst.errorString();
        return 1;
    }

    qInfo() << "RAW test source started: 1280x1024 grayscale at 25 FPS";
    QByteArray pending;
    quint64 frameNumber = 0;

    while (!m_stopRequested.load(std::memory_order_relaxed)) {
        gst.waitForReadyRead(100);
        pending.append(gst.readAllStandardOutput());
        gst.readAllStandardError();

        while (pending.size() >= TEST_FRAME_SIZE
               && !m_stopRequested.load(std::memory_order_relaxed)) {
            const QByteArray frame = pending.left(TEST_FRAME_SIZE);
            pending.remove(0, TEST_FRAME_SIZE);
            if (!m_sender.sendGrayFrame(TEST_CHANNEL_ID, TEST_WIDTH, TEST_HEIGHT, frame)) {
                qWarning() << "Cannot send RAW test frame; continuing with the next frame";
                QThread::msleep(10);
                continue;
            }
            ++frameNumber;
            qInfo() << "RAW test frames sent:" << frameNumber;
        }

        if (gst.state() == QProcess::NotRunning && pending.size() < TEST_FRAME_SIZE) {
            qCritical() << "GStreamer test source stopped unexpectedly";
            m_stopRequested.store(true, std::memory_order_relaxed);
            break;
        }
    }

    if (gst.state() != QProcess::NotRunning) {
        gst.terminate();
        if (!gst.waitForFinished(1000))
            gst.kill();
    }
    return 0;
}
