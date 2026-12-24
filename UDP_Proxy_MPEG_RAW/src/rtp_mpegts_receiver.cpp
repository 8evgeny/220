#include "rtp_mpegts_receiver.h"

#include "raw_video_sender.h"

#include <QDebug>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <memory>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

namespace {

constexpr int TV_RAW_WIDTH = 1280;
constexpr int TV_RAW_HEIGHT = 1024;
constexpr int IR_RAW_WIDTH = 640;
constexpr int IR_RAW_HEIGHT = 512;
constexpr qsizetype MAX_INPUT_QUEUE_BYTES = 4 * 1024 * 1024;
constexpr qsizetype MAX_RTP_REORDER_PACKETS = 32;

QString avErrorString(const int error)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(error, buffer, sizeof(buffer));
    return QString::fromLocal8Bit(buffer);
}

quint16 channelIdForStream(const AVStream *stream, const int ordinal)
{
    if (stream->codecpar->width == 640 && stream->codecpar->height == 512)
        return 3; // TPV grayscale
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
    int streamId = -1;
    quint16 channelId = 0;
    AVCodecContext *codecContext = nullptr;
    AVBufferRef *hwDeviceContext = nullptr;
    AVFrame *frame = nullptr;
    AVFrame *transferFrame = nullptr;
    AVFrame *rgaFrame = nullptr;
    AVFilterGraph *rgaGraph = nullptr;
    AVFilterContext *rgaSource = nullptr;
    AVFilterContext *rgaSink = nullptr;
    bool rgaUnavailable = false;
    SwsContext *swsContext = nullptr;
    quint64 decodedFrames = 0;
    quint64 decodeWaitUs = 0;
    quint64 transferUs = 0;
    quint64 rgaUs = 0;
    quint64 lumaCopyUs = 0;
    quint64 swsUs = 0;
    quint64 queuedFrames = 0;
    quint64 replacedFrames = 0;
    std::chrono::steady_clock::time_point firstDecodedAt;
    std::chrono::steady_clock::time_point lastDecodedAt;

    ~Decoder()
    {
        sws_freeContext(swsContext);
        avfilter_graph_free(&rgaGraph);
        av_frame_free(&rgaFrame);
        av_frame_free(&transferFrame);
        av_frame_free(&frame);
        av_buffer_unref(&hwDeviceContext);
        avcodec_free_context(&codecContext);
    }
};

RtpMpegTsReceiver::RtpMpegTsReceiver(RawVideoSender &sender,
                                     std::atomic_bool *stopRequested,
                                     const quint16 rawChannel)
    : m_sender(sender),
      m_stopRequested(stopRequested)
{
    Q_UNUSED(rawChannel);
}

RtpMpegTsReceiver::~RtpMpegTsReceiver()
{
    {
        std::lock_guard lock(m_outputMutex);
        m_outputStop = true;
        m_outputReady = false;
    }
    m_outputCondition.notify_all();
    if (m_outputThread.joinable())
        m_outputThread.join();

    {
        std::lock_guard lock(m_inputMutex);
        m_inputCondition.notify_all();
    }
    m_decoders.clear();
    if (m_formatContext)
        avformat_close_input(&m_formatContext);
    if (m_ioContext)
        avio_context_free(&m_ioContext);
}

int RtpMpegTsReceiver::interruptCallback(void *opaque)
{
    const auto *stopRequested = static_cast<std::atomic_bool *>(opaque);
    return stopRequested && stopRequested->load(std::memory_order_relaxed);
}

AVPixelFormat RtpMpegTsReceiver::chooseHardwareFormat(
    AVCodecContext *, const AVPixelFormat *formats)
{
    for (const AVPixelFormat *format = formats;
         format && *format != AV_PIX_FMT_NONE; ++format) {
        if (*format == AV_PIX_FMT_DRM_PRIME)
            return *format;
    }
    return formats ? formats[0] : AV_PIX_FMT_NONE;
}

