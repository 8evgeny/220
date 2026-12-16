#include "network.h"
#include <unistd.h>
#include "telemetry.h"
#include "cmd_parser.h"
#include "settingsmanager.h"
#ifdef NEW_PROTOCOL_ENABLED
#include "new_udp_command_handler.h"
#endif
#include <QScopedValueRollback>
#include <QDateTime>

// Пользовательский вывод углов (логи) при Telemetry.Angle_Mode=unsigned.
// Значения, уходящие в Telemetry и в управление, НЕ трогаем: нормализация
// телеметрии выполняется один раз внутри Telemetry::procGspMotorAngle().
static bool shownAnglesUnsigned(const SettingsManager *const sm)
{
    return sm && sm->settings_store.telemetry_angle_mode == "unsigned";
}
static float shownAngle(const float deg, const SettingsManager *const sm)
{
    return static_cast<float>(GoenAngle::forMode(deg, shownAnglesUnsigned(sm)));
}

// ═══════════════════════════════════════════════════════════════════
//  CONSTRUCTOR / DESTRUCTOR
// ═══════════════════════════════════════════════════════════════════
Network::Network(SettingsManager *sm, GST_Wrapper *gst_wrapper, QObject *parent)
    : QObject(parent)
    , sm{sm}
    , m_gst_wrapper{gst_wrapper}
{
    qDebug() << Q_FUNC_INFO << "Network";
#ifdef NEW_PROTOCOL_ENABLED
    m_newUdpCommandHandler = new NewUdpCommandHandler(&cmd_parser, this);
#endif
    initSocket();
}

