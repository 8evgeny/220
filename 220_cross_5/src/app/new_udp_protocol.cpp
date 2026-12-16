#include "new_udp_protocol.h"

#include <QDebug>
#include <bit>

namespace {

constexpr qsizetype HEADER_SIZE = 12;
constexpr qsizetype LEGACY_PACKET_SIZE = 516;
constexpr qsizetype LEGACY_PAYLOAD_OFFSET = 16;

quint16 readLe16(const char *data)
{
    const auto low = static_cast<quint8>(data[0]);
    const auto high = static_cast<quint8>(data[1]);
    return static_cast<quint16>(low | (static_cast<quint16>(high) << 8));
}

quint32 readLe32(const char *data)
{
    return static_cast<quint32>(static_cast<quint8>(data[0]))
         | (static_cast<quint32>(static_cast<quint8>(data[1])) << 8)
         | (static_cast<quint32>(static_cast<quint8>(data[2])) << 16)
         | (static_cast<quint32>(static_cast<quint8>(data[3])) << 24);
}

void writeLe16(QByteArray &data, const qsizetype offset, const quint16 value)
{
    data[offset] = static_cast<char>(value & 0xFF);
    data[offset + 1] = static_cast<char>((value >> 8) & 0xFF);
}

void writeLe32(QByteArray &data, const qsizetype offset, const quint32 value)
{
    for (qsizetype i = 0; i < 4; ++i)
        data[offset + i] = static_cast<char>((value >> (i * 8)) & 0xFF);
}

void writeFloatLe(QByteArray &data, const qsizetype offset, const float value)
{
    writeLe32(data, offset, std::bit_cast<quint32>(value));
}

QByteArray makeLegacyPacket(const quint16 command, const quint16 destination = 0x0103)
{
    QByteArray packet(LEGACY_PACKET_SIZE, '\0');
    writeLe16(packet, 2, 0x0100);
    writeLe16(packet, 8, destination);
    writeLe16(packet, 12, command);
    return packet;
}

float angle32ToDegrees(const char *data)
{
    const qint32 angle = std::bit_cast<qint32>(readLe32(data));
    return static_cast<float>(static_cast<double>(angle) * (360.0 / 4294967296.0));
}

bool hasValidPayloadSize(const quint16 descriptor, const qsizetype size)
{
    switch (descriptor)
    {
    case 3:
        return size == 2;
    case 4:
        return size == 0 || size == 2;
    case 5:
        return size == 0;
    case 6:
        return size == 18;
    case 7:
        return size == 0 || size == 10;
    case 8:
        return size == 0 || size == 10;
    case 9:
        return size == 0;
    case 10:
        return size == 2;
    case 11:
        return size == 5;
    case 12:
        return size == 4;
    case 15:
        return size == 0;
    case 16:
        return size == 0;
    case 17:
        return size == 0;
    case 18:
        return size == 8;
    case 19:
        return size == 4;
    case 20:
    case 21:
    case 22:
    case 23:
    case 40:
    case 41:
    case 42:
        return size == 0;
    case 24:
    case 25:
        return size == 4;
    case 26:
    case 27:
        return size == 2;
    case 28:
        return size == 1;
    default:
        return false;
    }
}

const char *commandName(const quint16 descriptor, const qsizetype payloadSize)
{
    switch (descriptor)
    {
    case 3:
        return "set optical filter";
    case 4:
        return (payloadSize == 0) ? "set node ready" : "set operating mode";
    case 5:
        return "ambiguous descriptor: start node / enter stabilization";
    case 6:
        return "track by angles and angular rates";
    case 7:
        return (payloadSize == 0) ? "request node state" : "track by angular rates";
    case 8:
        return (payloadSize == 0) ? "request node information" : "move to angles";
    case 9:
        return "request diagnostics";
    case 10:
        return "change field of view";
    case 11:
        return "measure distance";
    case 12:
        return "window heater";
    case 15:
        return "request device state";
    case 16:
        return "calibrate thermal sensor";
    case 17:
        return "transport position";
    case 18:
        return "set parameter";
    case 19:
        return "request parameter";
    case 20:
        return "enable thermal sensor";
    case 21:
        return "disable thermal sensor";
    case 22:
        return "UAS control";
    case 23:
        return "request boresight coordinates";
    case 24:
        return "set focal length";
    case 25:
        return "set exposure";
    case 26:
        return "set sensor gain";
    case 27:
        return "set contrast";
    case 28:
        return "invert thermal video";
    case 40:
        return "enable stabilization";
    case 41:
        return "disable stabilization";
    case 42:
        return "request stabilization state";
    default:
        return "unknown";
    }
}

bool translateCommand(const quint16 descriptor, const QByteArray &payload,
                      QByteArray &legacyPacket, QString &stubReason)
{
    qint32 ret = -1;
    const char *data = payload.constData();
    switch (descriptor)
    {
    case 7:
    {
        if (payload.size() == 0)
        {
            stubReason = QStringLiteral("node-state response is not implemented");
            break;
        }
        if (readLe16(data) != 2)
        {
            stubReason = QStringLiteral("only the local coordinate system is supported");
            break;
        }
        legacyPacket = makeLegacyPacket(LEGACY_SET_SPEED_DEG);
        writeFloatLe(legacyPacket, LEGACY_PAYLOAD_OFFSET, angle32ToDegrees(data + 2));
        writeFloatLe(legacyPacket, LEGACY_PAYLOAD_OFFSET + 4, angle32ToDegrees(data + 6));
        ret = 0;
        break;
    }
    case 8:
    {
        if (payload.size() == 0)
        {
            stubReason = QStringLiteral("node-information response is not implemented");
            break;
        }
        if (readLe16(data) != 2)
        {
            stubReason = QStringLiteral("only the local coordinate system is supported");
            break;
        }
        legacyPacket = makeLegacyPacket(LEGACY_SET_ABSOLUTE_ANGLE_DEG);
        writeFloatLe(legacyPacket, LEGACY_PAYLOAD_OFFSET, angle32ToDegrees(data + 2));
        writeFloatLe(legacyPacket, LEGACY_PAYLOAD_OFFSET + 4, angle32ToDegrees(data + 6));
        ret = 0;
        break;
    }
    case 17:
        legacyPacket = makeLegacyPacket(LEGACY_PARK);
        ret = 0;
        break;
    case 20:
    case 21:
        legacyPacket = makeLegacyPacket(descriptor == 20 ? 1 : 0, 0x090C);
        ret = 0;
        break;
    case 24:
    {
        const quint16 channel = readLe16(data);
        const quint16 value = readLe16(data + 2);
        if (channel == 0)
        {
            if (value == 0)
            {
                legacyPacket = makeLegacyPacket(LEGACY_AUTOFOCUS);
                legacyPacket[LEGACY_PAYLOAD_OFFSET] = 0;
                ret = 0;
                break;
            }
            if (value > 46000)
            {
                stubReason = QStringLiteral("TV focus value is outside the documented range");
                break;
            }
            legacyPacket = makeLegacyPacket(LEGACY_MAN_FOCUS_POSITION);
            legacyPacket[LEGACY_PAYLOAD_OFFSET] = 0;
            writeLe16(legacyPacket, LEGACY_PAYLOAD_OFFSET + 1, value);
            ret = 0;
            break;
        }
        if (channel == 1)
        {
            if (value == 0)
            {
                ret = 0;
                break;
            }
            if (value != 1 && value != 2)
            {
                stubReason = QStringLiteral("TPV focal-length value must be 0, 1, or 2");
                break;
            }
            legacyPacket = makeLegacyPacket(
                value == 1 ? LEGACY_MAN_ZOOM_IN : LEGACY_MAN_ZOOM_OUT);
            legacyPacket[LEGACY_PAYLOAD_OFFSET] = 3;
            legacyPacket[LEGACY_PAYLOAD_OFFSET + 1] = 7;
            ret = 0;
            break;
        }
        stubReason = QStringLiteral("unknown video channel");
        break;
    }
    case 27:
    {
        const quint8 channel = static_cast<quint8>(data[0]);
        const quint8 contrast = static_cast<quint8>(data[1]);
        if (channel != 0 || contrast == 0 || contrast == 255)
        {
            stubReason = QStringLiteral("only manual TV contrast values 1..254 are supported");
            break;
        }
        legacyPacket = makeLegacyPacket(LEGACY_PROCESSING_CONTRAST);
        legacyPacket[LEGACY_PAYLOAD_OFFSET] = 0;
        writeLe16(legacyPacket, LEGACY_PAYLOAD_OFFSET + 1,
                  static_cast<quint16>(contrast) * 0xFF);
        ret = 0;
        break;
    }
    case 40:
    case 41:
        legacyPacket = makeLegacyPacket(LEGACY_STABILIZATION);
        legacyPacket[LEGACY_PAYLOAD_OFFSET] = descriptor == 40 ? 1 : 0;
        ret = 0;
        break;
    default:
        stubReason = QStringLiteral("no safe mapping to an existing device command");
        break;
    }

    return (ret == 0);
}

} // namespace

