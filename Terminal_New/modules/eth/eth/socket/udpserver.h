#ifndef UDPSERVER_H
#define UDPSERVER_H
/*
 * Example:
 * ...
 * class ConcreteUDPServer: public UDPServer
 * {
 * ...
 * private:
 *     void handle(const SocketAddress & src, const void * data, const int & data_length) override {...}
 * ...
 * };
 * ...
 *
 * */

#include "udpsocket.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

class UDPServer: public UDPSocket
{
public:
    UDPServer():UDPSocket(),_execute(false){}
    bool opn(const SocketAddress & address) override;
    void cls() override;
protected:
    virtual void handle(const SocketAddress & address, const void * data, const int & data_length);
private:
    void run();
    void handlerLoop();
    void enqueuePacket(const SocketAddress & source, const void *data, int length);

    struct ReceivedPacket
    {
        SocketAddress source;
        std::vector<uint8_t> data;
    };
private:
    std::atomic<bool> _execute;
    std::thread _thd;
    std::thread _handlerThread;
    std::mutex _packetMutex;
    std::condition_variable _packetCondition;
    std::deque<ReceivedPacket> _packetQueue;
    bool _packetStop = false;
};

#endif // UDPSERVER_H
