#ifndef RTP_MPEGTS_RECEIVER_H
#define RTP_MPEGTS_RECEIVER_H

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <memory>
#include <map>
#include <thread>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

#include <QByteArray>
#include <QtGlobal>

class RawVideoSender;

class RtpMpegTsReceiver
{
public:
    RtpMpegTsReceiver(RawVideoSender &sender, std::atomic_bool *stopRequested,
                      quint16 rawChannel);
    ~RtpMpegTsReceiver();

    void pushRtpDatagram(const QByteArray &datagram);
    bool initialize();
    int run();

private:
    struct Decoder;

    static int readPacket(void *opaque, uint8_t *buffer, int bufferSize);
    static AVPixelFormat chooseHardwareFormat(AVCodecContext *context,
                                              const AVPixelFormat *formats);
    bool openInput();
    bool reopenInput();
    bool initializeDecoders();
    bool receivePackets();
    void decodePacket(Decoder &decoder, const AVPacket *packet);
    void drainDecoder(Decoder &decoder);
    bool initializeRga(Decoder &decoder, const AVFrame *frame,
                       int outputWidth, int outputHeight);
    bool convertWithRga(Decoder &decoder, const AVFrame *frame);
    void sendFrame(Decoder &decoder, const AVFrame *frame);
    void resetDecodersAfterDiscontinuity();
    void outputLoop();
    static int interruptCallback(void *opaque);

    RawVideoSender &m_sender;
    std::atomic_bool *m_stopRequested;
    bool m_initialized = false;
    bool m_networkInitialized = false;
    AVFormatContext *m_formatContext = nullptr;
    AVIOContext *m_ioContext = nullptr;
    std::mutex m_inputMutex;
    std::condition_variable m_inputCondition;
    std::deque<QByteArray> m_inputQueue;
    qsizetype m_inputOffset = 0;
    qsizetype m_inputQueuedBytes = 0;
    std::vector<std::unique_ptr<Decoder>> m_decoders;
    bool m_haveRtpSequence = false;
    quint16 m_nextRtpSequence = 0;
    bool m_haveRtpTimestamp = false;
    quint32 m_lastRtpTimestamp = 0;
    std::map<quint16, QByteArray> m_rtpReorderQueue;
    std::atomic_bool m_inputDiscontinuity{false};
    std::atomic_bool m_reopenRequested{false};
    std::atomic_int m_lastVideoPid{-1};
    std::mutex m_outputMutex;
    std::condition_variable m_outputCondition;
    QByteArray m_pendingFrame;
    int m_pendingWidth = 0;
    int m_pendingHeight = 0;
    quint16 m_pendingChannel = 0;
    bool m_outputReady = false;
    bool m_outputStop = false;
    std::thread m_outputThread;
};

#endif // RTP_MPEGTS_RECEIVER_H
