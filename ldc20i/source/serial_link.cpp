// Обмен байтами через последовательный порт (Qt SerialPort).
#include "serial_link.h"
#include <QElapsedTimer>

namespace {
constexpr int kInterByteGapMs = 30;

void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}
}

bool SerialLink::open(const QString &portName, qint32 baudRate, QString *error)
{
    if (m_port.isOpen())
        m_port.close();

    m_port.setPortName(portName);
    m_port.setBaudRate(baudRate);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_port.open(QIODevice::ReadWrite)) {
        setError(error, m_port.errorString());

        return false;
    }

    m_port.clear();

    return true;
}

void SerialLink::close()
{
    if (m_port.isOpen())
        m_port.close();
}

bool SerialLink::isOpen() const
{
    return m_port.isOpen();
}

bool SerialLink::transact(const QByteArray &request, QByteArray *response, int timeoutMs, QString *error,
                          const std::function<bool(const QByteArray &)> &isComplete)
{
    if (!m_port.isOpen()) {
        setError(error, "port is not open");
        return false;
    }

    m_port.clear(QSerialPort::Input);

    if (m_port.write(request) != request.size()) {
        setError(error, "write failed: " + m_port.errorString());
        return false;
    }
    if (!m_port.waitForBytesWritten(timeoutMs)) {
        setError(error, "write timeout: " + m_port.errorString());
        return false;
    }

    response->clear();

    if (isComplete) {
        QElapsedTimer timer;
        timer.start();

        while (true) {
            const qint64 left = timeoutMs - timer.elapsed();
            if (left <= 0)
                break;

            if (!m_port.waitForReadyRead(static_cast<int>(left)))
                break;

            response->append(m_port.readAll());

            if (isComplete(*response))
                return true;
        }

        if (response->isEmpty())
            setError(error, QString("timeout: no reply within %1 ms").arg(timeoutMs));
        else
            setError(error, QString("timeout: %1 bytes received, but no matching answer within %2 ms")
                                .arg(response->size()).arg(timeoutMs));
        return false;
    }

    if (!m_port.waitForReadyRead(timeoutMs)) {
        setError(error, QString("timeout: no reply within %1 ms").arg(timeoutMs));
        return false;
    }
    response->append(m_port.readAll());

    while (m_port.waitForReadyRead(kInterByteGapMs))
        response->append(m_port.readAll());

    return true;
}

void SerialLink::listen(int durationMs, QList<QPair<qint64, QByteArray>> *chunks)
{
    chunks->clear();
    if (!m_port.isOpen())
        return;

    m_port.clear(QSerialPort::Input);
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < durationMs) {
        const int left = static_cast<int>(durationMs - timer.elapsed());
        if (m_port.waitForReadyRead(left > 50 ? 50 : left))
            chunks->append(qMakePair(timer.elapsed(), m_port.readAll()));
    }
}
