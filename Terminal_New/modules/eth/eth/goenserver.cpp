#include "goenserver.h"

#include "socket/udpclient.h"

#include "tools/logger.h"
Q_LOGGING_CATEGORY(logGoenServer, "GoenServer")

#include "goen_global.h"

#define CMD_BUF_LEN     (1024)
#define FRAME_BUF_W     (1920)
#define FRAME_BUF_H     (1080)
#define FRAME_BUF_LEN   (FRAME_BUF_W * FRAME_BUF_H)
constexpr uint16_t RTP_FORWARD_PORT = 5017;

namespace {

uint16_t readLe16(const uint8_t *data)
{
    return static_cast<uint16_t>(data[0])
         | (static_cast<uint16_t>(data[1]) << 8);
}

} // namespace

GoenServer::GoenServer():
#ifdef PCAP
    PcapServer(),
#else
    UDPServer(),
#endif
    cmd_buf(new uint8_t[CMD_BUF_LEN]),
    cmd_rdy(new uint8_t[CMD_BUF_LEN]),
    cmd_length(0),
    cmd_ready(false),
    frame(new uint8_t[FRAME_BUF_LEN]),
    frame_buf(new uint8_t[FRAME_BUF_LEN]),
    frame_rdy(new uint8_t[FRAME_BUF_LEN]),
    frame_w(FRAME_BUF_W),
    frame_h(FRAME_BUF_H),
    frame_id(0),
    frame_num(0),
    frame_ready(false),
    m_wslTransmetter{new UDPClient},
    m_rtpForwarder{new UDPClient}
{
    if (!m_rtpForwarder->opn(SocketAddress(0, "0.0.0.0"),
                             SocketAddress(RTP_FORWARD_PORT, "127.0.0.1"))) {
        qCWarning(logGoenServer) << "Cannot open local RTP forwarding socket";
    }
    m_mirrorThread = std::thread(&GoenServer::mirrorLoop, this);
    // // std::string dst_ip = "172.27.251.53";
    // // std::string src_ip = "172.27.240.1";
    // std::string dst_ip = "192.168.0.6";
    // std::string src_ip = "192.168.0.5";
    // uint16_t dst_port = 21021;
    // m_wslTransmetter->opn(SocketAddress(39379, src_ip), SocketAddress(dst_port, dst_ip));
}

GoenServer::~GoenServer()
{
    cls();
    m_mirrorEnabled.store(false, std::memory_order_release);
    {
        std::lock_guard lock(m_mirrorMutex);
        m_mirrorStop = true;
        m_mirrorQueue.clear();
    }
    m_mirrorCondition.notify_all();
    if (m_mirrorThread.joinable())
        m_mirrorThread.join();
    {
        std::lock_guard lock(m_mirrorSocketMutex);
        m_wslTransmetter->cls();
    }
    m_rtpForwarder->cls();
    cmd_mutex.lock();
    cmd_mutex.unlock();
    delete [] cmd_buf;
    delete [] cmd_rdy;
    frame_mutex.lock();
    frame_mutex.unlock();
    delete [] frame;
    delete [] frame_buf;
    delete [] frame_rdy;
    delete m_wslTransmetter;
    delete m_rtpForwarder;
}
uint8_t * GoenServer::rcv_cmd(int & data_length)
{
    cmd_mutex.lock();
    if(!cmd_ready)
    {
        cmd_mutex.unlock();
        return nullptr;
    }
    data_length = cmd_length;
    uint8_t * tmp = cmd_rdy;
    cmd_rdy = cmd_buf;
    cmd_buf = tmp;
    cmd_ready = false;
    cmd_mutex.unlock();
    return cmd_rdy;
}
uint8_t * GoenServer::rcv_frame(int & w, int & h, int & id, int & num)
{
    frame_mutex.lock();
    if(!frame_ready)
    {
        frame_mutex.unlock();
        return nullptr;
    }
    w = frame_w;
    h = frame_h;
    id = frame_id;
    num = frame_num;
    uint8_t * tmp = frame_rdy;
    frame_rdy = frame_buf;
    frame_buf = tmp;
    frame_ready = false;
    frame_mutex.unlock();
    return frame_rdy;
}

