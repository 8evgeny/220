#include "rtp_mpegts_receiver.h"

#include "raw_video_sender.h"

#include <QDebug>
#include <QFile>
#include <QTemporaryDir>

#include <algorithm>
#include <memory>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libswscale/swscale.h>
}

namespace {

constexpr int TV_RAW_WIDTH = 1280;
constexpr int TV_RAW_HEIGHT = 1024;
constexpr int IR_RAW_WIDTH = 640;
constexpr int IR_RAW_HEIGHT = 480;

QString avErrorString(const int error)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(error, buffer, sizeof(buffer));
    return QString::fromLocal8Bit(buffer);
}

quint16 channelIdForStream(const AVStream *stream, const int ordinal)
{
    if (stream->id == 256)
        return 4; // TV grayscale
    if (stream->id == 257)
        return 3; // MWIR
    return ordinal == 0 ? 4 : 3;
}

} // namespace

struct RtpMpegTsReceiver::Decoder
{
    int streamIndex = -1;
    quint16 channelId = 0;
    AVCodecContext *codecContext = nullptr;
    AVFrame *frame = nullptr;
    SwsContext *swsContext = nullptr;

    ~Decoder()
    {
        sws_freeContext(swsContext);
        av_frame_free(&frame);
        avcodec_free_context(&codecContext);
    }
};

RtpMpegTsReceiver::RtpMpegTsReceiver(const quint16 port, RawVideoSender &sender,
                                     std::atomic_bool *stopRequested)
    : m_port(port),
      m_sender(sender),
      m_stopRequested(stopRequested),
      m_tempDirectory(new QTemporaryDir)
{
}

RtpMpegTsReceiver::~RtpMpegTsReceiver()
{
    m_decoders.clear();
    if (m_formatContext)
        avformat_close_input(&m_formatContext);
    delete m_tempDirectory;
}

int RtpMpegTsReceiver::interruptCallback(void *opaque)
{
    const auto *stopRequested = static_cast<std::atomic_bool *>(opaque);
    return stopRequested && stopRequested->load(std::memory_order_relaxed);
}

bool RtpMpegTsReceiver::openInput()
{
    if (!m_tempDirectory || !m_tempDirectory->isValid()) {
        qCritical() << "Cannot create temporary directory for RTP/MPEG-TS SDP";
        return false;
    }

    const QString sdpPath = m_tempDirectory->filePath(QStringLiteral("input.sdp"));
    QFile sdpFile(sdpPath);
    if (!sdpFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCritical() << "Cannot create RTP/MPEG-TS SDP:" << sdpFile.errorString();
        return false;
    }

    const QByteArray sdp = QStringLiteral(
        "v=0\n"
        "c=IN IP4 0.0.0.0\n"
        "m=video %1 RTP/AVP 33\n"
        "a=rtpmap:33 MP2T/90000\n")
                               .arg(m_port)
                               .toLatin1();
    if (sdpFile.write(sdp) != sdp.size()) {
        qCritical() << "Cannot write RTP/MPEG-TS SDP:" << sdpFile.errorString();
        return false;
    }
    sdpFile.close();

    m_formatContext = avformat_alloc_context();
    if (!m_formatContext) {
        qCritical() << "Cannot allocate FFmpeg input context";
        return false;
    }
    m_formatContext->interrupt_callback.callback = &RtpMpegTsReceiver::interruptCallback;
    m_formatContext->interrupt_callback.opaque = m_stopRequested;

    AVDictionary *options = nullptr;
    av_dict_set(&options, "protocol_whitelist", "file,rtp,udp", 0);
    av_dict_set(&options, "overrun_nonfatal", "1", 0);
    av_dict_set(&options, "buffer_size", "1000000", 0);
    av_dict_set(&options, "probesize", "10000000", 0);
    av_dict_set(&options, "analyzeduration", "5000000", 0);

    const QByteArray inputPath = sdpPath.toLocal8Bit();
    int result = avformat_open_input(&m_formatContext, inputPath.constData(), nullptr, &options);
    av_dict_free(&options);
    if (result < 0) {
        qCritical().noquote() << "Cannot open RTP/MPEG-TS input:" << avErrorString(result);
        return false;
    }

    result = avformat_find_stream_info(m_formatContext, nullptr);
    if (result < 0) {
        qCritical().noquote() << "Cannot read MPEG-TS stream information:" << avErrorString(result);
        return false;
    }

    qInfo() << "Receiving RTP/MPEG-TS on UDP port" << m_port;
    return true;
}

bool RtpMpegTsReceiver::initializeDecoders()
{
    int videoOrdinal = 0;
    for (unsigned int index = 0; index < m_formatContext->nb_streams; ++index) {
        AVStream *stream = m_formatContext->streams[index];
        if (stream->codecpar->codec_type != AVMEDIA_TYPE_VIDEO)
            continue;

        const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);
        if (!codec) {
            qWarning() << "No decoder for video stream PID" << stream->id;
            continue;
        }

        auto decoder = std::make_unique<Decoder>();
        decoder->streamIndex = static_cast<int>(index);
        decoder->channelId = channelIdForStream(stream, videoOrdinal++);
        decoder->codecContext = avcodec_alloc_context3(codec);
        if (!decoder->codecContext) {
            qWarning() << "Cannot allocate decoder for video stream PID" << stream->id;
            continue;
        }

        int result = avcodec_parameters_to_context(decoder->codecContext, stream->codecpar);
        if (result < 0) {
            qWarning().noquote() << "Cannot copy codec parameters:" << avErrorString(result);
            continue;
        }
        decoder->codecContext->thread_count = 0;
        decoder->codecContext->thread_type = FF_THREAD_SLICE;
        decoder->codecContext->flags |= AV_CODEC_FLAG_LOW_DELAY;

        result = avcodec_open2(decoder->codecContext, codec, nullptr);
        if (result < 0) {
            qWarning().noquote() << "Cannot open decoder for PID" << stream->id
                                 << ":" << avErrorString(result);
            continue;
        }

        decoder->frame = av_frame_alloc();
        if (!decoder->frame) {
            qWarning() << "Cannot allocate decoded frame for PID" << stream->id;
            continue;
        }

        qInfo() << "Video stream PID" << stream->id
                << "codec" << codec->name
                << "-> raw channel" << decoder->channelId;
        m_decoders.push_back(std::move(decoder));
    }

    if (m_decoders.empty()) {
        qCritical() << "MPEG-TS contains no decodable video streams";
        return false;
    }
    return true;
}

