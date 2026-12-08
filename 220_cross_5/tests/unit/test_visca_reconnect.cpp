// Детерминированный тест сессии VISCA на РЕАЛЬНЫХ TVCamera / Camera_EV9500M_Worker.
// Плата не нужна: транспорт VISCA подменён stub'ом, который отвечает как
// FCB-EV9500M (Address Inquiry, Interface Clear, Camera Info, FocusModeInq).
//
// Воспроизводит пользовательский сценарий: connect → exit/disconnect → connect.
// До исправления второй connect давал "Invalid address" и 10 попыток, потому что
// shutdown оставлял VISCA-состояние (broadcast/bytes/ibuf/last_error) от
// предыдущей сессии и посылал sig_connected(false) как "ошибку подключения".
#include "camera_ev9500m.h"
#include "camera_ev9500m_worker.h"

#include <QCoreApplication>
#include <QObject>

#include <cstdio>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <vector>

namespace {

int g_pass = 0;
int g_fail = 0;

#define CHECK(cond, msg) do {                                                  \
        if (cond) { ++g_pass; }                                                \
        else { ++g_fail; std::fprintf(stderr, "  FAIL: %s (line %d)\n",        \
                                     (msg), __LINE__); }                       \
    } while (0)

// ─── Stub последовательного порта ───────────────────────────────────────────
bool g_portOpen = false;
int g_openCount = 0;
int g_closeCount = 0;
int g_addrQueries = 0;
std::deque<std::vector<uint8_t>> g_rx;
std::vector<uint8_t> g_lastPacket;

void pushReply(std::initializer_list<uint8_t> bytes)
{
    g_rx.emplace_back(bytes);
}

void resetTransport()
{
    g_portOpen = false;
    g_openCount = 0;
    g_closeCount = 0;
    g_addrQueries = 0;
    g_rx.clear();
    g_lastPacket.clear();
}

} // namespace

extern "C" {

void _VISCA_append_byte(VISCAPacket_t *packet, unsigned char byte);

uint32_t _VISCA_write_packet_data(VISCAInterface_t *, VISCACamera_t *,
                                  VISCAPacket_t *packet)
{
    g_lastPacket.assign(packet->bytes, packet->bytes + packet->length);

    const std::vector<uint8_t> &p = g_lastPacket;
    if (p.size() >= 3 && p[1] == 0x30 && p[2] == 0x01) {
        // CAM_Address inquiry (broadcast 88 30 01 FF): один камера, id+1 = 2.
        ++g_addrQueries;
        pushReply({0x88, 0x30, 0x02, 0xFF});
    } else if (p.size() >= 4 && p[1] == 0x01 && p[2] == 0x00 && p[3] == 0x01) {
        // Interface Clear: ACK, затем Completion (_VISCA_get_reply пропускает ACK).
        pushReply({0x90, 0x41, 0xFF});
        pushReply({0x90, 0x51, 0xFF});
    } else if (p.size() >= 4 && p[1] == 0x09 && p[2] == 0x00 && p[3] == 0x02) {
        // CAM_InfoInq: vendor = VISCA_VENDOR_SONY (0x0020), 10 байт.
        pushReply({0x90, 0x50, 0x00, 0x20, 0x00, 0x01, 0x00, 0x00, 0x01, 0xFF});
    } else if (p.size() >= 4 && p[1] == 0x09 && p[2] == 0x04 && p[3] == 0x38) {
        // CAM_FocusModeInq: Manual (0x03).
        pushReply({0x90, 0x50, 0x03, 0xFF});
    } else {
        pushReply({0x90, 0x51, 0xFF});
    }
    return VISCA_SUCCESS;
}

uint32_t _VISCA_send_packet(VISCAInterface_t *iface, VISCACamera_t *camera,
                            VISCAPacket_t *packet)
{
    // Минимальная копия заголовка из libvisca_posix.cpp (broadcast → 0x88).
    packet->bytes[0] = 0x80 | ((iface->address & 0x0F) << 4);
    if (iface->broadcast) {
        packet->bytes[0] |= (iface->broadcast << 3);
        packet->bytes[0] &= 0xF8;
    } else {
        packet->bytes[0] |= (camera->address & 0x0F);
    }
    _VISCA_append_byte(packet, VISCA_TERMINATOR);
    return _VISCA_write_packet_data(iface, camera, packet);
}

uint32_t _VISCA_get_packet(VISCAInterface_t *iface)
{
    if (g_rx.empty()) return VISCA_TIMEOUT;
    const std::vector<uint8_t> reply = g_rx.front();
    g_rx.pop_front();
    std::memcpy(iface->ibuf, reply.data(), reply.size());
    iface->bytes = static_cast<uint32_t>(reply.size());
    return VISCA_SUCCESS;
}

uint32_t VISCA_open_serial(VISCAInterface_t *iface, const char *, uint32_t)
{
    // Как и реальный QSerialPort: повторный open без close — ошибка.
    if (g_portOpen) return VISCA_FAILURE;
    g_portOpen = true;
    ++g_openCount;
    g_rx.clear();               // viscaBuff().clear() + port.clear() в реальном драйвере
    iface->address = 0;
    return VISCA_SUCCESS;
}

uint32_t VISCA_close_serial(VISCAInterface_t *)
{
    g_portOpen = false;
    ++g_closeCount;
    g_rx.clear();
    return VISCA_SUCCESS;
}

uint32_t VISCA_unread_bytes(VISCAInterface_t *, unsigned char *, uint32_t *size)
{
    *size = 0;
    return VISCA_SUCCESS;
}

uint32_t VISCA_usleep(uint32_t) { return 0; }

} // extern "C"

