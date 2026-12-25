#include "camera_ev9500m_worker.h"
#include <QThread>
#include <QTimer>

Camera_EV9500M_Worker::Camera_EV9500M_Worker() {}

Camera_EV9500M_Worker::~Camera_EV9500M_Worker()
{
    qDebug() << Q_FUNC_INFO;

    // Сначала останавливаем поток воркера (таймер и VISCA живут в нём),
    // и только потом удаляем QTimer — так исключается доступ из main thread
    // к объекту, перемещённому в worker.
    thread.quit();       // FIX: quit() вместо exit() — корректный останов event loop
    thread.wait(3000);   // FIX: с таймаутом, чтобы не зависнуть навсегда

    if (m_timer) {
        m_timer->stop();
        delete m_timer;
        m_timer = nullptr;
    }

    qDebug() << Q_FUNC_INFO << "exit";
}


void Camera_EV9500M_Worker::proc_Thread_Finished()
{
    qDebug() << Q_FUNC_INFO;
}


/* ========================================================================
 * FIX #8: cameraInit — защита от повторного вызова + корректное создание таймера
 * ======================================================================== */
void Camera_EV9500M_Worker::cameraInit()
{
    if (m_timer) {
        qWarning() << Q_FUNC_INFO << "Already initialized";
        return;   // FIX: защита от повторного вызова
    }

    // Как у LDC20I/MINI640: весь объект (слоты + таймер + TVCamera) живёт
    // в отдельном потоке. Раньше moveToThread отсутствовал, поэтому 9 VISCA
    // inquiry с waitForReadyRead блокировали главный поток Qt на ~120 мс.
    moveToThread(&thread);

    QObject::connect(&thread, &QThread::started, this, [this]() {
        qDebug() << Q_FUNC_INFO << "Camera VISCA thread id:" << QThread::currentThreadId();
        m_timer = new QTimer(this);   // Создаём в worker-потоке (parent = this)
        connect(m_timer, &QTimer::timeout, this, &Camera_EV9500M_Worker::timeout);
    }, Qt::QueuedConnection);

    QObject::connect(&thread, &QThread::finished, this, &Camera_EV9500M_Worker::proc_Thread_Finished);

    thread.start();
}


/* ========================================================================
 * FIX #9: proc_VISCA_CONNECT — ограничение попыток + очистка буфера
 * ======================================================================== */
void Camera_EV9500M_Worker::proc_VISCA_CONNECT(QString portName, quint32 baudrate)
{
    qDebug() << Q_FUNC_INFO << portName << baudrate;
    m_uartPortName = portName;
    m_uartBaudrate = baudrate;

    // Ровно ОДНО полное закрытие перед каждым открытием. Раньше проверяли
    // m_isConnected, который сбрасывается в proc_VISCA_DISCONNECT() ДО
    // фактического закрытия UART — повторный connect мог попасть на порт
    // с неочищенным VISCA-состоянием предыдущей сессии.
    m_cam.disconnect();   // идемпотентно: close неоткрытого порта безопасен
    m_isConnected = false;
    m_reconnectPending = false;
    if (m_timer) m_timer->stop();

    const int MAX_RETRIES = 10;
    int retries = 0;
    bool connected = false;

    while (retries < MAX_RETRIES) {
        if (m_cam.connect(portName, baudrate) == VISCA_SUCCESS) {
            connected = true;
            break;
        }
        m_cam.disconnect();
        retries++;
        qWarning() << Q_FUNC_INFO << "Connection attempt" << retries << "failed";

        // FIX: sleep в worker-потоке допустим, т.к. это не GUI thread
        QThread::sleep(1);
    }

    if (connected) {
        m_isConnected = true;
        m_reconnectPending = false;
        ++m_nrGeneration;   // инвалидируем отложенные повторы прошлого подключения
        if (m_timer) {
            // 9 inquiry раз в 500 мс блокировали main thread на ~120 мс.
            // Теперь один inquiry за тик, полный цикл ~9*60 = 540 мс.
            m_statusQueryIdx = 0;
            m_statusCycleOk = true;
            m_timer->start(60);
        }
        qDebug() << Q_FUNC_INFO << "Camera connected after" << retries + 1 << "attempts";

        // НЕ шлём команды сразу после VISCA_clear: камера ещё инициализируется
        // и отвечает 0x41 (Command Not Executable). Откладываем на 1 с.
        const int gen = m_nrGeneration;
        QTimer::singleShot(1000, this, [this, gen]() {
            if (!m_isConnected || gen != m_nrGeneration) return;
            applyWideD();
            if (m_nr2d >= 0 || m_nr3d >= 0) applyNrLevels(0);
        });
    } else {
        m_isConnected = false;
        qCritical() << Q_FUNC_INFO << "Connection failed after" << MAX_RETRIES << "attempts";
    }

    emit sig_connected(m_isConnected);
}