int RtpMpegTsReceiver::readPacket(void *opaque, uint8_t *buffer, const int bufferSize)
{
    auto *receiver = static_cast<RtpMpegTsReceiver *>(opaque);
    std::unique_lock lock(receiver->m_inputMutex);
    while (receiver->m_inputQueue.empty()
           && (!receiver->m_stopRequested
               || !receiver->m_stopRequested->load(std::memory_order_relaxed))) {
        receiver->m_inputCondition.wait_for(lock, std::chrono::milliseconds(100));
    }

    if (receiver->m_inputQueue.empty())
        return AVERROR_EXIT;

    int copied = 0;
    while (copied < bufferSize && !receiver->m_inputQueue.empty()) {
        QByteArray &packet = receiver->m_inputQueue.front();
        const qsizetype available = packet.size() - receiver->m_inputOffset;
        const int count = qMin<qsizetype>(available, bufferSize - copied);
        memcpy(buffer + copied, packet.constData() + receiver->m_inputOffset, count);
        copied += count;
        receiver->m_inputOffset += count;
        receiver->m_inputQueuedBytes -= count;
        if (receiver->m_inputOffset == packet.size()) {
            receiver->m_inputQueue.pop_front();
            receiver->m_inputOffset = 0;
        }
    }
    return copied;
}

