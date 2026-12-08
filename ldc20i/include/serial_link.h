// Канал связи с дальномером.
#pragma once

#include <QByteArray>
#include <QSerialPort>
#include <QString>
#include <functional>
#include <QList>
#include <QPair>

class SerialLink

{
public:
    bool open(const QString &portName, qint32 baudRate, QString *error);

    void close();

    bool isOpen() const;

    bool transact(const QByteArray &request, QByteArray *response, int timeoutMs, QString *error,
                  const std::function<bool(const QByteArray &)> &isComplete = nullptr);

    void listen(int durationMs, QList<QPair<qint64, QByteArray>> *chunks);

private:
    QSerialPort m_port;
};
