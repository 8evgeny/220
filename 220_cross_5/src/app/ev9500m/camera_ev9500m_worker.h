#ifndef CAMERA_EV9500M_WORKER_H
#define CAMERA_EV9500M_WORKER_H

#include "camera_ev9500m.h"
#include <QObject>
#include <QThread>
#include <QTimer>

class Camera_EV9500M_Worker : public QObject
{
    Q_OBJECT
    QThread thread;

public:
    explicit Camera_EV9500M_Worker();
    ~Camera_EV9500M_Worker();
    void cameraInit();

    // Уровни 2D/3D NR из конфига. -1 = не отправлять команду.
    void setNrLevels(int dnr2, int dnr3) { m_nr2d = dnr2; m_nr3d = dnr3; }
    void setWideDEnabled(bool en) { m_wideDEnabled = en; }

private:
    void applyWideD();
    void applyNrLevels(int attempt = 0);

    TVCamera m_cam;
    QTimer *m_timer = nullptr;   // FIX: инициализация в nullptr
    bool m_isConnected = false;
    bool m_reconnectPending = false;
    QString m_uartPortName;
    quint32 m_uartBaudrate = 0;
    // VISCA-опрос разбит на 9 тактов по 60 мс: по одному inquiry за тик.
    // Раньше все 9 геттеров вызывались подряд раз в 500 мс и блокировали
    // главный поток Qt на ~120 мс (9 × waitForReadyRead), из-за чего
    // залипали контур сопровождения и его watchdog.
    int  m_statusQueryIdx{0};
    bool m_statusCycleOk{true};
    int m_nr2d = -1;
    int m_nr3d = -1;
    bool m_wideDEnabled = false;
    // Отложенная отправка NR: камера после VISCA_clear часто отвечает 0x41
    // (Command Not Executable), пока не закончит внутреннюю инициализацию.
    int m_nrGeneration = 0;      // увеличиваем на reconnect/disconnect — старые повторы не применяем

public slots:
    void proc_VISCA_CMD(TVCamera::Command cmd, quint32 value);
    void proc_VISCA_CONNECT(QString portName, quint32 baudrate);
    void proc_VISCA_DISCONNECT();
    void timeout();
    void proc_Thread_Finished();

signals:
    // Результат ПОПЫТКИ подключения (true/false). Не используется для
    // уведомления о нормальном отключении — иначе Main_app принимает штатный
    // shutdown за "10 неудач UART" и рестартует MPEG-TS пайплайн.
    void sig_connected(bool isConnected);
    // Штатное отключение VISCA (выход/рестарт пайпа). Приходит ПОСЛЕ того,
    // как UART реально закрыт и состояние сброшено.
    void sig_disconnected();
    void sig_sendStatus(CameraStatus status);
};

#endif // CAMERA_EV9500M_WORKER_H
