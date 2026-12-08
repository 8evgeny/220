#include "corsairtcpsocket.h"

#include <cstdint>
#include <cstring>

CorsairTcpSocket::CorsairTcpSocket()
{
    memset(buffer, 0, UDP_CMD_LEN);
}

bool CorsairTcpSocket::send_cmd(const uint8_t * data, const int & data_length)
{
    // TCP is a stream: the device splits it into UDP_CMD_LEN-byte frames,
    // so every command must occupy exactly 516 bytes with a zeroed tail.
    memset(buffer, 0, UDP_CMD_LEN);
    cmd_packet * packet = reinterpret_cast<cmd_packet *>(buffer);
    packet->preambule = 0;
    packet->flag = UDP_CMD_FLAG;
    size_t len = size_t(data_length);
    if(len > UDP_CMD_DATA_LEN) len = UDP_CMD_DATA_LEN;
    memcpy(packet->data, data, len);
    return send(buffer, UDP_CMD_LEN);
}