void RtpMpegTsReceiver::pushRtpDatagram(const QByteArray &datagram)
{
    if (datagram.size() < 12)
        return;

    const auto *bytes = reinterpret_cast<const uint8_t *>(datagram.constData());
    if ((bytes[0] & 0xC0) != 0x80 || (bytes[1] & 0x7F) != 33)
        return;

    qsizetype headerSize = 12 + static_cast<qsizetype>(bytes[0] & 0x0F) * 4;
    if (headerSize > datagram.size())
        return;
    if (bytes[0] & 0x10) {
        if (headerSize + 4 > datagram.size())
            return;
        const quint16 extensionWords = (static_cast<quint16>(bytes[headerSize + 2]) << 8)
                                       | bytes[headerSize + 3];
        headerSize += 4 + static_cast<qsizetype>(extensionWords) * 4;
        if (headerSize > datagram.size())
            return;
    }

    qsizetype payloadSize = datagram.size() - headerSize;
    if (bytes[0] & 0x20) {
        const quint8 padding = static_cast<quint8>(datagram.back());
        if (padding == 0 || padding > payloadSize)
            return;
        payloadSize -= padding;
    }
    if (payloadSize <= 0)
        return;

    bool validTransportStream = (payloadSize % 188) == 0;
    for (qsizetype offset = 0; validTransportStream && offset < payloadSize; offset += 188) {
        validTransportStream = static_cast<quint8>(datagram.at(headerSize + offset)) == 0x47;
    }
    if (!validTransportStream) {
        qWarning() << "Invalid MPEG-TS RTP payload:"
                   << "size" << payloadSize
                   << "first byte" << Qt::hex
                   << static_cast<quint8>(datagram.at(headerSize));
        return;
    }

    bool videoPidChanged = false;
    for (qsizetype offset = 0; offset < payloadSize; offset += 188) {
        const auto *ts = reinterpret_cast<const uint8_t *>(
            datagram.constData() + headerSize + offset);
        const int pid = ((ts[1] & 0x1F) << 8) | ts[2];
        if (pid == 256 || pid == 257) {
            const int previousPid =
                m_lastVideoPid.exchange(pid, std::memory_order_acq_rel);
            if (previousPid >= 0 && previousPid != pid) {
                qInfo() << "MPEG video PID changed:" << previousPid << "->" << pid;
                videoPidChanged = true;
                m_reopenRequested.store(true, std::memory_order_release);
            }
        }
    }

    const quint16 sequence = (static_cast<quint16>(bytes[2]) << 8) | bytes[3];
    const quint32 timestamp = (static_cast<quint32>(bytes[4]) << 24)
                              | (static_cast<quint32>(bytes[5]) << 16)
                              | (static_cast<quint32>(bytes[6]) << 8)
                              | bytes[7];
    {
        std::lock_guard lock(m_inputMutex);
        auto appendPayload = [this](QByteArray payload) {
            if (m_inputQueuedBytes + payload.size() > MAX_INPUT_QUEUE_BYTES) {
                m_inputQueue.clear();
                m_inputOffset = 0;
                m_inputQueuedBytes = 0;
                m_inputDiscontinuity.store(true, std::memory_order_release);
                qWarning() << "MPEG-TS input backlog dropped to keep latency bounded";
            }
            m_inputQueuedBytes += payload.size();
            m_inputQueue.emplace_back(std::move(payload));
        };
        auto flushReordered = [this, &appendPayload]() {
            while (true) {
                const auto packet = m_rtpReorderQueue.find(m_nextRtpSequence);
                if (packet == m_rtpReorderQueue.end())
                    break;
                appendPayload(std::move(packet->second));
                m_rtpReorderQueue.erase(packet);
                m_nextRtpSequence = static_cast<quint16>(m_nextRtpSequence + 1);
            }
        };
        QByteArray payload(datagram.constData() + headerSize, payloadSize);

        const bool timestampReset =
            m_haveRtpTimestamp && timestamp < m_lastRtpTimestamp
            && (m_lastRtpTimestamp - timestamp) > 90000;
        if (videoPidChanged || timestampReset) {
            // The sender restarts RTP sequence numbering when the MPEG
            // pipeline is recreated after a channel switch. Forget the old
            // reorder window before applying sequence checks, otherwise every
            // packet of the new stream is classified as late/duplicate.
            m_rtpReorderQueue.clear();
            m_haveRtpSequence = false;
            m_inputDiscontinuity.store(true, std::memory_order_release);
            m_reopenRequested.store(true, std::memory_order_release);
        }
        m_haveRtpTimestamp = true;
        m_lastRtpTimestamp = timestamp;

        if (!m_haveRtpSequence) {
            m_haveRtpSequence = true;
            m_nextRtpSequence = static_cast<quint16>(sequence + 1);
            appendPayload(std::move(payload));
        } else {
            const quint16 forwardDistance =
                static_cast<quint16>(sequence - m_nextRtpSequence);
            if (forwardDistance == 0) {
                appendPayload(std::move(payload));
                m_nextRtpSequence = static_cast<quint16>(m_nextRtpSequence + 1);
                flushReordered();
            } else if (forwardDistance < 0x8000u) {
                if (m_rtpReorderQueue.size() >= MAX_RTP_REORDER_PACKETS) {
                    qWarning() << "RTP reorder window exhausted at sequence"
                               << m_nextRtpSequence << "->" << sequence;
                    m_rtpReorderQueue.clear();
                    m_inputDiscontinuity.store(true, std::memory_order_release);
                    appendPayload(std::move(payload));
                    m_nextRtpSequence = static_cast<quint16>(sequence + 1);
                } else {
                    m_rtpReorderQueue.emplace(sequence, std::move(payload));
                }
            } else {
                qWarning() << "Late or duplicate RTP packet:" << sequence
                           << "expected" << m_nextRtpSequence;
                return;
            }
        }
    }
    m_inputCondition.notify_one();
}

bool RtpMpegTsReceiver::openInput()
{
    m_formatContext = avformat_alloc_context();
    if (!m_formatContext) {
        qCritical() << "Cannot allocate FFmpeg input context";
        return false;
    }
    m_formatContext->interrupt_callback.callback = &RtpMpegTsReceiver::interruptCallback;
    m_formatContext->interrupt_callback.opaque = m_stopRequested;

    constexpr int IO_BUFFER_SIZE = 64 * 1024;
    auto *ioBuffer = static_cast<uint8_t *>(av_malloc(IO_BUFFER_SIZE));
    if (!ioBuffer) {
        qCritical() << "Cannot allocate FFmpeg input buffer";
        return false;
    }
    m_ioContext = avio_alloc_context(ioBuffer, IO_BUFFER_SIZE, 0, this,
                                     &RtpMpegTsReceiver::readPacket, nullptr, nullptr);
    if (!m_ioContext) {
        av_free(ioBuffer);
        qCritical() << "Cannot allocate FFmpeg custom IO context";
        return false;
    }
    m_formatContext->pb = m_ioContext;
    m_formatContext->flags |= AVFMT_FLAG_CUSTOM_IO;

    const AVInputFormat *inputFormat = av_find_input_format("mpegts");
    const int result = avformat_open_input(&m_formatContext, nullptr, inputFormat, nullptr);
    if (result < 0) {
        qCritical().noquote() << "Cannot open MPEG-TS input:" << avErrorString(result);
        return false;
    }

    const int infoResult = avformat_find_stream_info(m_formatContext, nullptr);
    if (infoResult < 0) {
        qCritical().noquote() << "Cannot read MPEG-TS stream information:"
                              << avErrorString(infoResult);
        return false;
    }

    qInfo() << "Receiving RTP/MPEG-TS on the configured UDP input";
    return true;
}

