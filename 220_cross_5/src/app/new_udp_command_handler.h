#ifndef NEW_UDP_COMMAND_HANDLER_H
#define NEW_UDP_COMMAND_HANDLER_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QtGlobal>

#include "ev9500m/camera_ev9500m.h"
#include "j200/lens_j200_wrapper.h"
#include "mini640/mini640_worker.h"

class CMD_Parser;

class NewUdpCommandHandler : public QObject
{
    Q_OBJECT

public:
    explicit NewUdpCommandHandler(CMD_Parser *signalBus, QObject *parent = nullptr);

    static bool recognizesProtocol(const QByteArray &datagram);
    void processDatagram(const QByteArray &datagram, const QString &source);

signals:
    void sig_setDrivePositionMode(bool zero, bool pohod, bool pilot, bool park);
    void sig_setStabilization(bool enable);
    void sig_setControlSpeed(float z, float x);
    void sig_setControlPositionAbs(float z, float x);
    void sig_VISCA_CMD(TVCamera::Command cmd, quint32 value);
    void sig_J200_CMD(J200_CMD_enum cmd, quint32 par1, quint32 par2);
    void sig_MINI640_CMD(MINI640_CMD_enum cmd, quint32 uvalue, float fvalue);

private:
    static void dispatchStub(quint16 descriptor, quint16 messageNumber,
                             qsizetype payloadSize, const QString &source,
                             const QString &reason = {});
};

#endif // NEW_UDP_COMMAND_HANDLER_H
