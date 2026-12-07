/*
 * VISCA(tm) Camera Control Library — POSIX platform (FIXED)
 */

#include "libvisca.h"
#include <qserialport.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <QDebug>

extern "C" {

/* implemented in libvisca.c */
void _VISCA_append_byte(VISCAPacket_t *packet, unsigned char byte);
void _VISCA_init_packet(VISCAPacket_t *packet);
unsigned int _VISCA_get_reply(VISCAInterface_t *iface, VISCACamera_t *camera);
unsigned int _VISCA_send_packet_with_reply(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet);

// Раньше это были ГЛОБАЛЬНЫЕ объекты, созданные при статической инициализации
// в главном потоке. После перевода Camera_EV9500M_Worker в отдельный поток
// QSerialPort остался бы привязан к main thread — использование из worker
// привело бы к предупреждениям Qt и неопределённому поведению. Теперь объекты создаются
// лениво при первом вызове VISCA (уже в потоке воркера).
static QSerialPort &viscaPort()
{
    static QSerialPort port;
    return port;
}
static QByteArray &viscaBuff()
{
    static QByteArray buff;
    return buff;
}

/* ========================================================================
 * FIX #1: Инициализация err + waitForBytesWritten + проверка результата write
 * ======================================================================== */
uint32_t
_VISCA_write_packet_data(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet)
{
    if (!viscaPort().isOpen())
        return VISCA_FAILURE;

    qint64 written = viscaPort().write((char*)packet->bytes, packet->length);
    if (written < 0 || written != (qint64)packet->length) {
        qWarning() << "VISCA write failed:" << viscaPort().errorString();
        return VISCA_FAILURE;
    }

    // FIX: Дожидаемся физической отправки байтов в UART
    if (!viscaPort().waitForBytesWritten(500)) {
        qWarning() << "VISCA write timeout (bytes not flushed)";
        return VISCA_TIMEOUT;
    }

    return VISCA_SUCCESS;
}


uint32_t
_VISCA_send_packet(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet)
{
    if ((iface->address > 7) || (camera->address > 7) || (iface->broadcast > 1)) {
        return VISCA_FAILURE;
    }

    // build header:
    packet->bytes[0] = 0x80;
    packet->bytes[0] |= (iface->address << 4);
    if (iface->broadcast > 0) {
        packet->bytes[0] |= (iface->broadcast << 3);
        packet->bytes[0] &= 0xF8;
    } else {
        packet->bytes[0] |= camera->address;
    }

    // append footer
    _VISCA_append_byte(packet, VISCA_TERMINATOR);

    return _VISCA_write_packet_data(iface, camera, packet);
}


/* ========================================================================
 * FIX #3: Корректный парсинг пакета с терминатором
 * ======================================================================== */
uint32_t
_VISCA_get_packet(VISCAInterface_t *iface)
{
    // Читаем данные пока не найдём терминатор или не истечёт таймаут
    bool found_terminator = false;

    // Сначала проверяем уже накопленный буфер
    for (int i = 0; i < viscaBuff().size(); i++) {
        if ((uint8_t)viscaBuff()[i] == VISCA_TERMINATOR) {
            found_terminator = true;
            break;
        }
    }

    // Если терминатор не найден — читаем новые данные
    while (!found_terminator) {
        if (!viscaPort().waitForReadyRead(1000)) {
            // Таймаут: если в буфере есть мусор без терминатора — чистим
            if (viscaBuff().size() > 0) {
                qWarning() << "VISCA read timeout, discarding" << viscaBuff().size() << "bytes";
                viscaBuff().clear();
            }
            return VISCA_TIMEOUT;
        }

        QByteArray arr = viscaPort().readAll();
        viscaBuff().append(arr);

        // Проверяем есть ли терминатор в новых данных
        for (int i = 0; i < arr.size(); i++) {
            if ((uint8_t)arr[i] == VISCA_TERMINATOR) {
                found_terminator = true;
                break;
            }
        }

        // Защита от переполнения буфера
        if (viscaBuff().size() >= 256) {
            qWarning() << "VISCA buffer overflow, clearing";
            viscaBuff().clear();
            return VISCA_FAILURE;
        }
    }

    // Находим позицию терминатора и извлекаем пакет
    int terminator_pos = -1;
    for (int i = 0; i < viscaBuff().size(); i++) {
        if ((uint8_t)viscaBuff()[i] == VISCA_TERMINATOR) {
            terminator_pos = i;
            break;
        }
    }

    // Копируем пакет в ibuf
    int packet_len = terminator_pos + 1;
    memcpy(iface->ibuf, viscaBuff().data(), packet_len);
    iface->bytes = packet_len;

    // Удаляем обработанные байты из буфера (включая терминатор)
    viscaBuff().remove(0, packet_len);

    return VISCA_SUCCESS;
}


/***********************************/
/*       SYSTEM  FUNCTIONS         */
/***********************************/

/* ========================================================================
 * FIX #2: Использование параметра baudrate вместо жёстко зашитого 115200
 * ======================================================================== */
uint32_t
VISCA_open_serial(VISCAInterface_t *iface, const char *device_name, uint32_t baudrate)
{
    viscaPort().setPortName(device_name);

    // FIX: проверяем что baudrate — реальное число (9600..115200), а не termios константа
    if (baudrate < 100 || baudrate > 4000000) {
        qWarning() << "VISCA: invalid baudrate value" << baudrate << ", using 115200";
        baudrate = 115200;
    }

    if (!viscaPort().setBaudRate((int)baudrate)) {
        qWarning() << "VISCA: cannot set baudrate" << baudrate << ":" << viscaPort().errorString();
        return VISCA_FAILURE;
    }

    viscaPort().setParity(QSerialPort::NoParity);
    viscaPort().setDataBits(QSerialPort::Data8);
    viscaPort().setStopBits(QSerialPort::OneStop);
    viscaPort().setFlowControl(QSerialPort::NoFlowControl);

    if (!viscaPort().open(QIODevice::ReadWrite)) {
        qWarning() << "VISCA: cannot open port" << device_name << ":" << viscaPort().errorString();
        return VISCA_FAILURE;
    }

    viscaBuff().clear();
    viscaPort().clear();

    iface->address = 0;
    return VISCA_SUCCESS;
}

uint32_t
VISCA_close_serial(VISCAInterface_t *iface)
{
    if (viscaPort().isOpen()) {
        viscaPort().close();
    }
    // FIX #4: Очищаем буфер при закрытии
    viscaBuff().clear();
    return VISCA_SUCCESS;
}


uint32_t
VISCA_unread_bytes(VISCAInterface_t *iface, unsigned char *buffer, uint32_t *buffer_size)
{
    if (!viscaPort().isOpen()) {
        *buffer_size = 0;
        return VISCA_FAILURE;
    }

    qint64 available = viscaPort().bytesAvailable();
    if (available > 0) {
        uint32_t to_read = (uint32_t)std::min((qint64)*buffer_size, available);
        qint64 read_bytes = viscaPort().read((char*)buffer, to_read);
        *buffer_size = (read_bytes > 0) ? (uint32_t)read_bytes : 0;
        return VISCA_FAILURE;
    }

    *buffer_size = 0;
    return VISCA_SUCCESS;
}


uint32_t
VISCA_usleep(uint32_t useconds)
{
    return (uint32_t)usleep(useconds);
}

} // extern "C"