bool RtpMpegTsReceiver::initialize()
{
    if (m_initialized)
        return true;

    av_log_set_level(AV_LOG_WARNING);
    if (avformat_network_init() < 0) {
        qCritical() << "FFmpeg network initialization failed";
        return false;
    }
    m_networkInitialized = true;

    if (!openInput() || !initializeDecoders()) {
        avformat_network_deinit();
        m_networkInitialized = false;
        return false;
    }

    m_initialized = true;
    return true;
}

int RtpMpegTsReceiver::run()
{
    if (!initialize())
        return 1;

    const bool receivedSuccessfully = receivePackets();
    if (m_networkInitialized) {
        avformat_network_deinit();
        m_networkInitialized = false;
    }
    return receivedSuccessfully ? 0 : 1;
}

bool RtpMpegTsReceiver::receivePackets()
{
    AVPacket *packet = av_packet_alloc();
    if (!packet) {
        qCritical() << "Cannot allocate FFmpeg packet";
        return false;
    }

    bool receivedSuccessfully = true;
    while (!m_stopRequested || !m_stopRequested->load(std::memory_order_relaxed)) {
        const int result = av_read_frame(m_formatContext, packet);
        if (result < 0) {
            if (m_stopRequested && m_stopRequested->load(std::memory_order_relaxed))
                break;
            qWarning().noquote() << "RTP/MPEG-TS read failed:" << avErrorString(result);
            receivedSuccessfully = false;
            break;
        }

        const auto decoder = std::find_if(
            m_decoders.begin(), m_decoders.end(),
            [packet](const auto &candidate) {
                return candidate->streamIndex == packet->stream_index;
            });
        if (decoder != m_decoders.end())
            decodePacket(**decoder, packet);

        av_packet_unref(packet);
    }

    av_packet_free(&packet);
    return receivedSuccessfully;
}

void RtpMpegTsReceiver::decodePacket(Decoder &decoder, const AVPacket *packet)
{
    int result = avcodec_send_packet(decoder.codecContext, packet);
    if (result == AVERROR(EAGAIN)) {
        drainDecoder(decoder);
        result = avcodec_send_packet(decoder.codecContext, packet);
    }
    if (result < 0) {
        qWarning().noquote() << "Video decode packet failed:" << avErrorString(result);
        return;
    }

    drainDecoder(decoder);
}

void RtpMpegTsReceiver::drainDecoder(Decoder &decoder)
{
    while (true) {
        const int result = avcodec_receive_frame(decoder.codecContext, decoder.frame);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
            return;
        if (result < 0) {
            qWarning().noquote() << "Video decode frame failed:" << avErrorString(result);
            return;
        }

        sendFrame(decoder, decoder.frame);
        av_frame_unref(decoder.frame);
    }
}

void RtpMpegTsReceiver::sendFrame(Decoder &decoder, const AVFrame *frame)
{
    if (frame->width <= 0 || frame->height <= 0
        || frame->width > 65535 || frame->height > 65535) {
        qWarning() << "Skipping decoded frame with invalid dimensions:"
                   << frame->width << frame->height;
        return;
    }

    decoder.swsContext = sws_getCachedContext(
        decoder.swsContext,
        frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
        decoder.channelId == 4 ? TV_RAW_WIDTH : IR_RAW_WIDTH,
        decoder.channelId == 4 ? TV_RAW_HEIGHT : IR_RAW_HEIGHT,
        AV_PIX_FMT_GRAY8,
        SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!decoder.swsContext) {
        qWarning() << "Cannot create grayscale video conversion context";
        return;
    }

    const int outputWidth = decoder.channelId == 4 ? TV_RAW_WIDTH : IR_RAW_WIDTH;
    const int outputHeight = decoder.channelId == 4 ? TV_RAW_HEIGHT : IR_RAW_HEIGHT;
    QByteArray grayFrame(static_cast<qsizetype>(outputWidth) * outputHeight,
                         Qt::Uninitialized);
    uint8_t *destination[4] = {
        reinterpret_cast<uint8_t *>(grayFrame.data()), nullptr, nullptr, nullptr
    };
    int destinationLinesize[4] = {outputWidth, 0, 0, 0};
    const int rows = sws_scale(decoder.swsContext,
                               frame->data, frame->linesize,
                               0, frame->height,
                               destination, destinationLinesize);
    if (rows != outputHeight) {
        qWarning() << "Incomplete grayscale frame conversion:" << rows << "/" << outputHeight;
        return;
    }

    m_sender.sendGrayFrame(decoder.channelId, outputWidth, outputHeight, grayFrame);
}
