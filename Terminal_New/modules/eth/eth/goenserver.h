#ifndef GOENSERVER_H
#define GOENSERVER_H

#include <mutex>
#include <condition_variable>
#include <deque>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <cstdint>

class UDPClient;

#ifdef PCAP
#include "socket/pcapserver.h"
class GoenServer : public PcapServer
#else
#include "socket/udpserver.h"
class GoenServer : public UDPServer
#endif
{
public:
    GoenServer();
    ~GoenServer() override;
    uint8_t * rcv_cmd(int & data_length);
    uint8_t * rcv_frame(int & w, int & h, int & id, int & num);
    int get_frame_num() const {return frame_num;}

    void openMirror(const std::string src, const std::string dst);


private:
    void handle(const SocketAddress & address, const void * data, const int & data_length) override;
    void enqueueMirror(const void *data, int data_length);
    void mirrorLoop();
private:
    std::string dst_ip = "192.168.0.6";
    std::string src_ip = "192.168.0.5";
    uint8_t * cmd_buf;
    uint8_t * cmd_rdy;
    int cmd_length;
    bool cmd_ready;
    std::mutex cmd_mutex;
    uint8_t * frame;
    uint8_t * frame_buf;
    uint8_t * frame_rdy;
    int frame_w;
    int frame_h;
    int frame_id;
    int frame_num;
    int raw_fragment_size = 0;
    bool frame_ready;
    std::mutex frame_mutex;

    UDPClient *m_wslTransmetter{nullptr};
    UDPClient *m_rtpForwarder{nullptr};
    std::mutex m_mirrorMutex;
    std::condition_variable m_mirrorCondition;
    std::deque<std::vector<uint8_t>> m_mirrorQueue;
    std::mutex m_mirrorSocketMutex;
    std::thread m_mirrorThread;
    std::atomic_bool m_mirrorEnabled{false};
    bool m_mirrorStop = false;
    std::chrono::steady_clock::time_point m_rawFrameStarted;
    uint64_t m_rawFramesAssembled = 0;
    uint64_t m_rawAssemblyUs = 0;
    uint64_t m_rawFragments = 0;
    uint64_t m_rawDroppedFrames = 0;
    std::chrono::steady_clock::time_point m_rawFirstCompleted;
    std::chrono::steady_clock::time_point m_rawLastCompleted;
};

#endif // GOENSERVER_H