namespace {

// Доступ к защищённым полям реального TVCamera для проверки адресации.
class ProbeTVCamera : public TVCamera
{
public:
    VISCAInterface_t &ifaceState() { return interface; }
    VISCACamera_t &cameraState() { return camera; }

    void poisonLastSession()
    {
        interface.broadcast = 2;   // «мусорный» broadcast от прерванной сессии
        interface.bytes = 3;       // одиночный ACK без терминатор-пакета
        interface.last_error = 0x41;
        camera.address = 7;
        bIsBusy = true;
    }
};

void test_tvcamera_connect_exit_connect()
{
    resetTransport();
    ProbeTVCamera cam;

    CHECK(cam.connect("/dev/ttyS9", 115200) == VISCA_SUCCESS,
          "первый connect после загрузки");
    CHECK(cam.isConnected(), "камера отмечена подключённой");
    CHECK(g_addrQueries == 1, "ровно один Address Inquiry при первом connect");
    CHECK(cam.ifaceState().broadcast == 0, "broadcast восстановлен в 0");
    CHECK(cam.cameraState().address == 1, "адрес камеры = 1");

    cam.disconnect();
    CHECK(!cam.isConnected(), "disconnect сбросил isConnected");
    CHECK(!g_portOpen, "UART реально закрыт на выходе");
    CHECK(cam.ifaceState().bytes == 0, "буфер ответа сброшен на выходе");
    CHECK(cam.ifaceState().broadcast == 0, "broadcast сброшен на выходе");
    CHECK(cam.cameraState().address == 1, "адрес НЕ испорчен на выходе");

    // Запоздавший ACK от предыдущей сессии не должен попасть в новый Address Inquiry.
    pushReply({0x90, 0x41, 0xFF});

    CHECK(cam.connect("/dev/ttyS9", 115200) == VISCA_SUCCESS,
          "повторный connect после выхода (без Invalid address)");
    CHECK(g_addrQueries == 2, "Address Inquiry повторен один раз, без 10 попыток");
    CHECK(g_openCount == 2, "порт открыт ровно дважды");
    CHECK(cam.ifaceState().broadcast == 0, "broadcast валиден после reconnect");
    CHECK(cam.ifaceState().last_error == 0, "last_error не унаследован");
    CHECK(cam.cameraState().address == 1, "адрес валиден после reconnect");
    CHECK(!cam.isBusy(), "busy не унаследован от прежней сессии");

    cam.disconnect();
    CHECK(!g_portOpen, "UART закрыт после второго disconnect");
}

void test_tvcamera_poisoned_state_is_cleared()
{
    resetTransport();
    ProbeTVCamera cam;
    cam.poisonLastSession();

    CHECK(cam.connect("/dev/ttyS9", 115200) == VISCA_SUCCESS,
          "connect с замусоренным состоянием предыдущей сессии");
    CHECK(cam.ifaceState().broadcast == 0, "broadcast очищен перед open");
    CHECK(cam.ifaceState().last_error == 0, "last_error очищен перед open");
    CHECK(cam.cameraState().address == 1, "адрес камеры приведён к 1");
    CHECK(!cam.isBusy(), "busy сброшен перед open");

    cam.disconnect();
    CHECK(cam.ifaceState().bytes == 0 && cam.ifaceState().broadcast == 0,
          "состояние очищено после shutdown");
}

void test_worker_normal_disconnect_is_not_connect_failure()
{
    resetTransport();
    Camera_EV9500M_Worker worker;

    int okConnect = 0, failedConnect = 0, normalDisconnect = 0;
    QObject::connect(&worker, &Camera_EV9500M_Worker::sig_connected,
                     [&](bool ok) { ok ? ++okConnect : ++failedConnect; });
    QObject::connect(&worker, &Camera_EV9500M_Worker::sig_disconnected,
                     [&]() { ++normalDisconnect; });

    worker.proc_VISCA_CONNECT(QStringLiteral("/dev/ttyS9"), 115200);
    CHECK(failedConnect == 0 && okConnect == 1, "connect: один успешный результат");
    CHECK(g_addrQueries == 1, "connect: без retry-цикла из 10 попыток");

    // Штатный выход из приложения.
    worker.proc_VISCA_DISCONNECT();
    CHECK(normalDisconnect == 1, "штатный disconnect уведомил sig_disconnected");
    CHECK(failedConnect == 0,
          "штатный disconnect НЕ выглядит как отказ подключения (ложный recovery)");
    CHECK(!g_portOpen, "disconnect закрыл UART до уведомления");

    // Новый connect после выхода.
    worker.proc_VISCA_CONNECT(QStringLiteral("/dev/ttyS9"), 115200);
    CHECK(g_addrQueries == 2, "reconnect: один Address Inquiry, без Invalid address");
    CHECK(g_openCount == 2, "reconnect: порт открыт повторно");
    CHECK(failedConnect == 0, "reconnect: ни одной ложной неудачи");
    CHECK(okConnect == 2, "reconnect: успех зафиксирован");

    worker.proc_VISCA_DISCONNECT();
    CHECK(normalDisconnect == 2 && !g_portOpen, "второй выход также корректен");
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    test_tvcamera_connect_exit_connect();
    test_tvcamera_poisoned_state_is_cleared();
    test_worker_normal_disconnect_is_not_connect_failure();

    std::printf("VISCA reconnect: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
