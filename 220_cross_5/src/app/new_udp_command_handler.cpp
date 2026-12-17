#include "new_udp_command_handler.h"

#include <QDebug>
#include <bit>

#include "cmd_parser.h"

namespace {

constexpr qsizetype HEADER_SIZE = 12;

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

} // namespace

NewUdpCommandHandler::NewUdpCommandHandler(CMD_Parser *signalBus, QObject *parent)
    : QObject(parent)
{
    connect(this, &NewUdpCommandHandler::sig_setDrivePositionMode,
            signalBus, &CMD_Parser::sig_setDrivePositionMode, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_setStabilization,
            signalBus, &CMD_Parser::sig_setStabilization, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_setControlSpeed,
            signalBus, &CMD_Parser::sig_setControlSpeed, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_setControlPositionAbs,
            signalBus, &CMD_Parser::sig_setControlPositionAbs, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_VISCA_CMD,
            signalBus, &CMD_Parser::sig_VISCA_CMD, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_J200_CMD,
            signalBus, &CMD_Parser::sig_J200_CMD, Qt::QueuedConnection);
    connect(this, &NewUdpCommandHandler::sig_MINI640_CMD,
            signalBus, &CMD_Parser::sig_MINI640_CMD, Qt::QueuedConnection);
}

bool NewUdpCommandHandler::recognizesProtocol(const QByteArray &datagram)
{
    if (datagram.size() < 2)
        return false;

    const quint16 descriptor = readLe16(datagram.constData());
    switch (descriptor)
    {
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 40:
    case 41:
    case 42:
        return true;
    default:
        return false;
    }
}

