#ifndef NEW_UDP_PROTOCOL_H
#define NEW_UDP_PROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

class NewUdpProtocol
{
public:
    static bool processDatagram(const QByteArray &datagram, const QString &source,
                                QByteArray &legacyPacket);

private:
    static void dispatchStub(quint16 descriptor, quint16 messageNumber,
                             qsizetype payloadSize, const QString &source,
                             const QString &reason = {});
};

#endif // NEW_UDP_PROTOCOL_H