void GoenServer::openMirror(const std::string src, const std::string dst)
{
    // std::string dst_ip = "172.27.251.53";
    // std::string src_ip = "172.27.240.1";
    // std::string dst_ip = "192.168.0.6";
    // std::string src_ip = "192.168.0.5";
    uint16_t dst_port = 21021;

    std::lock_guard lock(m_mirrorSocketMutex);
    if (m_wslTransmetter->is_open())
        m_wslTransmetter->cls();
    const bool opened = m_wslTransmetter->opn(
        SocketAddress(39379, src), SocketAddress(dst_port, dst));
    m_mirrorEnabled.store(opened, std::memory_order_release);
}

void GoenServer::enqueueMirror(const void *data, const int data_length)
{
    if (!m_mirrorEnabled.load(std::memory_order_acquire)
        || !data || data_length <= 0) {
        return;
    }

    std::vector<uint8_t> packet(static_cast<size_t>(data_length));
    memcpy(packet.data(), data, static_cast<size_t>(data_length));
    {
        std::lock_guard lock(m_mirrorMutex);
        constexpr size_t MIRROR_QUEUE_LIMIT = 2048;
        if (m_mirrorQueue.size() >= MIRROR_QUEUE_LIMIT)
            m_mirrorQueue.pop_front();
        m_mirrorQueue.push_back(std::move(packet));
    }
    m_mirrorCondition.notify_one();
}

void GoenServer::mirrorLoop()
{
    while (true) {
        std::vector<uint8_t> packet;
        {
            std::unique_lock lock(m_mirrorMutex);
            m_mirrorCondition.wait(lock, [this] {
                return m_mirrorStop || !m_mirrorQueue.empty();
            });
            if (m_mirrorStop)
                return;
            packet = std::move(m_mirrorQueue.front());
            m_mirrorQueue.pop_front();
        }

        std::lock_guard socketLock(m_mirrorSocketMutex);
        if (m_mirrorEnabled.load(std::memory_order_acquire)
            && m_wslTransmetter->is_open()) {
            m_wslTransmetter->send(packet.data(), static_cast<int>(packet.size()));
        }
    }
}