void NewUdpCommandHandler::processDatagram(const QByteArray &datagram, const QString &source)
{
    if (datagram.size() < HEADER_SIZE)
    {
        qWarning() << "[UDP protocol v2]" << source
                   << "datagram is shorter than the 12-byte header:" << datagram.size();
        return;
    }

    const quint16 descriptor = readLe16(datagram.constData());
    const quint16 messageNumber = readLe16(datagram.constData() + 2);
    const qsizetype payloadSize = datagram.size() - HEADER_SIZE;

    if (!hasValidPayloadSize(descriptor, payloadSize))
    {
        qWarning() << "[UDP protocol v2]" << source
                   << "unknown descriptor or invalid payload size:"
                   << descriptor << payloadSize;
        return;
    }

    const char *data = datagram.constData() + HEADER_SIZE;
    QString stubReason;

    switch (descriptor)
    {
    case 7:
        if (payloadSize == 0)
        {
            stubReason = QStringLiteral("node-state response is not implemented");
            break;
        }
        if (readLe16(data) != 2)
        {
            stubReason = QStringLiteral("only the local coordinate system is supported");
            break;
        }
        emit sig_setControlSpeed(angle32ToDegrees(data + 2),
                                 angle32ToDegrees(data + 6));
        break;
    case 8:
        if (payloadSize == 0)
        {
            stubReason = QStringLiteral("node-information response is not implemented");
            break;
        }
        if (readLe16(data) != 2)
        {
            stubReason = QStringLiteral("only the local coordinate system is supported");
            break;
        }
        emit sig_setControlPositionAbs(angle32ToDegrees(data + 2),
                                       angle32ToDegrees(data + 6));
        break;
    case 10:
    {
        const quint8 tvFieldOfView = static_cast<quint8>(data[0]);
        const quint8 tpvFieldOfView = static_cast<quint8>(data[1]);
        if (tvFieldOfView < 1 || tvFieldOfView > 4
            || tpvFieldOfView < 1 || tpvFieldOfView > 4)
        {
            stubReason = QStringLiteral("field-of-view values must be in range 1..4");
            break;
        }
        if (tvFieldOfView != 4)
        {
            // 0..31424 range.
            constexpr quint16 TV_FIELD_1_POSITION = 6000;
            constexpr quint16 TV_FIELD_2_POSITION = 15000;
            constexpr quint16 TV_FIELD_3_POSITION = 28000;
            const quint16 zoomPosition = tvFieldOfView == 1 ? TV_FIELD_1_POSITION
                                       : tvFieldOfView == 2 ? TV_FIELD_2_POSITION
                                                            : TV_FIELD_3_POSITION;
            emit sig_VISCA_CMD(TVCamera::ZoomPos, zoomPosition);
        }
        if (tpvFieldOfView != 4)
            stubReason = QStringLiteral("TPV field-of-view control is not implemented");
        break;
    }
    case 17:
        emit sig_setDrivePositionMode(false, false, false, true);
        break;
    case 20:
    case 21:
        emit sig_MINI640_CMD(descriptor == 20 ? MINI640_COOLER_ON : MINI640_COOLER_OFF,
                             0, 0.0f);
        break;
    case 24:
    {
        const quint16 channel = readLe16(data);
        const quint16 value = readLe16(data + 2);
        if (channel == 0)
        {
            if (value == 0)
            {
                emit sig_VISCA_CMD(TVCamera::FocusAutoOn, 0);
                break;
            }
            if (value > 46000)
            {
                stubReason = QStringLiteral("TV focus value is outside the documented range");
                break;
            }
            emit sig_VISCA_CMD(TVCamera::FocusPos, value);
            break;
        }
        if (channel == 1)
        {
            if (value == 0)
                break;
            if (value != 1 && value != 2)
            {
                stubReason = QStringLiteral("TPV focal-length value must be 0, 1, or 2");
                break;
            }
            emit sig_J200_CMD(J200_SET_SPEED, 127, 127);
            emit sig_J200_CMD(value == 1 ? J200_ZOOM_OUT_CONT : J200_ZOOM_IN_CONT, 0, 0);
            break;
        }
        stubReason = QStringLiteral("unknown video channel");
        break;
    }
    case 25:
    {
        const quint16 channel = readLe16(data);
        const quint16 value = readLe16(data + 2);
        if (channel != 0)
        {
            stubReason = QStringLiteral("exposure control is available only for TV");
            break;
        }
        if (value == 0)
        {
            emit sig_VISCA_CMD(TVCamera::AutoExpAuto, 0);
            break;
        }
        if (value == 1)
        {
            stubReason = QStringLiteral("TV scan-auto exposure mode has no separate camera command");
            break;
        }
        emit sig_VISCA_CMD(TVCamera::ShutterManual, value);
        break;
    }
    case 26:
    {
        const quint8 channel = static_cast<quint8>(data[0]);
        const quint8 gain = static_cast<quint8>(data[1]);
        if (channel != 0)
        {
            stubReason = QStringLiteral("TPV gain control has no existing driver command");
            break;
        }
        if (gain == 0)
        {
            stubReason = QStringLiteral("automatic TV gain has no existing camera command");
            break;
        }
        if (gain > 8)
        {
            stubReason = QStringLiteral("manual TV gain must be in range 1..8");
            break;
        }
        emit sig_VISCA_CMD(TVCamera::GainManual, gain);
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
        emit sig_VISCA_CMD(TVCamera::ContrastValue,
                           static_cast<quint32>(contrast) * 0xFF);
        break;
    }
    case 28:
    {
        const quint8 inversion = static_cast<quint8>(data[0]);
        if (inversion > 1)
        {
            stubReason = QStringLiteral("video inversion must be 0 or 1");
            break;
        }
        emit sig_MINI640_CMD(MINI640_SET_VIDEO_INV, inversion, 0.0f);
        break;
    }
    case 40:
    case 41:
        emit sig_setStabilization(descriptor == 40);
        break;
    default:
        stubReason = QStringLiteral("no safe mapping to an existing device command");
        break;
    }

    if (stubReason.isEmpty())
    {
        qInfo() << "[UDP protocol v2]" << source << "message" << messageNumber
                << commandName(descriptor, payloadSize)
                << "dispatched";
    }
    else
    {
        dispatchStub(descriptor, messageNumber, payloadSize, source, stubReason);
    }
}

void NewUdpCommandHandler::dispatchStub(const quint16 descriptor, const quint16 messageNumber,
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
