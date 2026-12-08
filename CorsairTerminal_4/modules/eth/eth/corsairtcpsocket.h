#ifndef CORSAIRTCPSOCKET_H
#define CORSAIRTCPSOCKET_H

#include "socket/tcpclient.h"
#include "corsair_global.h"

class CorsairTcpSocket : public TCPClient
{
public:
    CorsairTcpSocket();
    bool send_cmd(const uint8_t * data, const int & data_length);
private:
    uint8_t buffer[UDP_CMD_LEN];
};

#endif // CORSAIRTCPSOCKET_H