void GoenServer::handle(const SocketAddress &, const void * data, const int & data_length)
{
    if (!data || data_length < UDP_SRV_SRV_LEN)
        return;

    const auto *bytes = static_cast<const uint8_t *>(data);
    if (data_length >= 12
        && (bytes[0] & 0xC0) == 0x80
        && (bytes[1] & 0x7F) == 33) {
        if (!m_rtpForwarder->send(data, data_length))
            qCWarning(logGoenServer) << "Cannot forward RTP/MPEG-TS packet to local decoder";
        return;
    }

    if (readLe16(bytes) != 0)
        return;

    static int num = 0;
    static int w = 0;
    static int h = 0;
    static int id = 0;
    static int fragment = 0;
    static int fragments = 0;
    static bool frame_flag = false;
    const uint16_t flag = readLe16(bytes + sizeof(uint16_t));
    if ((flag == UDP_CMD_FLAG) && (data_length >= UDP_CMD_LEN))  // Command packet
    {
        cmd_mutex.lock();
        cmd_length = UDP_CMD_DATA_LEN;
        memcpy(cmd_buf, bytes + UDP_CMD_SRV_LEN, UDP_CMD_DATA_LEN);
        cmd_ready = true;
        cmd_mutex.unlock();
    }
    else if ((flag == UDP_SRV_FLAG) && (data_length >= UDP_SRV_LEN))  // Service packet
    {
        const uint16_t width = readLe16(bytes + 6);
        const uint16_t height = readLe16(bytes + 8);
        const uint64_t frameSize = static_cast<uint64_t>(width) * height;
        if (width == 0 || height == 0 || width > FRAME_BUF_W || height > FRAME_BUF_H
            || frameSize > FRAME_BUF_LEN
            || (frameSize % 1024 != 0 && frameSize % 1280 != 0)) {
            frame_flag = false;
            qCWarning(logGoenServer) << "Rejected invalid RAW frame header:"
                                     << width << "x" << height;
            return;
        }

        num = readLe16(bytes + 4);
        w = width;
        h = height;
        id = readLe16(bytes + 10);
        raw_fragment_size = 0;
        fragments = 0;
        fragment = -1;
        m_rawFrameStarted = std::chrono::steady_clock::now();

        frame_flag = true;

        /** Только MWIR канал */
        // if(id == 0x03u) {
            /* Переотправка заголовка видеокадра */
            enqueueMirror(data, data_length);
        // }
    }
    else if (frame_flag && (flag == UDP_VID_FLAG)
             && (data_length >= UDP_VID_SRV_LEN + 1024))  // Video packet
    {
        /** Только MWIR канал */
        // if(id == 0x03u) {
            /* Переотправка пакетов видеокадра */
            enqueueMirror(data, data_length);
        // }

        const int packetDataLength = data_length - UDP_VID_SRV_LEN;
        if (packetDataLength != 1024 && packetDataLength != 1280) {
            frame_flag = false;
            ++m_rawDroppedFrames;
            return;
        }
        if (raw_fragment_size == 0) {
            raw_fragment_size = packetDataLength;
            const uint64_t frameSize = static_cast<uint64_t>(w) * h;
            if (frameSize % raw_fragment_size != 0) {
                frame_flag = false;
                ++m_rawDroppedFrames;
                return;
            }
            fragments = static_cast<int>(frameSize / raw_fragment_size);
        } else if (raw_fragment_size != packetDataLength) {
            frame_flag = false;
            ++m_rawDroppedFrames;
            return;
        }

        const uint16_t fragmentNumber = readLe16(bytes + 4);
        // Check frame is continous (next_frame_fragment = prev_frame_fragment + 1)
        if (fragmentNumber != fragment + 1)
        {
            frame_flag = false;
            ++m_rawDroppedFrames;
            return;
        }
        fragment = fragmentNumber;
        // Check frame is not out of range
        if(fragment >= fragments)
        {
            frame_flag = false;
            return;
        }
        // Copy received fragment to frame container
        const int offset = fragment * raw_fragment_size;
        memcpy(frame + offset, bytes + UDP_VID_SRV_LEN, raw_fragment_size);
        // If received frame is ready then send it to process
        if(fragment == (fragments - 1))
        {
            frame_mutex.lock();
            frame_num = num;
            frame_w = w;
            frame_h = h;
            frame_id = id;
            uint8_t * tmp = frame_buf;
            frame_buf = frame;
            frame = tmp;
            frame_ready = true;
            frame_mutex.unlock();
            ++m_rawFramesAssembled;
            const auto completedAt = std::chrono::steady_clock::now();
            if (m_rawFramesAssembled == 1)
                m_rawFirstCompleted = completedAt;
            m_rawLastCompleted = completedAt;
            m_rawAssemblyUs += static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    completedAt - m_rawFrameStarted).count());
            m_rawFragments += static_cast<uint64_t>(fragments);
            if ((m_rawFramesAssembled % 25) == 0) {
//                qCInfo(logGoenServer) << "RAW frames assembled:"
//                                      << frame_w << "x" << frame_h
//                                      << "channel" << frame_id
//                                      << "number" << frame_num
//                                      << "count" << m_rawFramesAssembled
//                                      << "assembly_avg_us"
//                                      << (m_rawAssemblyUs / m_rawFramesAssembled)
//                                      << "fps"
//                                      << (m_rawFramesAssembled > 1
//                                              ? (static_cast<double>(
//                                                     m_rawFramesAssembled - 1)
//                                                 * 1000000.0
//                                                 / std::chrono::duration_cast<
//                                                       std::chrono::microseconds>(
//                                                       m_rawLastCompleted
//                                                           - m_rawFirstCompleted)
//                                                       .count())
//                                              : 0.0)
//                                      << "fragments" << m_rawFragments
//                                      << "dropped" << m_rawDroppedFrames;
            }
            frame_flag = false;
        }
    }
}