void Camera_EV9500M_Worker::applyWideD()
{
    // Выполняем ТОЛЬКО если ключ явно включён в конфиге. По умолчанию не трогаем
    // текущее состояние камеры ( Wide-D обычно Off — см. initial settings PDF).
    if (!m_wideDEnabled) return;

    // EVCAM_MODE_ON = 0x02 → VISCA_set_wd_on(), по протоколу ГОЭН-220.
    const quint32 err = m_cam.executeCommand(TVCamera::WideDMode, EVCAM_MODE_ON);
    qInfo() << "[EV9500M] Wide-D enable requested"
            << (err == VISCA_SUCCESS ? "OK" : "FAILED");

    // Проверяем, что камера действительно перешла в Wide-D (по PDF, стр. 39:
    // CAM_WDModeInq 02 = Wide-D On).
    quint8 wd = 0xFF;
    if (m_cam.getWideDMode(wd)) {
        qInfo() << "[EV9500M] Wide-D verify: mode=0x" << Qt::hex << wd << Qt::dec
                << (wd == 0x02 ? "ON" : "NOT ON — check camera state");
    } else {
        qWarning() << "[EV9500M] Wide-D verify FAILED (inquiry error)";
    }

    // После включения Wide-D камера сама выключает 3DNR и переводит NR в
    // independent-режим — это учитываем в applyNrLevels().
}

void Camera_EV9500M_Worker::applyNrLevels(int attempt)
{
    if (!m_isConnected) return;

    // Сначала ОПРАШИВАЕМ текущее состояние: если камера уже в нужном режиме —
    // вообще не шлём команд (7F cam отвергает, а уровни уже выставлены).
    quint8 normalPq = 0xFF, cur2 = 0xFF, cur3 = 0xFF;
    const bool stateRead = m_cam.getNrState(normalPq, cur2, cur3);

    // При включённом Wide-D по спецификации 3DNR выключен камерой —
    // истинное ожидаемое значение равно 0, а не значению из конфига.
    const int expect3 = m_wideDEnabled ? 0 : m_nr3d;

    if (m_nr2d >= 0 && expect3 >= 0) {
        if (stateRead && cur2 == m_nr2d && cur3 == expect3) {
            qInfo() << "[EV9500M] 2DNR/3DNR already set: 2D=" << cur2 << "3D=" << cur3
                    << "(pq=" << Qt::hex << normalPq << Qt::dec
                    << ", Wide-D=" << (m_wideDEnabled ? "ON" : "OFF")
                    << ") — no command sent";
            return;
        }

        // VISCA_set_23dnr(): младший полубайт = 2D NR, старший = 3D NR.
        const quint32 packed = static_cast<quint32>((expect3 & 0x0F) << 4) | (m_nr2d & 0x0F);
        const quint32 err = m_cam.executeCommand(TVCamera::Nr2D3D, packed);
        const QString what = QStringLiteral("2DNR/3DNR 2D=%1 3D=%2 packed=0x%3 Wide-D=%4")
                                 .arg(m_nr2d).arg(expect3).arg(packed, 0, 16)
                                 .arg(m_wideDEnabled ? "ON" : "OFF");
        if (err == VISCA_SUCCESS) {
            qInfo() << "[EV9500M] NR applied:" << what;
            return;
        }

        if (attempt == 0) m_cam.logNrDiagnostics();
        const int gen = m_nrGeneration;
        if (attempt < 3) {
            const int delayMs = 1000 << attempt;
            qWarning() << "[EV9500M] NR rejected (attempt" << attempt
                       << ") — retry in" << delayMs << "ms:" << what;
            QTimer::singleShot(delayMs, this, [this, attempt, gen]() {
                if (m_isConnected && gen == m_nrGeneration) applyNrLevels(attempt + 1);
            });
        } else {
            const int level = qMax(m_nr2d, expect3);
            const quint32 errNormal = m_cam.executeCommand(
                TVCamera::SetNR, static_cast<quint32>(level));
            qWarning() << "[EV9500M] NR FAILED after 4 attempts:" << what
                       << "— fallback to normal CAM_NR level" << level
                       << (errNormal == VISCA_SUCCESS ? "OK" : "FAILED");
        }
        return;
    }

    if (m_nr2d >= 0) {
        if (stateRead && normalPq == m_nr2d) {
            qInfo() << "[EV9500M] NR already set: pq=" << normalPq << "— no command sent";
            return;
        }
        const quint32 err = m_cam.executeCommand(TVCamera::NrLevel,
                                                 static_cast<quint32>(m_nr2d));
        qInfo() << "[EV9500M] NR applied: pq=" << m_nr2d
                << (err == VISCA_SUCCESS ? "OK" : "FAILED");
    }
}

