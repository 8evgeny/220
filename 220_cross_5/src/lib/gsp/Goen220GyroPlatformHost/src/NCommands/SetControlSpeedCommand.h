
#ifndef SET_CONTROL_SPEED_COMMAND_H
#define SET_CONTROL_SPEED_COMMAND_H



#include "WriteRequestCommand.h"
#include "CommandDecorator.h"



class SetControlSpeedCommand : public WriteRequestCommand
{
public:
    SetControlSpeedCommand(     const float yaw, const float pitch,
                                const uint8_t srcDevice, const uint8_t dstDevice,
                                const bool requiresResponse,
                                CommandExecutor *const commandExecutor = nullptr);

    SetControlSpeedCommand(     const QByteArray &headerAndPayload, CommandExecutor *const commandExecutor = nullptr);

    void execute() override;

    // Обновляет только два float-поля полезной нагрузки уже созданной команды.
    // Заголовок и раскладка кадра не меняются → байты на проводе остаются теми же.
    void setSpeed( const float yaw, const float pitch);


private:

};


// Декоратор, который сериализует обёрнутую команду один раз и затем отдаёт
// закэшированный QByteArray (implicit sharing → копирование по значению не
// копирует сами байты). При изменении полезной нагрузки кэш нужно сбросить
// вызовом invalidate().
class CachedWireCommandDecorator : public CommandDecorator
{
public:
    explicit CachedWireCommandDecorator( Command *const command);

    QByteArray serialize() const override;

    void execute() override {}

    void invalidate();


private:
    mutable QByteArray  m_wire;
    mutable bool        m_valid;
};


// Небольшой Command-контейнер для уже собранного кадра CONTROL_SPEED.
// DeviceCommunicator принимает команду в собственность и удаляет её после
// отправки, поэтому возвращать ему саму переиспользуемую команду нельзя.
// Контейнер хранит только разделяемую копию кадра и снимок метаданных,
// благодаря чему исходную команду можно сразу же переиспользовать.
class PreSerializedCommand : public Command
{
public:
    PreSerializedCommand( const QByteArray &wire, Command &source);

    QByteArray serialize() const override   { return m_wire; }
    void execute() override                 {}

    bool isValid() const override           { return m_valid; }
    bool isRequiresResponse() const override{ return m_requiresResponse; }
    uint8_t getErrorCode() override         { return m_errorCode; }

    uint8_t getSrcDeviceId() const override { return m_srcDevice; }
    uint8_t getSrcFunction() const override { return m_srcFunction; }
    uint8_t getDstDeviceId() const override { return m_dstDevice; }
    uint8_t getDstFunction() const override { return m_dstFunction; }

    bool isRequest() const override         { return m_isRequest; }


private:
    QByteArray  m_wire;

    uint8_t     m_srcDevice;
    uint8_t     m_srcFunction;
    uint8_t     m_dstDevice;
    uint8_t     m_dstFunction;
    uint8_t     m_errorCode;

    bool        m_valid;
    bool        m_requiresResponse;
    bool        m_isRequest;
};


namespace Goen220SpeedWire {

// Детерминированная «эталонная» сборка кадра напрямую из полей протокола.
// Используется для host-проверок байтовой идентичности без QStateMachine/UART.
QByteArray referenceWire( const float yaw, const float pitch,
                          const uint8_t srcDevice, const uint8_t dstDevice);

// Сравнивает эталонный кадр с настоящей цепочкой команд/декоратора и с
// кэширующим декоратором (включая сброс кэша после смены полезной нагрузки).
bool selfTest();

}


#endif
