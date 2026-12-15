
#include "DeviceCommunicator.h"


//#include "GetVersionCommand.h"
//#include "GetStatusCommand.h"
//#include "DelimiterAndCrc8CommandDecorator.h"

#include "Command.h"

#include <QDebug>
#include <QState>
#include <QDateTime>
#include <QString>
#include <QThread>


namespace
{
    ///<    GOEN_TRACE_PATH читается один раз на единицу трансляции, а не на
    ///<    каждый кадр/событие. Поведение (вкл/выкл трассировки) не меняется.
    bool traceEnabled()
    {
        static const bool enabled = qEnvironmentVariableIntValue("GOEN_TRACE_PATH") != 0;
        return enabled;
    }


    ///<    Идентификатор команды VDB — байт 5 (dst.function), НЕ байт 4.
    int wireFunction( const QByteArray &wire)
    {
        return wire.size() > 5 ? (quint8)wire.at( 5) : -1;
    }


    const char *wireFunctionName( const int func)
    {
        switch( func)
        {
        case 0x00: return "VERSION";
        case 0x01: return "MODE";
        case 0x02: return "CONTROL_POSITION";
        case 0x03: return "CONTROL_SPEED";
        case 0x04: return "CONTROL_TRACKING";
        case 0x05: return "STATUS";
        default:   return "?";
        }
    }
}



class DeviceCommunicatorPrivate : public QObject
{
    Q_OBJECT

public:
    explicit DeviceCommunicatorPrivate( DeviceCommunicator *const deviceCommunicator):
        m_pDeviceCommunicator( deviceCommunicator)
    {

    }

signals:
    void userCommandWasAdded();
    void commandReceivedWithoutErrors();

private:
    DeviceCommunicator 		*const m_pDeviceCommunicator;

};





DeviceCommunicator::DeviceCommunicator( const uint8_t hostId, const uint8_t deviceId, QObject *parent):
    QObject( parent)
  , m_hostId( hostId)
  , m_deviceId( deviceId)
  , m_attemptsBeforeRestart( 3)
  , m_attempts( 0)
  , m_awaitingResponseCmd( nullptr)
  , m_commandsSent( 0)
  , m_commandsReceived( 0)
  , m_commandsLost( 0)
  , m_sendingTime( 0)
  , m_isDeviceConnected( false)
  , m_debugStateMachine( false)
  , d_ptr( new DeviceCommunicatorPrivate( this))
{
    // Таймеры и state machine — value-члены без родителя. Даём им родителя
    // ДО запуска: при moveToThread(DeviceCommunicator) они (и состояния,
    // которыми владеет машина) переедут в тот же поток вместе с владельцем.
    // Поведение до вызова moveToThread не меняется.
    m_stateMachine.setParent( this);
    m_commandExecutionTimer.setParent( this);
    m_attemptTimer.setParent( this);
    m_statusTimer.setParent( this);
    m_immediateSwitchTimer.setParent( this);

    const uint32_t speedMode = 1;

    m_commandExecutionTimer.setSingleShot( true);

    if( speedMode)
        m_commandExecutionTimer.setInterval( 40);
    else
        m_commandExecutionTimer.setInterval( 1000);

    m_attemptTimer.setSingleShot( true);

    if( speedMode)
        m_attemptTimer.setInterval( 30);
    else
        m_attemptTimer.setInterval( 1000);

    // Опрос статуса должен быть ПЕРИОДИЧЕСКИМ и не зависеть от потока команд:
    // раньше singleShot-таймер перезапускался в waitRequest и останавливался
    // в sendCmdAndWaitAnswer при каждой команде скорости. При опросе трекера
    // 10 мс он никогда не досчитывал до Status_Poll_MS (50 мс), и углы ГСП
    // обновлялись раз в 500 мс вместо 50.
    m_statusTimer.setSingleShot( false);

    if( speedMode)
        m_statusTimer.setInterval( 10);
    else
        m_statusTimer.setInterval( 1000);

    m_immediateSwitchTimer.setSingleShot( true);
    m_immediateSwitchTimer.setInterval( 1);

    initStateMachine();
}


DeviceCommunicator::~DeviceCommunicator()
{
    d_ptr->deleteLater();
    d_ptr = nullptr;
}


void DeviceCommunicator::setHostId( const uint8_t hostId)
{
    m_hostId = hostId;
}


void DeviceCommunicator::setDeviceId( const uint8_t deviceId)
{
    m_deviceId = deviceId;
}


void DeviceCommunicator::setTimeoutWaitingResponse( const uint32_t msec)
{
    m_commandExecutionTimer.setInterval( (int)msec);
}


