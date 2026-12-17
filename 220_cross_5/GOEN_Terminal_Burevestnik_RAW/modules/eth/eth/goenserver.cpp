#include "goenserver.h"

#include "socket/udpclient.h"

#include "tools/logger.h"
Q_LOGGING_CATEGORY(logGoenServer, "GoenServer")

#include "goen_global.h"

#define CMD_BUF_LEN     (1024)
#define FRAME_BUF_W     (1920)
#define FRAME_BUF_H     (1080)
#define FRAME_BUF_LEN   (FRAME_BUF_W * FRAME_BUF_H)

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
    m_wslTransmetter{new UDPClient}
{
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
    m_wslTransmetter->cls();
    cmd_mutex.lock();
    cmd_mutex.unlock();
    delete [] cmd_buf;
    delete [] cmd_rdy;
    frame_mutex.lock();
    frame_mutex.unlock();
    delete [] frame;
    delete [] frame_buf;
    delete [] frame_rdy;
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

    if(m_wslTransmetter->is_open()) {
        m_wslTransmetter->cls();
    }
    m_wslTransmetter->opn(SocketAddress(39379, src), SocketAddress(dst_port, dst));
}

void GoenServer::handle(const SocketAddress &, const void * data, const int & data_length)
{
    if (!data || data_length < UDP_SRV_SRV_LEN)
        return;

    const auto *bytes = static_cast<const uint8_t *>(data);
    if (readLe16(bytes) != 0)
        return;

    const uint16_t flag = readLe16(bytes + sizeof(uint16_t));
    if (flag == UDP_CMD_FLAG && data_length >= UDP_CMD_LEN)
    {
        cmd_mutex.lock();
        cmd_length = UDP_CMD_DATA_LEN;
        memcpy(cmd_buf, bytes + UDP_CMD_SRV_LEN, UDP_CMD_DATA_LEN);
        cmd_ready = true;
        cmd_mutex.unlock();
        return;
    }

    if (flag == UDP_SRV_FLAG) {
        m_frameActive = false;
        if (data_length < UDP_SRV_LEN)
            return;

        const uint16_t frameNumber = readLe16(bytes + 4);
        const uint16_t width = readLe16(bytes + 6);
        const uint16_t height = readLe16(bytes + 8);
        const uint16_t id = readLe16(bytes + 10);
        const uint64_t frameSize = static_cast<uint64_t>(width) * height;
        if (width == 0 || height == 0 || width > FRAME_BUF_W || height > FRAME_BUF_H
            || frameSize > FRAME_BUF_LEN || frameSize % UDP_VID_DATA_LEN != 0) {
            qCWarning(logGoenServer) << "Rejected invalid raw frame header:"
                                     << width << "x" << height << "channel" << id;
            return;
        }

        m_pendingFrameNumber = frameNumber;
        m_pendingFrameWidth = width;
        m_pendingFrameHeight = height;
        m_pendingFrameId = id;
        m_expectedFragments = static_cast<int>(frameSize / UDP_VID_DATA_LEN);
        m_nextFragment = 0;
        m_frameActive = true;
        m_wslTransmetter->send(data, data_length);
        return;
    }

    if (flag != UDP_VID_FLAG || !m_frameActive)
        return;

    if (data_length < UDP_VID_LEN) {
        m_frameActive = false;
        qCWarning(logGoenServer) << "Rejected short raw video fragment:" << data_length;
        return;
    }

    const uint16_t fragmentNumber = readLe16(bytes + 4);
    if (fragmentNumber != m_nextFragment || fragmentNumber >= m_expectedFragments) {
        m_frameActive = false;
        qCWarning(logGoenServer) << "Raw video fragment sequence error:"
                                 << fragmentNumber << "expected" << m_nextFragment;
        return;
    }

    const size_t offset = static_cast<size_t>(fragmentNumber) * UDP_VID_DATA_LEN;
    memcpy(frame + offset, bytes + UDP_VID_SRV_LEN, UDP_VID_DATA_LEN);
    m_wslTransmetter->send(data, data_length);
    ++m_nextFragment;

    if (m_nextFragment == m_expectedFragments) {
        frame_mutex.lock();
        frame_num = m_pendingFrameNumber;
        frame_w = m_pendingFrameWidth;
        frame_h = m_pendingFrameHeight;
        frame_id = m_pendingFrameId;
        uint8_t *tmp = frame_buf;
        frame_buf = frame;
        frame = tmp;
        frame_ready = true;
        frame_mutex.unlock();
        m_frameActive = false;
    }
}