Network::~Network()
{
    qDebug() << Q_FUNC_INFO;

    // Close TCP server (accepts no more connections)
    if (m_tcpServer) {
        m_tcpServer->close();
        // Sockets will be cleaned up via disconnected → deleteLater
    }

    // Stop thread event loop and wait
    if (thread.isRunning()) {
        thread.quit();
        thread.wait(3000);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  initSocket — creates UDP + TCP listeners in the Network thread
// ═══════════════════════════════════════════════════════════════════
void Network::initSocket()
{
    moveToThread(&thread);

    connect(&thread, &QThread::started, this, [this] {

        qDebug() << "************* Network thread id:"
                 << QThread::currentThreadId() << Q_FUNC_INFO;

        // ─── UDP Receive ─────────────────────────────────────────
        socket = new QUdpSocket(this);
        bool udpOk = socket->bind(QHostAddress::AnyIPv4, sm->settings_store.udp_port_dev);
        socket->setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption,
                                QVariant(1024 * 8000));

        if (udpOk)
            qDebug() << "[UDP] Listening on port" << sm->settings_store.udp_port_dev;
        else
            qWarning() << "[UDP] BIND FAILED:" << socket->errorString();

        connect(socket, &QUdpSocket::readyRead, this, &Network::processPendingDatagrams);

        // Запрет термостабилизации ИК-камеры (команда кулера на Говин).
        cmd_parser.setThermoEnabled(sm->settings_store.ir_cam_thermo_en);
        qDebug() << "[IR] Thermostabilization (GOWIN cooler)" << (sm->settings_store.ir_cam_thermo_en ? "enabled" : "disabled");

        // Формат углов в телеметрии: unsigned=[0;360), signed=[-180;180].
        m_telemetry.setAngleModeUnsigned(sm->settings_store.telemetry_angle_mode == "unsigned");
        qDebug() << "[Telemetry] Angle mode:" << sm->settings_store.telemetry_angle_mode;

        // ─── UDP Send (телеметрия → отдельный IP назначения) ──────
        udpSocketSend = new QUdpSocket(this);
        dst_host = QHostAddress(sm->settings_store.ip_telemetry);
        dst_port = sm->settings_store.udp_port_host;

        const bool mcMode = (sm->settings_store.udp_telemetry_mode == "multicast");
        if (mcMode) {
            if (!dst_host.isMulticast()) {
                qWarning() << "[UDP] multicast mode but IP_Telemetry" << dst_host.toString()
                           << "is not multicast — packet will be sent as unicast";
            }
            // TTL=2: хватает для выхода за локальную подсеть через маршрутизатор.
            udpSocketSend->setSocketOption(QAbstractSocket::MulticastTtlOption, QVariant(2));
            udpSocketSend->setSocketOption(QAbstractSocket::MulticastLoopbackOption, QVariant(1));
        }
        qDebug() << "[UDP] Telemetry destination:" << dst_host.toString() << "port" << dst_port
                 << "mode:" << sm->settings_store.udp_telemetry_mode;

        connect(udpSocketSend, &QUdpSocket::bytesWritten, this, [this](qint64) {
            dequeuePacket();
        }, Qt::QueuedConnection);

        // ─── TCP Server (same port as UDP — they coexist) ────────
        m_tcpServer = new QTcpServer(this);

        if (m_tcpServer->listen(QHostAddress::AnyIPv4, sm->settings_store.ctrlAutoCalibPort)) {
            qDebug() << "[TCP] Listening on port" << sm->settings_store.ctrlAutoCalibPort;
            connect(m_tcpServer, &QTcpServer::newConnection,
                    this, &Network::onTcpNewConnection);
        } else {
            qWarning() << "[TCP] LISTEN FAILED:" << m_tcpServer->errorString();
        }

        // ─── Telemetry timer (40 ms = 25 Hz) ─────────────────────
        telemetry_timer = new QTimer(this);
        connect(telemetry_timer, &QTimer::timeout, this, &Network::telemetry_timer_send);
        telemetry_timer->start(sm->settings_store.telemetry_period_ms);

        // ─── Command parser (runs in its own thread via moveToThread) ──
        connect(this, &Network::sig_checkCmd,
                &cmd_parser, &CMD_Parser::proc_checkCmd, Qt::QueuedConnection);

        // Параметры автомата сопровождения
        connect(&cmd_parser, &CMD_Parser::sig_autotrackParamsSet,
                this, &Network::procAutotrackParamsSet);
        connect(&cmd_parser, &CMD_Parser::sig_autotrackParamsGet,
                this, &Network::procAutotrackParamsGet);
        connect(&cmd_parser, &CMD_Parser::sig_autotrackParamsApply,
                this, &Network::procAutotrackParamsApply);
        connect(&cmd_parser, &CMD_Parser::sig_autotrackParamsSave,
                this, &Network::procAutotrackParamsSave);
        // AUTOTUNE_SET_PERIOD (0x41): кэшируем период в settings_store, чтобы
        // следующий AUTOTUNE_START (он применяет tc.autotunePeriodMs) не сбросил
        // runtime-команду на значение из конфига. На диск НЕ пишем — сброс после
        // перезапуска ожидаем; постоянный период задаётся ключом конфига.
        connect(&cmd_parser, &CMD_Parser::sig_autotuneSetPeriod,
                this, [this](int ms) {
            sm->settings_store.trackerCtl.autotunePeriodMs = qBound(5, ms, 100);
            qInfo() << "[AUTOTRACK] autotune period cached:" << ms << "ms";
        });
        connect(this, &Network::sig_tcpResponse, this, [this](const QByteArray &packet) {
            if (m_lastTcpClient && m_lastTcpClient->state() == QAbstractSocket::ConnectedState)
                m_lastTcpClient->write(packet);
        });

        // ─── Telemetry preamble for MPEG-TS KLV ──────────────────
        m_TelemPreamb = QByteArray(5, '\0');
        for (int i = 0; i < 5; i++)
            m_TelemPreamb[i] = static_cast<char>(9 - i);

    }, Qt::DirectConnection);

    QObject::connect(&thread, &QThread::finished, this, &Network::proc_thread_finished);

    thread.start();
}

// ═══════════════════════════════════════════════════════════════════
//  UDP RECEIVE
// ═══════════════════════════════════════════════════════════════════
void Network::processPendingDatagrams()
{
    while (socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<int>(socket->pendingDatagramSize()));

        QHostAddress senderAddr;
        quint16 senderPort;

        socket->readDatagram(datagram.data(), datagram.size(), &senderAddr, &senderPort);

        const QString source = QStringLiteral("UDP %1:%2")
                                   .arg(senderAddr.toString())
                                   .arg(senderPort);

        handleIncomingCommand(datagram, source);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  TCP SERVER HANDLERS
// ═══════════════════════════════════════════════════════════════════
void Network::onTcpNewConnection()
{
    while (m_tcpServer->hasPendingConnections()) {
        QTcpSocket *client = m_tcpServer->nextPendingConnection();

        const QString peerInfo = QStringLiteral("%1:%2")
                                     .arg(client->peerAddress().toString())
                                     .arg(client->peerPort());

        qDebug() << "[TCP] Client connected:" << peerInfo;

        m_tcpBuffers[client] = QByteArray();  // zero-init buffer for this connection

        connect(client, &QTcpSocket::readyRead,    this, &Network::onTcpReadyRead);
        connect(client, &QTcpSocket::disconnected, this, &Network::onTcpDisconnected);
    }
}

void Network::onTcpReadyRead()
{
    auto *client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    // Append all available data to per-connection buffer
    m_tcpBuffers[client].append(client->readAll());

    QByteArray &buf = m_tcpBuffers[client];

    // Extract complete fixed-size packets from the stream
    while (buf.size() >= CMD_PACKET_SIZE) {
        QByteArray packet = buf.left(CMD_PACKET_SIZE);
        buf.remove(0, CMD_PACKET_SIZE);

        const QString source = QStringLiteral("TCP %1:%2")
                                   .arg(client->peerAddress().toString())
                                   .arg(client->peerPort());

        // Запоминаем клиента — ему же вернём ответ на AUTOTRACK_GET_PARAMS.
        m_lastTcpClient = client;
        handleIncomingCommand(packet, source);
    }

    // Overflow guard: if buffer grows without forming valid packets → flush
    if (buf.size() > TCP_MAX_BUFFER) {
        qWarning() << "[TCP] Buffer overflow from" << client->peerAddress().toString()
        << "size=" << buf.size() << "— flushing";
        buf.clear();
    }
}

void Network::onTcpDisconnected()
{
    auto *client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    qDebug() << "[TCP] Client disconnected:"
             << client->peerAddress().toString() << ":" << client->peerPort();

    m_tcpBuffers.remove(client);
    client->deleteLater();
}

// ═══════════════════════════════════════════════════════════════════
//  ПАРАМЕТРЫ АВТОМАТА СОПРОВОЖДЕНИЯ (команды по 52516)
// ═══════════════════════════════════════════════════════════════════
void Network::procAutotrackParamsSet(QByteArray data)
{
    if (data.size() < static_cast<int>(sizeof(AutotrackParamsPacket)))
        return;
    AutotrackParamsPacket p{};
    std::memcpy(&p, data.constData(), sizeof(p));
    if (p.magic != AUTOTRACK_PARAMS_MAGIC || p.version != AUTOTRACK_PARAMS_VERSION) {
        qWarning() << "[AUTOTRACK] invalid params packet";
        return;
    }
    auto &tc = sm->settings_store.trackerCtl;
    tc.Channel[0].Axis[0] = {p.tvKpX,  p.tvKiX,  p.tvKdX,  p.tvILimX,  p.tvOutLimX};
    tc.Channel[0].Axis[1] = {p.tvKpY,  p.tvKiY,  p.tvKdY,  p.tvILimY,  p.tvOutLimY};
    tc.Channel[1].Axis[0] = {p.tpvKpX, p.tpvKiX, p.tpvKdX, p.tpvILimX, p.tpvOutLimX};
    tc.Channel[1].Axis[1] = {p.tpvKpY, p.tpvKiY, p.tpvKdY, p.tpvILimY, p.tpvOutLimY};
    tc.Channel[0].Wide.FovVal = p.tvWideFov;
    tc.Channel[0].Tele.FovVal = p.tvTeleFov;
    tc.Channel[1].Wide.FovVal = p.tpvWideFov;
    tc.Channel[1].Tele.FovVal = p.tpvTeleFov;
    tc.slewLimit   = p.slewLimit;
    tc.stepMs      = static_cast<qint32>(p.stepMs);
    tc.pollFastMs  = static_cast<qint32>(p.pollFastMs);
    tc.trackerFps  = static_cast<qint32>(p.trackerFps);
    sm->settings_store.m_gyroPlatform_statusPollMs    = static_cast<qint32>(p.statusPollMs);
    sm->settings_store.m_gyroPlatform_responseTimeoutMs = static_cast<qint32>(p.responseTimeoutMs);
    tc.useAdapter     = (p.flags & AUTOTRACK_FLAG_USE_ADAPTER)   != 0;
    tc.useDtPid       = (p.flags & AUTOTRACK_FLAG_USE_DT_PID)    != 0;
    tc.useVelocityFF  = (p.flags & AUTOTRACK_FLAG_USE_VELOCITY_FF)!= 0;
    tc.useTwoDof      = (p.flags & AUTOTRACK_FLAG_USE_TWO_DOF)   != 0;
    tc.eventDrivenStep= (p.flags & AUTOTRACK_FLAG_EVENT_DRIVEN)  != 0;
    tc.useTrapezoid   = (p.flags & AUTOTRACK_FLAG_USE_TRAPEZOID) != 0;
    tc.diagonalAutotune = (p.flags & AUTOTRACK_FLAG_DIAGONAL_AUTOTUNE) != 0;
    tc.trapAccelYaw   = p.trapAccelYaw;
    tc.trapAccelPitch = p.trapAccelPitch;
    m_autotrackPending = true;
    m_autotrackApplied = false;
    qInfo() << "[AUTOTRACK] params received (not applied yet)";
}

void Network::procAutotrackParamsGet()
{
    const auto &tc = sm->settings_store.trackerCtl;
    AutotrackParamsPacket p{};
    p.magic = AUTOTRACK_PARAMS_MAGIC;
    p.version = AUTOTRACK_PARAMS_VERSION;
    p.tvKpX=tc.Channel[0].Axis[0].Kp;  p.tvKiX=tc.Channel[0].Axis[0].Ki;  p.tvKdX=tc.Channel[0].Axis[0].Kd;  p.tvILimX=tc.Channel[0].Axis[0].ILim;  p.tvOutLimX=tc.Channel[0].Axis[0].OutLim;
    p.tvKpY=tc.Channel[0].Axis[1].Kp;  p.tvKiY=tc.Channel[0].Axis[1].Ki;  p.tvKdY=tc.Channel[0].Axis[1].Kd;  p.tvILimY=tc.Channel[0].Axis[1].ILim;  p.tvOutLimY=tc.Channel[0].Axis[1].OutLim;
    p.tpvKpX=tc.Channel[1].Axis[0].Kp; p.tpvKiX=tc.Channel[1].Axis[0].Ki; p.tpvKdX=tc.Channel[1].Axis[0].Kd; p.tpvILimX=tc.Channel[1].Axis[0].ILim; p.tpvOutLimX=tc.Channel[1].Axis[0].OutLim;
    p.tpvKpY=tc.Channel[1].Axis[1].Kp; p.tpvKiY=tc.Channel[1].Axis[1].Ki; p.tpvKdY=tc.Channel[1].Axis[1].Kd; p.tpvILimY=tc.Channel[1].Axis[1].ILim; p.tpvOutLimY=tc.Channel[1].Axis[1].OutLim;
    p.tvWideFov=tc.Channel[0].Wide.FovVal; p.tvTeleFov=tc.Channel[0].Tele.FovVal;
    p.tpvWideFov=tc.Channel[1].Wide.FovVal; p.tpvTeleFov=tc.Channel[1].Tele.FovVal;
    p.slewLimit=tc.slewLimit;
    p.stepMs=tc.stepMs; p.pollFastMs=tc.pollFastMs; p.trackerFps=tc.trackerFps;
    p.statusPollMs=sm->settings_store.m_gyroPlatform_statusPollMs;
    p.responseTimeoutMs=sm->settings_store.m_gyroPlatform_responseTimeoutMs;
    p.flags = (tc.useAdapter ? AUTOTRACK_FLAG_USE_ADAPTER : 0)
            | (tc.useDtPid ? AUTOTRACK_FLAG_USE_DT_PID : 0)
            | (tc.useVelocityFF ? AUTOTRACK_FLAG_USE_VELOCITY_FF : 0)
            | (tc.useTwoDof ? AUTOTRACK_FLAG_USE_TWO_DOF : 0)
            | (tc.eventDrivenStep ? AUTOTRACK_FLAG_EVENT_DRIVEN : 0)
            | (tc.useTrapezoid ? AUTOTRACK_FLAG_USE_TRAPEZOID : 0)
            | (tc.diagonalAutotune ? AUTOTRACK_FLAG_DIAGONAL_AUTOTUNE : 0);
    p.trapAccelYaw = tc.trapAccelYaw;
    p.trapAccelPitch = tc.trapAccelPitch;
    emit sig_tcpResponse(QByteArray(reinterpret_cast<const char*>(&p), sizeof(p)));
}

void Network::procAutotrackParamsApply()
{
    if (!m_autotrackPending) {
        qWarning() << "[AUTOTRACK] APPLY ignored: no SET received";
        return;
    }
    emit sig_autotrackParamsApply();
    m_autotrackApplied = true;
    qInfo() << "[AUTOTRACK] params applied";
}

void Network::procAutotrackParamsSave()
{
    if (!m_autotrackApplied) {
        qWarning() << "[AUTOTRACK] SAVE ignored: params were not APPLYed";
        return;
    }
    // Пишем ТОЛЬКО параметры автомата сопровождения, остальной конфиг не трогаем.
    sm->saveAutotrackParams();
    m_autotrackApplied = false;
    m_autotrackPending = false;
    qInfo() << "[AUTOTRACK] params saved to config.ini (targeted)";
}

// ═══════════════════════════════════════════════════════════════════
//  COMMON COMMAND DISPATCH (UDP + TCP converge here)
// ═══════════════════════════════════════════════════════════════════
void Network::handleIncomingCommand(const QByteArray &packet, const QString &source)
{
#ifdef NEW_PROTOCOL_ENABLED
    // Новые сообщения приходят по UDP и имеют переменную длину. Старый
    // протокол (516 байт) оставляем на прежнем пути без изменений.
    if (source.startsWith(QStringLiteral("UDP "))
        && NewUdpCommandHandler::recognizesProtocol(packet)) {
        m_newUdpCommandHandler->processDatagram(packet, source);
        return;
    }
#endif

    // Контракт запроса: ровно CMD_PACKET_SIZE (516) байт, код команды — msg->CODE.
    // AUTOTUNE_SET_PERIOD (0x41) несёт период в мс в ПЕРВОМ байте msg->PAYLOAD[0];
    // размер/раскладка пакета при этом не меняются (PAYLOAD[12] + RESERVE[488]).
    // Quick size check before dispatching to parser
    if (packet.size() != CMD_PACKET_SIZE) {
        qWarning() << "[CMD] Invalid packet size" << packet.size()
        << "from" << source << "— dropped";
        return;
    }

    qDebug() << "[CMD]" << source << "size:" << packet.size();
    emit sig_checkCmd(packet);
}

// ═══════════════════════════════════════════════════════════════════
//  TELEMETRY TIMER (25 Hz)
// ═══════════════════════════════════════════════════════════════════
void Network::telemetry_timer_send()
{
    if (m_gst_wrapper == nullptr) return;

    // Опрос рамки трекера вынесен в Main_app::m_trackerPollTimer (20 мс), чтобы
    // контур сопровождения не был привязан к 25-Гц частоте телеметрии.

    // Build telemetry packet
    auto ba_sdata = m_telemetry.setServiceData();

    if (sm->settings_store.mpeg_ts_telemetry_en) {
        // Embed into MPEG-TS as KLV (преамбула + 0x04 — только для KLV-ветки).
        QByteArray klv = ba_sdata;
        klv[0] = 0x04;
        klv.prepend(m_TelemPreamb);
        emit sig_MPEG_TS_Telemetry(klv);
    }

    // Автономная UDP-телеметрия — НЕЗАВИСИМЫЙ режим (false / true / multicast):
    // шлём всегда при включении, в том числе одновременно с KLV.
    if (sm->settings_store.udp_telemetry_mode != "false") {
        m_udpFifo.push_back(ba_sdata);   // "чистый" udp_service_pack без преамбулы
    }

    dequeuePacket();
}

// ═══════════════════════════════════════════════════════════════════
//  UDP TX QUEUE (non-MPEGTS mode)
// ═══════════════════════════════════════════════════════════════════
void Network::dequeuePacket()
{
    if (m_udpFifo.empty()) return;

    int cnt = UDP_TX_BATCH;

    while (cnt-- > 0 && !m_udpFifo.empty()) {
        const auto &packet = m_udpFifo.front();
        bytesToBeWritten += static_cast<quint64>(packet.size());

        if (auto res = udpSocketSend->writeDatagram(packet, dst_host, dst_port); res >= 0) {
            m_udpFifo.pop_front();
        } else {
            txActive = false;
            // Retry later when socket becomes writable again
            QMetaObject::invokeMethod(this, &Network::dequeuePacket, Qt::QueuedConnection);
            return;
        }
    }

    txActive = !m_udpFifo.empty();
}

// ═══════════════════════════════════════════════════════════════════
//  THREAD FINISHED — cleanup
// ═══════════════════════════════════════════════════════════════════
void Network::proc_thread_finished()
{
    qDebug() << Q_FUNC_INFO;

    // Stop telemetry timer
    if (telemetry_timer) {
        telemetry_timer->stop();
        delete telemetry_timer;
        telemetry_timer = nullptr;
    }

    // Close TCP server — deletes all child sockets via QObject tree
    if (m_tcpServer) {
        m_tcpServer->close();
        // Sockets owned by QTcpServer → deleted when this object is destroyed
        m_tcpBuffers.clear();
        m_tcpServer = nullptr;
    }

    // Close UDP sockets (owned by 'this' via parent-child, auto-deleted)
    if (socket) {
        socket->close();
    }
    if (udpSocketSend) {
        udpSocketSend->close();
    }
}

// ═══════════════════════════════════════════════════════════════════
//  STATUS HANDLERS — called via QueuedConnection from other threads
//  All execute in Network::thread, so m_telemetry access is safe.
// ═══════════════════════════════════════════════════════════════════

void Network::procVICAPstatus(CameraStatus status)
{
    m_telemetry.procVICAPstatus(status);

    float tvFieldV = 0.0f;
    const float tvFieldH = m_telemetry.getTvFieldGrad(&tvFieldV);
    emit tvFieldChanged(tvFieldV, tvFieldH );
}

void Network::procLDCstatus(LDC_STATE dev_state)
{
    m_telemetry.procLDCstatus(dev_state);
}

void Network::procJ200status(J200_DEVSTATE ds)
{
    // Записываем в телеметрию (для UDP пакета)
    m_telemetry.procJ200status(ds);

    // Считаем FOV и ЭМИТИМ сигнал для GyroPlatformHandler
    float fovW, fovH;
    Telemetry::calcIrFov(ds.zoomPosition, fovW, fovH);
    emit sig_irFieldChanged(fovW, fovH);
}

void Network::proc_MINI640_State(MINI640_DEV_STATE dev_state)
{
    m_telemetry.proc_MINI640_State(dev_state);
}

void Network::procGspStatus(const bool connected)
{
    m_telemetry.procGspStatus(connected);
}

void Network::procGspPositionMode(const bool zero, const bool pohod, const bool pilot,
                                  const bool park, const bool stabilization)
{
    m_telemetry.procGspPositionMode(zero, pohod, pilot, park, stabilization);
}

void Network::procGspMotorAngle(const float rawX, const float rawZ)
{
    // ВАЖНО, Mapping осей (раньше было перепутано):
    //   GyroPlatformHandler эмитит motorAngleChanged(-pitch, yaw):
    //     rawX = -pitch → ось X (тангаж)
    //     rawZ =  yaw   → ось Z (рыскание)
    //   Telemetry::procGspMotorAngle(a, b) кладёт a в ANGLE_Z, b в ANGLE_Y;
    //   терминал читает ANGLE_Z как x_angle (pitch), ANGLE_Y как z_angle (yaw).
    // Поэтому из rawX вычитаем zero_X, из rawZ — zero_Z.
    const float offX = sm->settings_store.m_gyroPlatform_zero_x_offset;
    const float offZ = sm->settings_store.m_gyroPlatform_zero_z_offset;
    const float correctedX = rawX - offX;
    const float correctedZ = rawZ - offZ;

    // Контрольный вывод раз в секунду. В unsigned-режиме печатаем углы уже
    // нормализованными — в логе не должно быть отрицательных значений.
    // correctedX/correctedZ НЕ нормализуем: telemetry сделает это один раз;
    // здесь только отображение (идемпотентно, на математику не влияет).
    static qint64 s_lastLogMs = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - s_lastLogMs > 1000) {
        s_lastLogMs = now;
        // qDebug() << "[GSP] angle raw X=" << shownAngle(rawX, sm)
        //          << "Z=" << shownAngle(rawZ, sm)
        //          << "offset X=" << offX << "Z=" << offZ
        //          << "-> corrected X=" << shownAngle(correctedX, sm)
        //          << "Z=" << shownAngle(correctedZ, sm);
    }

    // Первый аргумент → ANGLE_Z → x_angle; второй → ANGLE_Y → z_angle.
    m_telemetry.procGspMotorAngle(correctedX, correctedZ);
}

void Network::procTrackerDiag(const TrackDiag &d)
{
    m_telemetry.procDiag(d);
}

void Network::procGspMotorSpeed(const float rawYaw, const float rawPitch)
{
    // Та же перестановка осей, что и для углов:
    //   motorSpeedChanged эмитит (yaw, pitch), а Telemetry::procGspMotorSpeed(a,b)
    //   кладёт a в SPEED_Z (терминал → speed_x/pitch), b в SPEED_Y (→ speed_z/yaw).
    //   Значит подаём (pitch, yaw).
    m_telemetry.procGspMotorSpeed(rawPitch, rawYaw);
}

void Network::procUpdateTrackerObject(ushort x, ushort y, ushort width, ushort height)
{
    m_telemetry.proc_UpdateTrackerObject(x, y, width, height);
}

void Network::procUpdateActiveLockTracking(bool active, bool tracking)
{
    m_telemetry.proc_UpdateTrackerActiveLockTracking(active, tracking);
}

// ═══════════════════════════════════════════════════════════════════
//  LEGACY (unused in MPEG-TS mode, kept for non-MPEGTS fallback)
// ═══════════════════════════════════════════════════════════════════
void Network::frameSend()
{
   // Q_UNUSED(isBusy);
}

void Network::procSetTrackerChannel(quint8 ch_id)
{
    m_telemetry.procSetTrackerChannel(ch_id);
}

void Network::procSetNewZeroAngleX(const float angle)
{
    // В логе показываем угол в формате Telemetry.Angle_Mode; в конфиг пишем
    // ИСХОДНОЕ смещение — это разность, а не абсолютный угол (знак важен).
    qDebug() << "[NET] procSetNewZeroAngleX ENTER" << shownAngle(angle, sm);
    sm->saveGspZeroXOffset(angle);
    qDebug() << "[NET] procSetNewZeroAngleX LEAVE";
}

void Network::procSetNewZeroAngleZ(const float angle)
{
    qDebug() << "[NET] procSetNewZeroAngleZ ENTER" << shownAngle(angle, sm);
    sm->saveGspZeroZOffset(angle);
    qDebug() << "[NET] procSetNewZeroAngleZ LEAVE";
}