void DeviceCommunicator::setTimeBetweenStatusRequests( const uint32_t msec)
{
    m_statusTimer.setInterval( msec);
    // Таймер уже идёт (настройка применяется после подключения) — перезапускаем,
    // чтобы новый период вступил в силу сразу, а не после следующего тика.
    if( m_statusTimer.isActive())
        m_statusTimer.start();
}


void DeviceCommunicator::start( const bool startCommunicator)
{
    if( startCommunicator)
    {
        m_stateMachine.start();
        // Единственный старт периодического таймера опроса статуса — здесь.
        // Он больше не перезапускается/не останавливается командами скорости.
        m_statusTimer.start();
    }
    else
    {
        m_stateMachine.stop();
        m_statusTimer.stop();
        m_commandExecutionTimer.stop();
        m_attemptTimer.stop();
        m_immediateSwitchTimer.stop();
        clearPendingCommands();

        setDeviceConnected( false);
    }
}


void DeviceCommunicator::traceTx( const QByteArray &wire, const char *const source)
{
    if( traceEnabled() == false)
        return;

    const int func = wireFunction( wire);
    // qInfo().noquote().nospace() << "[PATH] UART TX source=" << source
    //                             << " func=0x" << QString::number( func, 16)
    //                             << "(" << wireFunctionName( func) << ")"
    //                             << " " << wire.size() << " bytes: " << wire.toHex( ' ');
}


Command *DeviceCommunicator::nextCommandToSend( bool *const fromUserQueue)
{
    QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);

    // Пользовательские кадры без ответа (CONTROL_SPEED) уходят раньше STATUS.
    if( m_userCommandsToSend.isEmpty() == false)
    {
        if( fromUserQueue)
            *fromUserQueue = true;
        return m_userCommandsToSend.dequeue();
    }

    if( fromUserQueue)
        *fromUserQueue = false;

    // Уже переданный кадр, ждущий ответа, отправлять повторно нельзя —
    // это дало бы дубликат STATUS в UART.
    if( m_commandsToSend.isEmpty() == false && m_commandsToSend.head() != m_awaitingResponseCmd)
        return m_commandsToSend.head();

    return nullptr;
}


void DeviceCommunicator::removeAnsweredCommand()
{
    Command *answered = nullptr;
    {
        QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);

        if( m_awaitingResponseCmd && m_commandsToSend.isEmpty() == false &&
            m_commandsToSend.head() == m_awaitingResponseCmd)
        {
            answered = m_commandsToSend.dequeue();
        }
    }

    if( answered)
    {
        if( answered == m_awaitingResponseCmd)
            m_awaitingResponseCmd = nullptr;

        delete answered;
    }
}


void DeviceCommunicator::clearPendingCommands()
{
    QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);

    while( m_commandsToSend.isEmpty() == false)
        delete m_commandsToSend.dequeue();

    while( m_userCommandsToSend.isEmpty() == false)
        delete m_userCommandsToSend.dequeue();

    m_awaitingResponseCmd = nullptr;
}


void DeviceCommunicator::setCmd( Command *const cmd)
{
    if( cmd)
    {
        // FAST PATH: fire-and-forget-команды пользователя (WriteRequest,
        // requiresResponse=false, CONTROL_SPEED 0x03) уходят в UART напрямую,
        // минуя QStateMachine и её 1-мс immediateSwitchTimer. STATUS продолжает
        // опрашиваться state machine как прежде; ответ на уже посланный STATUS
        // может прийти позже — он не теряется.
        // Каждый emit sendData несёт один полный кадр (serialize()), поэтому
        // между кадрами STATUS/SPEED нет частичной interleaving-записи.
        if( cmd->isRequiresResponse() == false &&
            m_stateMachine.isRunning() && QThread::currentThread() == thread())
        {
            const QByteArray wire = cmd->serialize();
            traceTx( wire, "FAST");
            emit sendData( wire);
            incCommandsSent();
            delete cmd;
            return;
        }

        QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);

        // Команды, требующие ответа, остаются в общей FIFO: в любой момент
        // может быть только один «ожидающий ответ» кадр, иначе removeRequestCmd
        // не сможет однозначно определить, какую команду удалять.
        if( cmd->isRequiresResponse() )
            m_commandsToSend.enqueue( cmd);
        else
            m_userCommandsToSend.enqueue( cmd);   // fallback: до start() / из другого потока
    }

    Q_D(DeviceCommunicator);
    emit d->userCommandWasAdded();
}


void DeviceCommunicator::setResponseCmd( Command *const cmd)
{
    if( cmd->isValid() == false)
    {
        delete cmd;
        return;
    }

    if( cmd->getDstDeviceId() != m_hostId || cmd->isRequest() == true)
    {
        if( m_debugStateMachine)
            qDebug() << "Cmd Deleted";

        delete cmd;
        return;
    }

    Q_D(DeviceCommunicator);
    emit d->commandReceivedWithoutErrors();
    incCommndsReceived();

    cmd->execute();
    delete cmd;
}