bool RtpMpegTsReceiver::reopenInput()
{
    m_decoders.clear();
    if (m_formatContext) {
        // avformat_close_input() must not own/free the custom AVIOContext.
        m_formatContext->pb = nullptr;
        avformat_close_input(&m_formatContext);
    }
    if (m_ioContext)
        avio_context_free(&m_ioContext);
    m_ioContext = nullptr;

    {
        std::lock_guard lock(m_inputMutex);
        m_inputQueue.clear();
        m_inputOffset = 0;
        m_inputQueuedBytes = 0;
        m_rtpReorderQueue.clear();
        m_haveRtpSequence = false;
        m_haveRtpTimestamp = false;
    }
    m_lastVideoPid.store(-1, std::memory_order_release);
    {
        std::lock_guard lock(m_outputMutex);
        m_outputReady = false;
    }

    return openInput() && initializeDecoders();
}

bool RtpMpegTsReceiver::initializeDecoders()
{
    int videoOrdinal = 0;
    for (unsigned int index = 0; index < m_formatContext->nb_streams; ++index) {
        AVStream *stream = m_formatContext->streams[index];
        if (stream->codecpar->codec_type != AVMEDIA_TYPE_VIDEO)
            continue;

        const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);
        if (stream->codecpar->codec_id == AV_CODEC_ID_HEVC) {
            if (const AVCodec *mppCodec = avcodec_find_decoder_by_name("hevc_rkmpp")) {
                codec = mppCodec;
                qInfo() << "Using Rockchip MPP HEVC decoder for video stream PID"
                        << stream->id;
            } else {
                qWarning() << "hevc_rkmpp is unavailable; using the software HEVC decoder";
            }
        }
        if (!codec) {
            qWarning() << "No decoder for video stream PID" << stream->id;
            continue;
        }

        auto decoder = std::make_unique<Decoder>();
        decoder->streamIndex = static_cast<int>(index);
        decoder->streamId = stream->id;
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
        if (codec->name && QString::fromLatin1(codec->name) == QStringLiteral("hevc_rkmpp")) {
            const AVHWDeviceType deviceType = av_hwdevice_find_type_by_name("rkmpp");
            if (deviceType == AV_HWDEVICE_TYPE_NONE) {
                qWarning() << "FFmpeg has hevc_rkmpp but no rkmpp hardware device";
            } else {
                result = av_hwdevice_ctx_create(
                    &decoder->hwDeviceContext, deviceType, nullptr, nullptr, 0);
                if (result < 0) {
                    qWarning().noquote() << "Cannot create rkmpp hardware device:"
                                         << avErrorString(result);
                } else {
                    decoder->codecContext->hw_device_ctx =
                        av_buffer_ref(decoder->hwDeviceContext);
                    decoder->codecContext->get_format = &RtpMpegTsReceiver::chooseHardwareFormat;
                }
            }
        }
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
        decoder->transferFrame = av_frame_alloc();
        if (!decoder->transferFrame) {
            qWarning() << "Cannot allocate MPP transfer frame for PID" << stream->id;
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

    {
        std::lock_guard lock(m_outputMutex);
        m_outputStop = false;
    }
    m_outputThread = std::thread(&RtpMpegTsReceiver::outputLoop, this);

    const bool receivedSuccessfully = receivePackets();
    {
        std::lock_guard lock(m_outputMutex);
        m_outputStop = true;
        m_outputReady = false;
    }
    m_outputCondition.notify_all();
    if (m_outputThread.joinable())
        m_outputThread.join();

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
        if (m_reopenRequested.exchange(false, std::memory_order_acq_rel)
            && !reopenInput()) {
            qWarning() << "MPEG-TS input reopen failed after channel change";
            m_reopenRequested.store(true, std::memory_order_release);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        const int result = av_read_frame(m_formatContext, packet);
        if (result < 0) {
            if (m_stopRequested && m_stopRequested->load(std::memory_order_relaxed))
                break;
            qWarning().noquote() << "RTP/MPEG-TS read failed:" << avErrorString(result);
            m_reopenRequested.store(true, std::memory_order_release);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        const AVStream *stream =
            packet->stream_index >= 0
                    && packet->stream_index < static_cast<int>(m_formatContext->nb_streams)
                ? m_formatContext->streams[packet->stream_index]
                : nullptr;
        const auto decoder = std::find_if(
            m_decoders.begin(), m_decoders.end(),
            [packet, stream](const auto &candidate) {
                return candidate->streamIndex == packet->stream_index
                       && (!stream || candidate->streamId == stream->id);
            });
        if (decoder == m_decoders.end() && stream
            && stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_reopenRequested.store(true, std::memory_order_release);
        }
        if (m_inputDiscontinuity.exchange(false, std::memory_order_acq_rel))
            resetDecodersAfterDiscontinuity();

        if (decoder != m_decoders.end())
            decodePacket(**decoder, packet);

        av_packet_unref(packet);
    }

    av_packet_free(&packet);
    return receivedSuccessfully;
}

void RtpMpegTsReceiver::resetDecodersAfterDiscontinuity()
{
    avformat_flush(m_formatContext);
    for (const auto &decoder : m_decoders) {
        avcodec_flush_buffers(decoder->codecContext);
    }
    qWarning() << "RTP discontinuity: MPEG-TS and H.265 decoders flushed";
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
        const auto receiveStarted = std::chrono::steady_clock::now();
        const int result = avcodec_receive_frame(decoder.codecContext, decoder.frame);
        decoder.decodeWaitUs += static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - receiveStarted).count());
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
            return;
        if (result < 0) {
            qWarning().noquote() << "Video decode frame failed:" << avErrorString(result);
            return;
        }

        sendFrame(decoder, decoder.frame);
        ++decoder.decodedFrames;
        const auto decodedAt = std::chrono::steady_clock::now();
        if (decoder.decodedFrames == 1)
            decoder.firstDecodedAt = decodedAt;
        decoder.lastDecodedAt = decodedAt;
        if ((decoder.decodedFrames % 25) == 0) {
            const quint64 measuredFrames = decoder.decodedFrames;
            const auto decodedDurationUs =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    decoder.lastDecodedAt - decoder.firstDecodedAt).count();
            qInfo() << "Timing channel" << decoder.channelId
                    << "frames" << measuredFrames
                    << "decode_receive_avg_us" << decoder.decodeWaitUs / measuredFrames
                    << "transfer_avg_us"
                    << (decoder.transferUs / measuredFrames)
                    << "rga_avg_us" << (decoder.rgaUs / measuredFrames)
                    << "luma_copy_avg_us" << (decoder.lumaCopyUs / measuredFrames)
                    << "sws_avg_us" << (decoder.swsUs / measuredFrames)
                    << "fps"
                    << (measuredFrames > 1 && decodedDurationUs > 0
                            ? (static_cast<double>(measuredFrames - 1)
                               * 1000000.0 / decodedDurationUs)
                            : 0.0)
                    << "queued" << decoder.queuedFrames
                    << "replaced" << decoder.replacedFrames;
        }
        av_frame_unref(decoder.frame);
    }
}

