// CMD_Parser: корректные/битые UDP/TCP-пакеты фиксированного размера 516 байт.
// Проверяем публичный слот proc_checkCmd() и то, что битый пакет не валит поток:
// после серии мусорных пакетов корректный пакет по-прежнему разбирается.
#include "test_harness.hpp"

#include "cmd_parser.h"
#include "telemetry.h"
#include "vdb_registers.h"

#include <QByteArray>
#include <QObject>
#include <cstring>
#include <iostream>

namespace {

using Pack = Telemetry::udp_command_pack;

constexpr int CMD_PACKET_SIZE = 516; // Network::CMD_PACKET_SIZE (приватный) == sizeof(Pack)

Pack makePacket(quint16 dst, quint16 code)
{
    Pack p{};
    p.pkt_preambule = 0;
    p.service_pkt_flag = 0x0100;       // service (не видео) пакет
    p.service_msg.CMD = 0;             // VDB write
    p.service_msg.STATUS = 0;
    p.service_msg.SRC = 0x0000;
    p.service_msg.DST = dst;
    p.service_msg.WORD_COUNT = 3;
    p.service_msg.CODE = code;
    return p;
}

QByteArray asBytes(const Pack &p)
{
    return QByteArray(reinterpret_cast<const char *>(&p), static_cast<qsizetype>(sizeof(p)));
}

} // namespace