void Camera_EV9500M_Worker::proc_VISCA_DISCONNECT()
{
    ++m_nrGeneration;   // отменяем отложенные повторы NR и Wide-D
    m_reconnectPending = false;
    if (m_timer) {
        m_timer->stop();
    }

    // Порядок ВАЖЕН: сначала реально закрываем UART и сбрасываем адресацию
    // VISCA, и только потом меняем флаги и уведомляем подписчиков.
    // Раньше sig_connected(false) уходил ДО m_cam.disconnect(), из-за чего
    // Main_app трактовал штатный выход как отказ подключения и ставил таймер
    // рестарта MPEG-TS; новый connect мог стартовать против ещё открытого
    // порта со старыми broadcast/address.
    m_cam.disconnect();
    qDebug() << "EV9500M UART closed";

    m_isConnected = false;
    emit sig_disconnected();
}


void Camera_EV9500M_Worker::proc_VISCA_CMD(TVCamera::Command cmd, quint32 value)
{
    if (!m_isConnected) {
        qWarning() << Q_FUNC_INFO << "Camera not connected, ignoring command";
        return;
    }

    if (m_cam.executeCommand(cmd, value) != VISCA_SUCCESS) {
        qDebug() << "Visca command error for cmd:" << cmd;
    }
}


/* ========================================================================
 * FIX #10: timeout — корректная проверка результатов (после исправления bool)
 * ======================================================================== */
void Camera_EV9500M_Worker::timeout()
{
    // TVCamera больше не владеет отдельным QTimer: его старый таймер
    // оставался в главном потоке после переноса worker в VISCA-поток.
    m_cam.pollBusyTimeout();

    if (m_reconnectPending) {
        m_cam.disconnect();
        if (m_cam.connect(m_uartPortName, m_uartBaudrate) == VISCA_SUCCESS) {
            m_isConnected = true;
            m_reconnectPending = false;
            m_statusQueryIdx = 0;
            m_statusCycleOk = true;
            if (m_timer)
                m_timer->start(60);
            ++m_nrGeneration;
            qInfo() << "[EV9500M] UART and camera reconnected";

            const int gen = m_nrGeneration;
            QTimer::singleShot(1000, this, [this, gen]() {
                if (!m_isConnected || m_reconnectPending || gen != m_nrGeneration)
                    return;
                applyWideD();
                if (m_nr2d >= 0 || m_nr3d >= 0)
                    applyNrLevels(0);
            });
        }
        return;
    }

    if (!m_isConnected) return;

    // Запросы состояния отправляются на камеру ВСЕГДА — busy не должен
    // останавливать опрос и телеметрию. busy запрещает только новые команды
    // движения фокуса/зума (проверяется в TVCamera::executeCommand).
    //
    // ★ РАЗБИВКА ПО ТИКАМ: раньше здесь подряд выполнялись 9 VISCA inquiry,
    // каждый с waitForReadyRead() в главном потоке Qt → 120 мс блокировки
    // каждые 500 мс, из-за чего залипали контур сопровождения и его watchdog.
    // Теперь за один тик (60 мс) уходит только ОДИН запрос.
    bool ok = false;
    switch (m_statusQueryIdx % 9) {
    case 0: ok = m_cam.getTemperature();     break;
    case 1: ok = m_cam.getIris();            break;
    case 2: ok = m_cam.getShutter();         break;
    case 3: ok = m_cam.getGain();            break;
    case 4: ok = m_cam.getContrast();        break;
    case 5: ok = m_cam.getFocusMode();       break;
    case 6: ok = m_cam.getFocusValue();      break;
    case 7: ok = m_cam.getZoomValue();       break;
    case 8: ok = m_cam.getAWBDisplayMode();  break;
    }
    m_statusCycleOk &= ok;

    if (m_statusQueryIdx % 9 == 8) {
        // Ошибка отдельного inquiry не означает отключение камеры: UART и
        // VISCA-состояние сохраняются, следующий цикл продолжает опрос.
        // После полного неуспешного цикла переподключаем UART и камеру.
        if (!m_statusCycleOk) {
            m_isConnected = false;
            m_reconnectPending = true;
            m_statusQueryIdx = 0;
            if (m_timer)
                m_timer->start(1000);
            qWarning() << "[EV9500M] diagnostics failed; reconnecting UART";
        }
        m_statusCycleOk = true;
    }
    ++m_statusQueryIdx;

    CameraStatus status = *m_cam.status();
    emit sig_sendStatus(status);
}
