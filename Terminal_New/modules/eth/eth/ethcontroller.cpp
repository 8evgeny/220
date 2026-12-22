#include "ethcontroller.h"

#include "goenserver.h"
#include "goenclient.h"
#include "goentcpsocket.h"

#include "tools/logger.h"
Q_LOGGING_CATEGORY(logEthController, "EthController")
#include <QDebug>

// Host UDP port - 52515
// Device UDP port - 52516

EthController::EthController()
{
    Socket::init_sockets();
    client = new GoenClient();
    tcpClient = new GoenTcpSocket();
    server = new GoenServer();
    use_tcp = false;
}
EthController & EthController::inst()
{
    static EthController inst;
    return inst;
}
EthController::~EthController()
{
    delete client;
    delete tcpClient;
    delete server;
    Socket::deinit_sockets();
}
bool EthController::start(const std::string & dev,
                          const std::string & src_mac, const std::string & src_ip, const uint16_t & src_port,
                          const std::string & dst_mac, const std::string & dst_ip, const uint16_t & dst_port,
                          const bool & use_tcp, const uint16_t & tcp_port)
{
    qInfo() << "Opening Ethernet receive port" << src_port << "on" << QString::fromStdString(src_ip);
    this->use_tcp = use_tcp;
#ifdef PCAP
    Q_UNUSED(dst_port)
    if(use_tcp)
    {
        // UDP receiving server works as before, but commands go over TCP
        if(!server->opn(SocketAddress(src_port, src_ip, src_mac, dev))) return false;
        if(!tcpClient->opn(SocketAddress(), SocketAddress(tcp_port, dst_ip)))
        {
            server->cls();
            return false;
        }
        return true;
    }
    if(client->opn(SocketAddress(src_port, src_ip, src_mac, dev), SocketAddress(dst_port, dst_ip, dst_mac, dev)))
    {
        if(server->opn(SocketAddress(src_port, src_ip, src_mac, dev)))
        {
            return true;
        }
        client->cls();
    }
    return false;
#else
    Q_UNUSED(dev)    Q_UNUSED(src_mac)    Q_UNUSED(dst_mac)
    if(use_tcp)
    {
        // UDP receiving server (telemetry/video) is still required
        if(!server->opn(SocketAddress(src_port, "0.0.0.0"))) return false;
        if(!tcpClient->opn(SocketAddress(), SocketAddress(tcp_port, dst_ip)))
        {
            server->cls();
            return false;
        }
        return true;
    }
    if(client->opn(SocketAddress(/*0, src_ip*/), SocketAddress(dst_port, dst_ip)))//INADDR_BROADCAST)))
    {
        if(server->opn(SocketAddress(src_port, "0.0.0.0")))
        {
            return true;
        }
        client->cls();
    }
    return false;
#endif
}
bool EthController::stop()
{
    server->cls();
    client->cls();
    tcpClient->cls();
    return true;
}

void EthController::openMirror(const std::string src, const std::string dst)
{
    server->openMirror(src, dst);
}
bool EthController::is_started()
{
    return client->is_open() || tcpClient->is_open() || server->is_open();
}
bool EthController::send_cmd(const uint8_t * data, const int & data_length)
{
    static uint32_t cmd_number = 0;
    ++cmd_number;
    if(use_tcp) return tcpClient->send_cmd(data, data_length);
    return client->send_cmd(data, data_length);
}
bool EthController::send_protocol_datagram(const uint8_t * data, const int & data_length)
{
    if(use_tcp) return false;
    return client->send_datagram(data, data_length);
}
uint8_t * EthController::rcv_cmd(int & len)
{
    return server->rcv_cmd(len);
}
uint8_t * EthController::rcv_frame(int & w, int & h, int & id, int & num)
{
    return server->rcv_frame(w, h, id, num);
}

int EthController::get_frame_num() const
{
    return server->get_frame_num();
}