//void DeviceCommunicator::sendGetVersionCommand()
//{
//    Command *const cmd = new GetVersionCommand( m_hostId, m_deviceId);
//    Command *const decoratedCmd = new DelimiterAndCrc8CommandDecorator( cmd);

//    qDebug() << "GetVersionCommand" << decoratedCmd->serialize().toHex( ' ');

//    emit sendData( decoratedCmd->serialize());
//    incCommandsSent();

//    delete decoratedCmd;
//}


//Command *DeviceCommunicator::createGetStatusCommand( const uint8_t hostId, const uint8_t deviceId)
//{
//    Command *const cmd = new GetStatusCommand( hostId, deviceId);
//    Command *const decoratedCmd = new DelimiterAndCrc8CommandDecorator( cmd);
//    return nullptr;
//    return decoratedCmd;
//}


//  TODO:   Отрефакторить
void DeviceCommunicator::initStateMachine()
{
    QState *const waitRequest = new QState();
    connect( waitRequest, &QState::entered, this,
        [this]()
        {

            bool empty = true;
            int commands = 0;

            {
                QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);
                empty = m_commandsToSend.isEmpty() && m_userCommandsToSend.isEmpty();
                commands = m_commandsToSend.count() + m_userCommandsToSend.count();
            }

            if( m_debugStateMachine)
                qDebug() << "waitRequest" << commands;

            // РАНЬШЕ здесь был m_statusTimer.start() — singleShot отсчитывал
            // 50 мс заново при каждом входе в waitRequest. Теперь таймер
            // периодический и живёт независимо от state machine (см. start()).
            // Если в очереди есть команды — сразу уходим на отправку.
            if( !empty)
                m_immediateSwitchTimer.start();
        }
    );


    QState *const addGetStatusCmd = new QState();
    connect( addGetStatusCmd, &QState::entered, this,
        [this]()
        {
            if( m_debugStateMachine)
                qDebug() << "addGetStatusCmd";

            Command *const cmd = createGetStatusCommand( m_hostId, m_deviceId);
            if( cmd)
            {
                QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);
                m_commandsToSend.enqueue( cmd);
            }

            m_immediateSwitchTimer.start();
        }
    );

    QState *const sendCmdAndWaitAnswer = new QState();
    connect( sendCmdAndWaitAnswer, &QState::entered, this,
        [this]()
        {
            if( m_debugStateMachine)
                qDebug() << "sendCmdAndWaitAnswer" << (QDateTime::currentMSecsSinceEpoch() - m_sendingTime);

            // РАНЬШЕ здесь был m_statusTimer.stop(): каждая команда скорости
            // срывала отсчёт опроса статуса → углы приходили раз в 500 мс.
            // Убрано — таймер идёт непрерывно с периодом Status_Poll_MS.
            m_sendingTime = QDateTime::currentMSecsSinceEpoch();

            bool fromUserQueue = false;
            Command *const cmd = nextCommandToSend( &fromUserQueue);

            if( cmd)
            {
                const QByteArray wire = cmd->serialize();
                traceTx( wire, "SM");
                emit sendData( wire);
                incCommandsSent();

                if( cmd->isRequiresResponse())
                {
                    // Кадр остаётся head общей FIFO до ответа/таймаута.
                    m_awaitingResponseCmd = cmd;
                    m_commandExecutionTimer.start();
                }
                else
                {
                    if( fromUserQueue == false)
                    {
                        QMutexLocker mtx( &m_enqueueDequeueCommandsMutex);
                        if( m_commandsToSend.isEmpty() == false && m_commandsToSend.head() == cmd)
                            m_commandsToSend.dequeue();
                    }
                    delete cmd;
                    m_immediateSwitchTimer.start();
                }
            }
            // else: в FIFO только кадр, который уже передан и ждёт ответа —
            // повторно его не отправляем (иначе дубликат STATUS в UART).
        }
    );


    QState *const startAttemptTimer = new QState();
    connect( startAttemptTimer, &QState::entered, this,
        [this]()
        {
            if( m_debugStateMachine)
                qDebug() << "startAttemptTimer (Timeout CMD)" << m_attempts;

            m_attempts ++;
            incCommndsLost();

            ///<    Кадр объявлен потерянным — снимаем «ожидание ответа», чтобы
            ///<    после attemptTimer он был отправлен повторно ровно один раз.
            m_awaitingResponseCmd = nullptr;

            if( m_attempts >= m_attemptsBeforeRestart)
            {
                if( m_debugStateMachine)
                    qDebug() << "RESTART!!!";

                m_attempts = 0;

                setDeviceConnected( false);
                emit restart();
            }

            m_attemptTimer.start();
        }
    );


    QState *const removeRequestCmd = new QState();
    connect( removeRequestCmd, &QState::entered, this,
        [this]()
        {
            if( m_debugStateMachine)
                qDebug() << "removeRequestCmd";

            setDeviceConnected( true);
            m_attempts = 0;
            m_commandExecutionTimer.stop();
            removeAnsweredCommand();

            m_immediateSwitchTimer.start();
        }
    );

    ///<    Если отсутствуют команды на отправку больше положенного времени, то сформировать команду запроса статуса
    ///<    и добавить в очередь команд:
    waitRequest->addTransition( &m_statusTimer, &QTimer::timeout, addGetStatusCmd);

    ///<    Если есть команда на отправку, то сразу переходим в состояние отправки:
    waitRequest->addTransition( &m_immediateSwitchTimer, &QTimer::timeout, sendCmdAndWaitAnswer);
    waitRequest->addTransition( d_ptr, &DeviceCommunicatorPrivate::userCommandWasAdded, sendCmdAndWaitAnswer);

    ///<    Ответ на STATUS может прийти, пока state machine вернулась в
    ///<    waitRequest после быстрого кадра скорости — обрабатываем его здесь,
    ///<    иначе STATUS ждал бы таймаута и переотправлялся бы зря.
    waitRequest->addTransition( d_ptr, &DeviceCommunicatorPrivate::commandReceivedWithoutErrors,
                                removeRequestCmd);

    ///<    После добавления команды запроса статуса в очередь, переходим в состояние проверки очереди/команды от
    ///<    пользователя:
    addGetStatusCmd->addTransition( &m_immediateSwitchTimer, &QTimer::timeout, waitRequest);
    addGetStatusCmd->addTransition( d_ptr, &DeviceCommunicatorPrivate::commandReceivedWithoutErrors,
                                    removeRequestCmd);

    ///<    Если отправляемая команда не требует подтверждения, то сразу переходим к ожиданию новых команд:
    sendCmdAndWaitAnswer->addTransition( &m_immediateSwitchTimer, &QTimer::timeout, waitRequest);

    ///<    Резервный путь: если кадр без ответа не прошёл через FAST PATH (до
    ///<    start() или из другого потока), он всё равно должен уйти сразу, а не
    ///<    ждать ответа на STATUS. Раньше этого перехода не было — отсюда
    ///<    head-of-line blocking на 5..41 мс.
    sendCmdAndWaitAnswer->addTransition( d_ptr, &DeviceCommunicatorPrivate::userCommandWasAdded,
                                         sendCmdAndWaitAnswer);

    ///<    Если нет ответа от удаленного устройства, то переходим в состояние ожидания окончания таймера
    ///<    повторной отправки:
    sendCmdAndWaitAnswer->addTransition( &m_commandExecutionTimer, &QTimer::timeout, startAttemptTimer);

    ///<    Если получен верный ответ от устройства, то переходим к состоянию удаления команды из очереди команд:
    sendCmdAndWaitAnswer->addTransition( d_ptr, &DeviceCommunicatorPrivate::commandReceivedWithoutErrors,
                                         removeRequestCmd);

    ///<    После удаления команды из очереди переходим в состояние проверки очереди/команды от пользователя:
    removeRequestCmd->addTransition( &m_immediateSwitchTimer, &QTimer::timeout, waitRequest);

    ///<    После отсутствия ответа от устройства и срабатывания таймера повторной передачи команды переходим
    ///<    в состояние проверки очереди/команды от пользователя:
    startAttemptTimer->addTransition( &m_attemptTimer, &QTimer::timeout, waitRequest);

    m_stateMachine.addState( waitRequest);
    m_stateMachine.addState( addGetStatusCmd);
    m_stateMachine.addState( sendCmdAndWaitAnswer);
    m_stateMachine.addState( startAttemptTimer);
    m_stateMachine.addState( removeRequestCmd);

    m_stateMachine.setInitialState( waitRequest);
}


void DeviceCommunicator::incCommandsSent()
{
    m_commandsSent ++;
    if( m_commandsSent < 0)
        m_commandsSent = 0;

    emit commandsSentChanged( m_commandsSent);
}


void DeviceCommunicator::incCommndsReceived()
{
    m_commandsReceived ++;
    if( m_commandsReceived < 0)
        m_commandsReceived = 0;

    emit commandsReceivedChanged( m_commandsReceived);
}


void DeviceCommunicator::incCommndsLost()
{
    m_commandsLost ++;
    if( m_commandsLost < 0)
        m_commandsLost = 0;

    emit commandsLostChanged( m_commandsLost);
}


void DeviceCommunicator::setDeviceConnected( const bool con)
{
    if( m_isDeviceConnected == con)
        return;

    m_isDeviceConnected = con;

    emit deviceConnectChanged( con);
}





#include "DeviceCommunicator.moc"
