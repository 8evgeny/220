#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "udpserver.h"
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
    _execute.store(true, std::memory_order_release);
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
        UDPSocket::cls();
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
                handle(fallbackSource, fallbackBuffer, length);
                continue;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(100));
            continue;
        }

        const int received = recvmmsg(_sock, messages.data(), BATCH_SIZE,
                                      MSG_DONTWAIT, nullptr);
        if (received > 0) {
            for (int index = 0; index < received; ++index) {
                SocketAddress source;
                source.set_nip(sources[index].sin_addr.s_addr);
                source.set_nport(sources[index].sin_port);
                handle(source, buffers[index].data(),
                       static_cast<int>(messages[index].msg_len));
                messages[index].msg_hdr.msg_namelen = sizeof(sources[index]);
            }
            continue;
        }

        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            useBatchReceive = false;
            continue;
        }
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
                handle(src_address, buf, buf_length);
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
