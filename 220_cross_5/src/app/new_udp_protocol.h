#ifndef NEW_UDP_PROTOCOL_H
#define NEW_UDP_PROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

enum LegacyCommand : quint16 {
    LEGACY_AUTOFOCUS = 0x02,
    LEGACY_MAN_ZOOM_IN = 0x03,
    LEGACY_MAN_ZOOM_OUT = 0x04,
    LEGACY_MAN_FOCUS_POSITION = 0x1B,
    LEGACY_PARK = 0x22,
    LEGACY_STABILIZATION = 0x21,
    LEGACY_SET_ABSOLUTE_ANGLE_DEG = 0xA2,
    LEGACY_SET_SPEED_DEG = 0xA7,
    LEGACY_PROCESSING_CONTRAST = 0x4B
};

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
