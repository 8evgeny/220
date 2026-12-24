#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "udpserver.h"
#include <algorithm>
#include <cstring>
#include <iostream>

#define BUF_SIZE    (8192)

#if defined(__linux__)
#include <array>
#include <cerrno>
#include <sys/socket.h>
#endif

bool UDPServer::opn(const SocketAddress & address)
{
    cls();
    if(!UDPSocket::opn(address)) return false;
    set_non_blocking(true);
    set_timeout(1, 0);
    set_buffer_size(16 * 1024 * 1024);
    {
        std::lock_guard lock(_packetMutex);
        _packetStop = false;
        constexpr size_t PACKET_RING_CAPACITY = 2048;
        _packetRing.clear();
        _packetRing.resize(PACKET_RING_CAPACITY);
        _packetRead = 0;
        _packetWrite = 0;
        _packetCount = 0;
        _packetReserved = 0;
    }
    _execute.store(true, std::memory_order_release);
    _handlerThread = std::thread(&UDPServer::handlerLoop, this);
    _thd = std::thread(&UDPServer::run, this);
    return true;
}
void UDPServer::cls()
{
    if(_execute.load(std::memory_order_acquire))
    {
        _execute.store(false, std::memory_order_release);
        if(_thd.joinable())
        {
            _thd.join();
        }
        {
            std::lock_guard lock(_packetMutex);
            _packetStop = true;
        }
        _packetCondition.notify_one();
        if (_handlerThread.joinable())
            _handlerThread.join();
        UDPSocket::cls();
    }
}

void UDPServer::enqueuePacket(const SocketAddress &source, const void *data,
                              const int length)
{
    if (!data || length <= 0)
        return;

    {
        std::lock_guard lock(_packetMutex);
        if (_packetCount >= _packetRing.size())
            return;
        ReceivedPacket &slot = _packetRing[_packetWrite];
        slot.source = source;
        slot.length = std::min(length, static_cast<int>(slot.data.size()));
        memcpy(slot.data.data(), data, static_cast<size_t>(slot.length));
        _packetWrite = (_packetWrite + 1) % _packetRing.size();
        ++_packetCount;
    }
    _packetCondition.notify_one();
}

void UDPServer::handlerLoop()
{
    while (true) {
        ReceivedPacket *packet = nullptr;
        {
            std::unique_lock lock(_packetMutex);
            _packetCondition.wait(lock, [this] {
                return _packetStop || _packetCount != 0;
            });
            if (_packetCount == 0) {
                if (_packetStop)
                    return;
                continue;
            }
            packet = &_packetRing[_packetRead];
        }
        handle(packet->source, packet->data.data(), packet->length);
        {
            std::lock_guard lock(_packetMutex);
            _packetRead = (_packetRead + 1) % _packetRing.size();
            --_packetCount;
        }
        _packetCondition.notify_one();
    }
}
void UDPServer::run()
{
#if defined(__linux__)
    constexpr int BATCH_SIZE = 16;
    std::array<std::array<uint8_t, BUF_SIZE>, BATCH_SIZE> buffers {};
    std::array<mmsghdr, BATCH_SIZE> messages {};
    std::array<iovec, BATCH_SIZE> vectors {};
    std::array<sockaddr_in, BATCH_SIZE> sources {};
    for (int index = 0; index < BATCH_SIZE; ++index) {
        vectors[index].iov_base = buffers[index].data();
        vectors[index].iov_len = BUF_SIZE;
        messages[index].msg_hdr.msg_name = &sources[index];
        messages[index].msg_hdr.msg_namelen = sizeof(sources[index]);
        messages[index].msg_hdr.msg_iov = &vectors[index];
        messages[index].msg_hdr.msg_iovlen = 1;
    }

    bool useBatchReceive = true;
    uint8_t fallbackBuffer[BUF_SIZE];
    SocketAddress fallbackSource;
    while(_execute.load(std::memory_order_acquire))
    {
        if (!useBatchReceive) {
            const int length = rcvfrom(fallbackSource, fallbackBuffer, BUF_SIZE);
            if (length > 0) {
                enqueuePacket(fallbackSource, fallbackBuffer, length);
                continue;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(100));
            continue;
        }

        size_t reserved = 0;
        {
            std::lock_guard lock(_packetMutex);
            const size_t freeSlots = _packetRing.size()
                                   - _packetCount
                                   - _packetReserved;
            reserved = std::min<size_t>(BATCH_SIZE, freeSlots);
            for (size_t index = 0; index < reserved; ++index) {
                const size_t slotIndex =
                    (_packetWrite + _packetReserved + index)
                    % _packetRing.size();
                vectors[index].iov_base = _packetRing[slotIndex].data.data();
                vectors[index].iov_len = _packetRing[slotIndex].data.size();
                messages[index].msg_hdr.msg_name = &sources[index];
                messages[index].msg_hdr.msg_namelen = sizeof(sources[index]);
            }
            _packetReserved += reserved;
        }
        if (reserved == 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
            continue;
        }

        const int received = recvmmsg(_sock, messages.data(),
                                      static_cast<unsigned int>(reserved),
                                      MSG_DONTWAIT, nullptr);
        if (received > 0) {
            {
                std::lock_guard lock(_packetMutex);
                for (int index = 0; index < received; ++index) {
                    const size_t slotIndex =
                        (_packetWrite + index) % _packetRing.size();
                    ReceivedPacket &slot = _packetRing[slotIndex];
                    slot.source.set_nip(sources[index].sin_addr.s_addr);
                    slot.source.set_nport(sources[index].sin_port);
                    slot.length = static_cast<int>(messages[index].msg_len);
                }
                _packetWrite = (_packetWrite + received) % _packetRing.size();
                _packetCount += static_cast<size_t>(received);
                _packetReserved -= static_cast<size_t>(reserved);
            }
            _packetCondition.notify_one();
        } else {
            std::lock_guard lock(_packetMutex);
            _packetReserved -= reserved;
            if (errno != EAGAIN && errno != EWOULDBLOCK)
                useBatchReceive = false;
        }
        if (received > 0)
            continue;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
#else
    uint8_t * buf = new uint8_t[BUF_SIZE];
    SocketAddress src_address;
    while(_execute.load(std::memory_order_acquire))
    {
        int buf_length = 0;
        do {
            buf_length  = rcvfrom(src_address, buf, BUF_SIZE);
            if(buf_length > 0) {
                enqueuePacket(src_address, buf, buf_length);
            }
        } while(buf_length > 0);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
    delete [] buf;
#endif
}
void UDPServer::handle(const SocketAddress & address, const void * data, const int & data_length)
{
    const char * c_msg = reinterpret_cast<const char * >(data);
    std::string msg;
    for(int i = 0; i < data_length; ++i)
    {
        msg.push_back(c_msg[i]);
    }
//    std::cout << "Received message from " << address.str_ip() << ":" << address.port() << " [" << data_length << "]: " << msg << std::endl;
//    std::cout << "Raw data:" << std::endl;
//    for(int i = 0; i < data_length; ++i)
//    {
//        std::cout << int(c_msg[i]) << " ";
//    }
//    std::cout << std::endl;
}