void test_cmd_parser()
{
    ICHECK_EQ(static_cast<int>(sizeof(Pack)), CMD_PACKET_SIZE);

    // ── 1. Корректный CH_ENABLE ( код 0x00, DST 0x0103 ) ──
    {
        CMD_Parser parser;
        QObject sink;
        quint32 gotCh = 0;
        quint8 gotEn = 0;
        int calls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_Switch_Channel, &sink,
                         [&](quint32 ch, quint8 en) { gotCh = ch; gotEn = en; ++calls; },
                         Qt::DirectConnection);

        Pack p = makePacket(0x0103, 0x00);
        p.service_msg.PAYLOAD[0] = 2;
        p.service_msg.PAYLOAD[1] = 1;
        ICHECK_EQ(parser.proc_checkCmd(asBytes(p)), 0);
        ICHECK_EQ(calls, 1);
        ICHECK_EQ(gotCh, 2u);
        ICHECK_EQ(gotEn, quint8(1));
    }

    // ── 2. SET_SPEED_DEG (0xA7): float-скорости из payload ──
    {
        CMD_Parser parser;
        QObject sink;
        float z = 0.0f, x = 0.0f;
        int calls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_setControlSpeed, &sink,
                         [&](float a, float b) { z = a; x = b; ++calls; },
                         Qt::DirectConnection);

        struct Speed { float z; float x; } __attribute__((packed));
        Speed speed{10.5f, -2.25f};
        Pack p = makePacket(0x0103, 0xA7);
        std::memcpy(p.service_msg.PAYLOAD, &speed, sizeof(speed));
        ICHECK_EQ(parser.proc_checkCmd(asBytes(p)), 0);
        ICHECK_EQ(calls, 1);
        ICHECK_NEAR(z, 10.5f, 0.0001f);
        ICHECK_NEAR(x, -2.25f, 0.0001f);
    }

    // ── 3. TRACKING_EN_4 (0x33): канал и рамка цели ──
    {
        CMD_Parser parser;
        QObject sink;
        quint8 ch = 0;
        uint cx = 0, cy = 0, w = 0, h = 0;
        int chCalls = 0, targetCalls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_TrackerChannelChanged, &sink,
                         [&](quint8 v) { ch = v; ++chCalls; }, Qt::DirectConnection);
        QObject::connect(&parser, &CMD_Parser::sig_TrackingSetTargetObject, &sink,
                         [&](uint a, uint b, uint c, uint d) {
                             cx = a; cy = b; w = c; h = d; ++targetCalls;
                         }, Qt::DirectConnection);

        struct Track { quint8 ch_id, chs_id, simple; quint16 x, y, width, height; }
            __attribute__((packed));
        Track t{3, 1, 0, 100, 200, 30, 40};
        Pack p = makePacket(0x0103, 0x33);
        std::memcpy(p.service_msg.PAYLOAD, &t, sizeof(t));
        ICHECK_EQ(parser.proc_checkCmd(asBytes(p)), 0);
        ICHECK_EQ(chCalls, 1);
        ICHECK_EQ(ch, quint8(3));
        ICHECK_EQ(targetCalls, 1);
        ICHECK_EQ(cx, 100u);
        ICHECK_EQ(cy, 200u);
        ICHECK_EQ(w, 30u);
        ICHECK_EQ(h, 40u);
    }

    // ── 4. Специальные адреса: TURN_OFF_MOTORS и Говин (MINI640) ──
    {
        CMD_Parser parser;
        QObject sink;
        int motorsCalls = 0, coolerCalls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_turnOffMotors, &sink,
                         [&]() { ++motorsCalls; }, Qt::DirectConnection);
        QObject::connect(&parser, &CMD_Parser::sig_MINI640_CMD, &sink,
                         [&](MINI640_CMD_enum cmd, quint32, float) {
                             if (cmd == MINI640_COOLER_ON) ++coolerCalls;
                         }, Qt::DirectConnection);

        const quint16 motorsDst = (vdb_registers::en_vdb_GSP << 8) |
                                  vdb_registers::en_vdb_gsp_motor;
        Pack motors = makePacket(motorsDst, 0);
        ICHECK_EQ(parser.proc_checkCmd(asBytes(motors)), 0);
        ICHECK_EQ(motorsCalls, 1);

        Pack coolerOn = makePacket(0x090C, 1);
        ICHECK_EQ(parser.proc_checkCmd(asBytes(coolerOn)), 1);
        ICHECK_EQ(coolerCalls, 1);

        // Запрет термостабилизации: команду ON не шлём, поток не падает.
        parser.setThermoEnabled(false);
        ICHECK_EQ(parser.proc_checkCmd(asBytes(coolerOn)), 1);
        ICHECK_EQ(coolerCalls, 1);
    }

    // ── 5. Битые пакеты: размер, преамбула/флаг, адрес, код ──
    {
        CMD_Parser parser;
        QObject sink;
        int signalCount = 0;
        QObject::connect(&parser, &CMD_Parser::sig_Switch_Channel, &sink,
                         [&](quint32, quint8) { ++signalCount; }, Qt::DirectConnection);
        QObject::connect(&parser, &CMD_Parser::sig_turnOffMotors, &sink,
                         [&]() { ++signalCount; }, Qt::DirectConnection);

        ICHECK_EQ(parser.proc_checkCmd(QByteArray(100, char(0))), -1); // не 516 байт
        ICHECK_EQ(parser.proc_checkCmd(QByteArray()), -1);
        ICHECK_EQ(parser.proc_checkCmd(QByteArray(CMD_PACKET_SIZE + 10, char(0))), -1);

        Pack badPreamble = makePacket(0x0103, 0x00);
        badPreamble.pkt_preambule = 0x1234;
        ICHECK_EQ(parser.proc_checkCmd(asBytes(badPreamble)), -2);

        Pack badFlag = makePacket(0x0103, 0x00);
        badFlag.service_pkt_flag = 0x0200; // видео-пакет, не команда
        ICHECK_EQ(parser.proc_checkCmd(asBytes(badFlag)), -2);

        Pack badDst = makePacket(0x7777, 0x00);
        ICHECK_EQ(parser.proc_checkCmd(asBytes(badDst)), -3);

        Pack badCode = makePacket(0x0103, 0xDEAD);
        ICHECK_EQ(parser.proc_checkCmd(asBytes(badCode)), -10);
        ICHECK_EQ(signalCount, 0);
    }

    // ── 6. Fuzz: мусор не роняет парсер, следующий валидный пакет разбирается ──
    {
        CMD_Parser parser;
        QObject sink;
        int goodCalls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_Switch_Channel, &sink,
                         [&](quint32, quint8) { ++goodCalls; }, Qt::DirectConnection);

        quint32 state = 0x12345678u;
        auto next = [&state]() {
            state = state * 1664525u + 1013904223u;
            return static_cast<uint8_t>(state >> 24);
        };
        for (int i = 0; i < 200; ++i) {
            QByteArray junk(static_cast<qsizetype>(i % (CMD_PACKET_SIZE + 32)), char(0));
            for (char &c : junk) c = static_cast<char>(next());
            if (junk.size() >= CMD_PACKET_SIZE) {
                // Гарантированно невалидная преамбула — проверяем отказ без UB.
                auto *pack = reinterpret_cast<Pack *>(junk.data());
                pack->pkt_preambule = 0xFFFF;
                pack->service_pkt_flag = 0xFFFF;
            }
            ICHECK(parser.proc_checkCmd(junk) != 0);
        }
        ICHECK_EQ(goodCalls, 0);

        Pack good = makePacket(0x0103, 0x00);
        good.service_msg.PAYLOAD[0] = 7;
        good.service_msg.PAYLOAD[1] = 1;
        ICHECK_EQ(parser.proc_checkCmd(asBytes(good)), 0);
        ICHECK_EQ(goodCalls, 1);
    }

    // ── 7. TCP-фрагментация: сборка по CMD_PACKET_SIZE (модель Network::onTcpReadyRead) ──
    {
        CMD_Parser parser;
        QObject sink;
        quint32 gotCh = 0;
        int calls = 0;
        QObject::connect(&parser, &CMD_Parser::sig_Switch_Channel, &sink,
                         [&](quint32 ch, quint8) { gotCh = ch; ++calls; },
                         Qt::DirectConnection);

        Pack p = makePacket(0x0103, 0x00);
        p.service_msg.PAYLOAD[0] = 5;
        p.service_msg.PAYLOAD[1] = 1;
        const QByteArray wire = asBytes(p);
        QByteArray buf;
        const int chunks[] = {7, 100, 1, 300, CMD_PACKET_SIZE - 408};
        int offset = 0;
        for (int n : chunks) {
            buf.append(wire.constData() + offset, n);
            offset += n;
            // Network извлекает пакет, когда накоплено ровно CMD_PACKET_SIZE байт.
            if (buf.size() >= CMD_PACKET_SIZE) {
                const QByteArray packet = buf.left(CMD_PACKET_SIZE);
                buf.remove(0, CMD_PACKET_SIZE);
                ICHECK_EQ(packet.size(), CMD_PACKET_SIZE);
                ICHECK_EQ(parser.proc_checkCmd(packet), 0);
            }
        }
        ICHECK_EQ(offset, CMD_PACKET_SIZE);
        ICHECK_EQ(calls, 1);
        ICHECK_EQ(gotCh, 5u);
    }
}
