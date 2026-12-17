#ifndef RTP_MPEGTS_RECEIVER_H
#define RTP_MPEGTS_RECEIVER_H

#include <atomic>
#include <memory>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

#include <QtGlobal>

class RawVideoSender;
class QTemporaryDir;

class RtpMpegTsReceiver
{
public:
    RtpMpegTsReceiver(quint16 port, RawVideoSender &sender,
                      std::atomic_bool *stopRequested);
    ~RtpMpegTsReceiver();

    bool initialize();
    int run();

private:
    struct Decoder;

    bool openInput();
    bool initializeDecoders();
    bool receivePackets();
    void decodePacket(Decoder &decoder, const AVPacket *packet);
    void drainDecoder(Decoder &decoder);
    void sendFrame(Decoder &decoder, const AVFrame *frame);
    static int interruptCallback(void *opaque);

    quint16 m_port;
    RawVideoSender &m_sender;
    std::atomic_bool *m_stopRequested;
    bool m_initialized = false;
    bool m_networkInitialized = false;
    AVFormatContext *m_formatContext = nullptr;
    std::vector<std::unique_ptr<Decoder>> m_decoders;
    QTemporaryDir *m_tempDirectory = nullptr;
};

#endif // RTP_MPEGTS_RECEIVER_H
