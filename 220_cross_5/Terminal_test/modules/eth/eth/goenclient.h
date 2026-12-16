#ifndef GOENCLIENT_H
#define GOENCLIENT_H

#ifdef PCAP
#include "socket/pcapclient.h"
class GoenClient : public PcapClient
#else
#include "socket/udpclient.h"
class GoenClient : public UDPClient
#endif
{
public:
    GoenClient();
    ~GoenClient() override;
    bool send_cmd(const uint8_t * data, const int & data_length);
    bool send_datagram(const uint8_t * data, const int & data_length);
private:
    uint8_t * buffer;
};

#endif // GOENCLIENT_H