bool NewUdpProtocol::processDatagram(const QByteArray &datagram, const QString &source,
                                     QByteArray &legacyPacket)
{
    legacyPacket.clear();
    if (datagram.size() < HEADER_SIZE)
    {
        qWarning() << "[UDP protocol v2]" << source
                   << "datagram is shorter than the 12-byte header:" << datagram.size();
        return false;
    }

    const quint16 descriptor = readLe16(datagram.constData());
    const quint16 messageNumber = readLe16(datagram.constData() + 2);
    const qsizetype payloadSize = datagram.size() - HEADER_SIZE;

    if (!hasValidPayloadSize(descriptor, payloadSize))
    {
        qWarning() << "[UDP protocol v2]" << source
                   << "unknown descriptor or invalid payload size:"
                   << descriptor << payloadSize;
        return false;
    }

    const QByteArray payload = datagram.mid(HEADER_SIZE);
    QString stubReason;
    if (translateCommand(descriptor, payload, legacyPacket, stubReason))
    {
        qInfo() << "[UDP protocol v2]" << source << "message" << messageNumber
                << commandName(descriptor, payloadSize)
                << (legacyPacket.isEmpty() ? "no change requested" : "routed to legacy handler");
    }
    else
    {
        dispatchStub(descriptor, messageNumber, payloadSize, source, stubReason);
    }
    return true;
}

void NewUdpProtocol::dispatchStub(const quint16 descriptor, const quint16 messageNumber,
                                  const qsizetype payloadSize, const QString &source,
                                  const QString &reason)
{
    qWarning().noquote()
        << QStringLiteral("[UDP protocol v2] %1: descriptor %2 (%3), message %4, "
                          "payload %5 bytes: stub - %6")
               .arg(source)
               .arg(descriptor)
               .arg(QString::fromLatin1(commandName(descriptor, payloadSize)))
               .arg(messageNumber)
               .arg(payloadSize)
               .arg(reason);
}
