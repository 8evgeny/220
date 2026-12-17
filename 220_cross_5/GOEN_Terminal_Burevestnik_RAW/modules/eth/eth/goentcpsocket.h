#ifndef GOENTCPSOCKET_H
#define GOENTCPSOCKET_H

#include "socket/tcpclient.h"
#include "goen_global.h"

class GoenTcpSocket : public TCPClient
{
public:
    GoenTcpSocket();
    bool send_cmd(const uint8_t * data, const int & data_length);
private:
    uint8_t buffer[UDP_CMD_LEN];
};

#endif // GOENTCPSOCKET_H