bool RtpMpegTsReceiver::initializeRga(Decoder &decoder, const AVFrame *frame,
                                      const int outputWidth, const int outputHeight)
{
    if (decoder.rgaGraph)
        return true;
    if (decoder.rgaUnavailable || !frame->hw_frames_ctx) {
        decoder.rgaUnavailable = true;
        return false;
    }

    const char *pixelFormat = av_get_pix_fmt_name(
        static_cast<AVPixelFormat>(frame->format));
    if (!pixelFormat) {
        decoder.rgaUnavailable = true;
        return false;
    }

    decoder.rgaGraph = avfilter_graph_alloc();
    decoder.rgaFrame = av_frame_alloc();
    if (!decoder.rgaGraph || !decoder.rgaFrame) {
        qWarning() << "Cannot allocate the RGA filter graph";
        avfilter_graph_free(&decoder.rgaGraph);
        av_frame_free(&decoder.rgaFrame);
        decoder.rgaUnavailable = true;
        return false;
    }

    const AVFilter *bufferFilter = avfilter_get_by_name("buffer");
    const AVFilter *scaleFilter = avfilter_get_by_name("scale_rkrga");
    const AVFilter *downloadFilter = avfilter_get_by_name("hwdownload");
    const AVFilter *formatFilter = avfilter_get_by_name("format");
    const AVFilter *sinkFilter = avfilter_get_by_name("buffersink");
    if (!bufferFilter || !scaleFilter || !downloadFilter || !formatFilter || !sinkFilter) {
        qWarning() << "FFmpeg RGA filters are unavailable";
        decoder.rgaUnavailable = true;
        return false;
    }

    const QByteArray sourceArgs =
        QStringLiteral("video_size=%1x%2:pix_fmt=%3:time_base=1/1000:pixel_aspect=1/1")
            .arg(frame->width)
            .arg(frame->height)
            .arg(QString::fromLatin1(pixelFormat))
            .toLatin1();
    int result = avfilter_graph_create_filter(
        &decoder.rgaSource, bufferFilter, "rga_input",
        sourceArgs.constData(), nullptr, decoder.rgaGraph);
    if (result < 0) {
        qWarning().noquote() << "Cannot create RGA buffer source:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    AVBufferSrcParameters *sourceParameters = av_buffersrc_parameters_alloc();
    if (!sourceParameters) {
        qWarning() << "Cannot allocate RGA buffer source parameters";
        decoder.rgaUnavailable = true;
        return false;
    }
    sourceParameters->hw_frames_ctx = av_buffer_ref(frame->hw_frames_ctx);
    result = av_buffersrc_parameters_set(decoder.rgaSource, sourceParameters);
    av_free(sourceParameters);
    if (result < 0) {
        qWarning().noquote() << "Cannot configure RGA buffer source:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    const QByteArray scaleArgs =
        QStringLiteral("w=%1:h=%2:format=nv12")
            .arg(outputWidth)
            .arg(outputHeight)
            .toLatin1();
    AVFilterContext *scale = nullptr;
    result = avfilter_graph_create_filter(
        &scale, scaleFilter, "rga_scale",
        scaleArgs.constData(), nullptr, decoder.rgaGraph);
    if (result < 0) {
        qWarning().noquote() << "Cannot create scale_rkrga GRAY8 filter:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    AVFilterContext *download = nullptr;
    result = avfilter_graph_create_filter(
        &download, downloadFilter, "rga_download",
        nullptr, nullptr, decoder.rgaGraph);
    if (result < 0) {
        qWarning().noquote() << "Cannot create RGA hwdownload filter:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    AVFilterContext *format = nullptr;
    result = avfilter_graph_create_filter(
        &format, formatFilter, "rga_gray",
        "pix_fmts=nv12", nullptr, decoder.rgaGraph);
    if (result < 0) {
        qWarning().noquote() << "Cannot create GRAY8 format filter:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    result = avfilter_graph_create_filter(
        &decoder.rgaSink, sinkFilter, "rga_output",
        nullptr, nullptr, decoder.rgaGraph);
    if (result < 0
        || avfilter_link(decoder.rgaSource, 0, scale, 0) < 0
        || avfilter_link(scale, 0, download, 0) < 0
        || avfilter_link(download, 0, format, 0) < 0
        || avfilter_link(format, 0, decoder.rgaSink, 0) < 0
        || avfilter_graph_config(decoder.rgaGraph, nullptr) < 0) {
        qWarning() << "Cannot configure the RGA conversion filter graph";
        decoder.rgaUnavailable = true;
        return false;
    }

    qInfo() << "Hardware RGA scaling enabled (NV12 luma to RAW):"
            << frame->width << 'x' << frame->height
            << "->" << outputWidth << 'x' << outputHeight;
    return true;
}

bool RtpMpegTsReceiver::convertWithRga(Decoder &decoder, const AVFrame *frame)
{
    const int outputWidth = decoder.channelId == 4 ? TV_RAW_WIDTH : IR_RAW_WIDTH;
    const int outputHeight = decoder.channelId == 4 ? TV_RAW_HEIGHT : IR_RAW_HEIGHT;
    if (!initializeRga(decoder, frame, outputWidth, outputHeight))
        return false;

    av_frame_unref(decoder.rgaFrame);
    int result = av_buffersrc_add_frame_flags(
        decoder.rgaSource, const_cast<AVFrame *>(frame), AV_BUFFERSRC_FLAG_KEEP_REF);
    if (result < 0) {
        qWarning().noquote() << "Cannot submit frame to scale_rkrga:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }

    result = av_buffersink_get_frame(decoder.rgaSink, decoder.rgaFrame);
    if (result < 0) {
        qWarning().noquote() << "Cannot receive frame from scale_rkrga:"
                             << avErrorString(result);
        decoder.rgaUnavailable = true;
        return false;
    }
    return true;
}

void RtpMpegTsReceiver::sendFrame(Decoder &decoder, const AVFrame *frame)
{
    const int outputWidth = decoder.channelId == 4 ? TV_RAW_WIDTH : IR_RAW_WIDTH;
    const int outputHeight = decoder.channelId == 4 ? TV_RAW_HEIGHT : IR_RAW_HEIGHT;
    const AVFrame *sourceFrame = frame;
    bool convertedByRga = false;
    bool copiedNv12Luma = false;
    if (frame->format == AV_PIX_FMT_DRM_PRIME) {
        if (frame->width == outputWidth && frame->height == outputHeight) {
            av_frame_unref(decoder.transferFrame);
            const auto transferStarted = std::chrono::steady_clock::now();
            const int transferResult = av_hwframe_transfer_data(
                decoder.transferFrame, frame, 0);
            decoder.transferUs += static_cast<quint64>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - transferStarted).count());
            if (transferResult < 0) {
                qWarning().noquote()
                    << "Cannot transfer MPP frame to system memory:"
                    << avErrorString(transferResult);
                return;
            }
            sourceFrame = decoder.transferFrame;
            copiedNv12Luma = sourceFrame->format == AV_PIX_FMT_NV12;
        } else {
            const auto rgaStarted = std::chrono::steady_clock::now();
            const bool converted = convertWithRga(decoder, frame);
            decoder.rgaUs += static_cast<quint64>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - rgaStarted).count());
            if (converted) {
                sourceFrame = decoder.rgaFrame;
                convertedByRga = true;
            } else {
                av_frame_unref(decoder.transferFrame);
                const auto transferStarted = std::chrono::steady_clock::now();
                const int transferResult = av_hwframe_transfer_data(
                    decoder.transferFrame, frame, 0);
                decoder.transferUs += static_cast<quint64>(
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - transferStarted).count());
                if (transferResult < 0) {
                    qWarning().noquote()
                        << "Cannot transfer MPP frame to system memory:"
                        << avErrorString(transferResult);
                    return;
                }
                sourceFrame = decoder.transferFrame;
                copiedNv12Luma = sourceFrame->format == AV_PIX_FMT_NV12
                                 && sourceFrame->width == outputWidth
                                 && sourceFrame->height == outputHeight;
            }
        }
    }

    if (sourceFrame->width <= 0 || sourceFrame->height <= 0
        || sourceFrame->width > 65535 || sourceFrame->height > 65535) {
        qWarning() << "Skipping decoded frame with invalid dimensions:"
                   << sourceFrame->width << sourceFrame->height;
        return;
    }

    QByteArray grayFrame(static_cast<qsizetype>(outputWidth) * outputHeight,
                         Qt::Uninitialized);
    if (convertedByRga || copiedNv12Luma) {
        const auto copyStarted = std::chrono::steady_clock::now();
        for (int row = 0; row < outputHeight; ++row) {
            memcpy(grayFrame.data() + row * outputWidth,
                   sourceFrame->data[0] + row * sourceFrame->linesize[0],
                   outputWidth);
        }
        decoder.lumaCopyUs += static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - copyStarted).count());
    } else {
        decoder.swsContext = sws_getCachedContext(
            decoder.swsContext,
            sourceFrame->width, sourceFrame->height,
            static_cast<AVPixelFormat>(sourceFrame->format),
            outputWidth, outputHeight, AV_PIX_FMT_GRAY8,
            SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!decoder.swsContext) {
            qWarning() << "Cannot create grayscale video conversion context";
            return;
        }

        uint8_t *destination[4] = {
            reinterpret_cast<uint8_t *>(grayFrame.data()), nullptr, nullptr, nullptr
        };
        int destinationLinesize[4] = {outputWidth, 0, 0, 0};
        const auto swsStarted = std::chrono::steady_clock::now();
        const int rows = sws_scale(decoder.swsContext,
                                   sourceFrame->data, sourceFrame->linesize,
                                   0, sourceFrame->height,
                                   destination, destinationLinesize);
        decoder.swsUs += static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - swsStarted).count());
        if (rows != outputHeight) {
            qWarning() << "Incomplete grayscale frame conversion:" << rows
                       << "/" << outputHeight;
            return;
        }
    }

    {
        std::lock_guard lock(m_outputMutex);
        if (m_outputStop)
            return;
        if (m_outputReady)
            ++decoder.replacedFrames;
        m_pendingFrame = std::move(grayFrame);
        m_pendingWidth = outputWidth;
        m_pendingHeight = outputHeight;
        m_pendingChannel = decoder.channelId;
        m_outputReady = true;
        ++decoder.queuedFrames;
    }
    m_outputCondition.notify_one();
}

