#ifndef NEW_UDP_COMMAND_ENCODER_H
#define NEW_UDP_COMMAND_ENCODER_H

#include <QByteArray>
#include <QString>

class Cmd;

class NewUdpCommandEncoder
{
public:
    static bool encode(const Cmd &command, QByteArray &datagram, QString &error);
};

#endif // NEW_UDP_COMMAND_ENCODER_H
