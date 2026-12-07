
#include "SetControlSpeedCommand.h"


#include "GyroPlatformProtocol.h"
#include "CommandExecutor.h"
#include "DelimiterAndCrc8CommandDecorator.h"
#include "Goen220Crc.h"
#include "VdbProtocol.h"

#include <QDebug>





SetControlSpeedCommand::SetControlSpeedCommand(     const float yaw, const float pitch,
                                                    const uint8_t srcDevice, const uint8_t dstDevice,
                                                    const bool requiresResponse,
                                                    CommandExecutor *const commandExecutor):
    WriteRequestCommand( srcDevice, dstDevice, GOEN_220__GYRO_PLATFORM__CMD__CONTROL_SPEED, requiresResponse, QByteArray(),
                         commandExecutor)
{
    QByteArray payload                          = QByteArray( (int)(sizeof(ControlSpeed)), (char)0x00);
    ControlSpeed *const controlSpeedCmd         = (ControlSpeed *)payload.data();
    controlSpeedCmd->yaw                        = yaw;
    controlSpeedCmd->pitch                      = pitch;

    setPayload( payload);
}


SetControlSpeedCommand::SetControlSpeedCommand( const QByteArray &headerAndPayload,
                                                CommandExecutor *const commandExecutor):
    WriteRequestCommand( headerAndPayload, commandExecutor)
{

}


void SetControlSpeedCommand::setSpeed( const float yaw, const float pitch)
{
    //Буфер полезной нагрузки базового класса принадлежит только этой команде:
    // serialize() копирует байты в новый буфер, иных ссылок на него нет.
    // Защитный detach() страхует от гипотетического разделения буфера.
    QByteArray &payload = const_cast<QByteArray &>(getPayload());

    if( payload.isDetached() == false)
        payload.detach();

    Q_ASSERT( payload.size() >= (int)sizeof(ControlSpeed));

    ControlSpeed *const controlSpeedCmd = (ControlSpeed *)payload.data();
    controlSpeedCmd->yaw    = yaw;
    controlSpeedCmd->pitch  = pitch;
}


void SetControlSpeedCommand::execute()
{
    if( m_pCommandExecutor == nullptr)
        return;

    if( isValid() == false)
        return;

    if( m_pCommandExecutor->getDeviceId() != getDstDeviceId())
        return;

    const QByteArray &payload                           = getPayload();
    const ControlSpeed *const controlSpeedCmd           = (ControlSpeed *)payload.constData();

    m_pCommandExecutor->setRequiresResponse( isRequiresResponse());
    m_pCommandExecutor->setControlSpeed( controlSpeedCmd->yaw, controlSpeedCmd->pitch);
}


// ── Кэширующий декоратор ──────────────────────────────────────────────────

CachedWireCommandDecorator::CachedWireCommandDecorator( Command *const command):
    CommandDecorator( command)
  , m_valid( false)
{

}


QByteArray CachedWireCommandDecorator::serialize() const
{
    if( m_valid == false)
    {
        m_wire  = CommandDecorator::getCommand()->serialize();
        m_valid = true;
    }

    return m_wire;
}


void CachedWireCommandDecorator::invalidate()
{
    m_valid = false;
}


// ── Легковесная команда с уже собранным кадром ────────────────────────────

PreSerializedCommand::PreSerializedCommand( const QByteArray &wire, Command &source):
    Command( nullptr)
  , m_wire( wire)
  , m_srcDevice( source.getSrcDeviceId())
  , m_srcFunction( source.getSrcFunction())
  , m_dstDevice( source.getDstDeviceId())
  , m_dstFunction( source.getDstFunction())
  , m_errorCode( source.getErrorCode())
  , m_valid( source.isValid())
  , m_requiresResponse( source.isRequiresResponse())
  , m_isRequest( source.isRequest())
{

}


namespace Goen220SpeedWire {

QByteArray referenceWire( const float yaw, const float pitch,
                          const uint8_t srcDevice, const uint8_t dstDevice)
{
    const int payloadOffset = (int)(1 + sizeof(VdbHeader));
    const int wireSize      = payloadOffset + (int)sizeof(ControlSpeed) + 1;

    QByteArray wire( wireSize, (char)0x00);
    char *const data = wire.data();

    data[0] = (char)0xAA;   // стартовый разделитель DelimiterAndCrc8CommandDecorator

    VdbHeader *const header = (VdbHeader *)(data + 1);
    header->cmd             = VDB__CMD__WRITE_REQUEST;
    header->status          = VDB__REQUEST_TYPE__REQUEST_WITHOUT_RESPONSE;
    header->src.function    = 0x00;
    header->src.device      = srcDevice;
    header->dst.function    = GOEN_220__GYRO_PLATFORM__CMD__CONTROL_SPEED;
    header->dst.device      = dstDevice;
    header->byteCount       = (uint16_t)sizeof(ControlSpeed);

    ControlSpeed *const payload = (ControlSpeed *)(data + payloadOffset);
    payload->yaw    = yaw;
    payload->pitch  = pitch;

    data[ wireSize - 1] = (char)goen220__crc8_calc( (const uint8_t *)data, (uint8_t)(wireSize - 1));

    return wire;
}


bool selfTest()
{
    static const float pairs[][2] =
    {
        { 0.0f,             0.0f            },
        { 1.5f,            -2.25f           },
        { 0.1f,             123.456f        },
        { -0.0f,           -1.0f            },
        { 3.14159265f,     -0.0009765625f   },
    };

    for( const auto &pair : pairs)
    {
        const QByteArray ref = referenceWire( pair[0], pair[1], 0x13, 0x14);

        CachedWireCommandDecorator cached( new DelimiterAndCrc8CommandDecorator(
            new SetControlSpeedCommand( pair[0], pair[1], 0x13, 0x14, false)));

        if( cached.serialize() != ref)
            return false;

        // Повторный вызов должен вернуть тот же кадр без повторной сериализации.
        if( cached.serialize() != ref)
            return false;
    }

    // Смена полезной нагрузки + явная инвалидация кэша.
    SetControlSpeedCommand *cmd = new SetControlSpeedCommand( 0.0f, 0.0f, 0x13, 0x14, false);
    CachedWireCommandDecorator cached( new DelimiterAndCrc8CommandDecorator( cmd));

    if( cached.serialize() != referenceWire( 0.0f, 0.0f, 0x13, 0x14))
        return false;

    cmd->setSpeed( 1.5f, -2.25f);
    cached.invalidate();

    if( cached.serialize() != referenceWire( 1.5f, -2.25f, 0x13, 0x14))
        return false;

    return true;
}

}