void RtpMpegTsReceiver::outputLoop()
{
    quint64 sentFrames = 0;
    quint64 sendUs = 0;
    std::chrono::steady_clock::time_point firstSentAt;
    std::chrono::steady_clock::time_point lastSentAt;
    while (true) {
        QByteArray frame;
        int width = 0;
        int height = 0;
        quint16 channel = 0;
        {
            std::unique_lock lock(m_outputMutex);
            m_outputCondition.wait(lock, [this] {
                return m_outputStop || m_outputReady;
            });
            if (m_outputStop)
                return;

            frame = std::move(m_pendingFrame);
            width = m_pendingWidth;
            height = m_pendingHeight;
            channel = m_pendingChannel;
            m_outputReady = false;
        }

        const auto sendStarted = std::chrono::steady_clock::now();
        const bool sent = m_sender.sendGrayFrame(channel, width, height, frame);
        sendUs += static_cast<quint64>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - sendStarted).count());
        ++sentFrames;
        const auto sentAt = std::chrono::steady_clock::now();
        if (sentFrames == 1)
            firstSentAt = sentAt;
        lastSentAt = sentAt;
        if ((sentFrames % 25) == 0) {
            const auto sentDurationUs =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    lastSentAt - firstSentAt).count();
            qInfo() << "Timing RAW output frames" << sentFrames
                    << "send_frame_avg_us" << sendUs / sentFrames
                    << "fps"
                    << (sentFrames > 1 && sentDurationUs > 0
                            ? (static_cast<double>(sentFrames - 1)
                               * 1000000.0 / sentDurationUs)
                            : 0.0);
        }
        if (!sent) {
            qWarning() << "Cannot send converted RAW frame for channel" << channel;
        }
    }
}
