// Telemetry: длины/преамбулы service/video пакетов и режимы Telemetry.Angle_Mode.
#include "test_harness.hpp"

#include "telemetry.h"

#include <QByteArray>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>

namespace {

Telemetry::udp_service_pack serviceDataAsPack(const QByteArray &ba)
{
    Telemetry::udp_service_pack p{};
    if (static_cast<qsizetype>(sizeof(p)) <= ba.size())
        std::memcpy(&p, ba.constData(), sizeof(p));
    return p;
}

Telemetry::udp_video_pack videoDataAsPack(const QByteArray &ba)
{
    Telemetry::udp_video_pack p{};
    if (static_cast<qsizetype>(sizeof(p)) <= ba.size())
        std::memcpy(&p, ba.constData(), sizeof(p));
    return p;
}

Telemetry::udp_video_service_pack videoServiceAsPack(const QByteArray &ba)
{
    Telemetry::udp_video_service_pack p{};
    if (static_cast<qsizetype>(sizeof(p)) <= ba.size())
        std::memcpy(&p, ba.constData(), sizeof(p));
    return p;
}

} // namespace

void test_telemetry()
{
    Telemetry t;

    // ── 1. setServiceData(): размер, преамбула, служебные поля ──
    {
        const QByteArray ba = t.setServiceData();
        ICHECK_EQ(ba.size(), static_cast<qsizetype>(sizeof(Telemetry::udp_service_pack)));
        ICHECK(ba.size() > 0);
        const auto p = serviceDataAsPack(ba);
        ICHECK_EQ(p.pkt_preambule, quint16(0));
        ICHECK_EQ(p.service_pkt_flag, quint16(0x0100));
        ICHECK_EQ(p.service_msg.CMD, quint8(0));
        ICHECK_EQ(p.service_msg.STATUS, quint8(0));
        ICHECK_EQ(p.service_msg.SRC, quint16(0x0103));
        ICHECK_EQ(p.service_msg.DST, quint16(0));
        ICHECK_EQ(p.service_msg.WORD_COUNT, quint16(126));
        // Упакованная структура: telematic_status должна быть ровно 512 байт.
        ICHECK_EQ(sizeof(Telemetry::telematic_status), size_t(512));
    }

    // ── 2. Углы: unsigned [0;360) и signed [-180;180) ──
    {
        t.setAngleModeUnsigned(true); // поведение по умолчанию
        t.procGspMotorAngle(179.0f, -179.0f);
        auto p = serviceDataAsPack(t.setServiceData());
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Z, 179.0f, 0.01f);
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Y, 181.0f, 0.01f);

        t.procGspMotorAngle(279.0f, 279.0f);
        p = serviceDataAsPack(t.setServiceData());
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Z, 279.0f, 0.01f);
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Y, 279.0f, 0.01f);

        t.setAngleModeUnsigned(false); //signed: 279° → -81°
        t.procGspMotorAngle(279.0f, -179.0f);
        p = serviceDataAsPack(t.setServiceData());
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Z, -81.0f, 0.01f);
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Y, -179.0f, 0.01f);

        t.procGspMotorAngle(181.0f, 179.0f);
        p = serviceDataAsPack(t.setServiceData());
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Z, -179.0f, 0.01f);
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Y, 179.0f, 0.01f);

        // Нефинитные углы игнорируются: предыдущее значение остаётся в пакете.
        t.procGspMotorAngle(std::numeric_limits<float>::quiet_NaN(), 10.0f);
        p = serviceDataAsPack(t.setServiceData());
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Z, -179.0f, 0.01f);
        ICHECK_NEAR(p.service_msg.PAYLOAD.ANGLE_Y, 179.0f, 0.01f);
    }

    // ── 3. setData(): видеофрагмент 5120 байт ──
    {
        QByteArray subframe(static_cast<qsizetype>(udp_payload_len), char('A'));
        const QByteArray ba = t.setData(42, subframe.data());
        ICHECK_EQ(ba.size(), static_cast<qsizetype>(sizeof(Telemetry::udp_video_pack)));
        const auto p = videoDataAsPack(ba);
        ICHECK_EQ(p.pkt_preambule, quint16(0));
        ICHECK_EQ(p.video_pkt_flag, quint16(0x0300));
        ICHECK_EQ(p.video_pkt_id, quint16(42));
        ICHECK_EQ(p.video_pkt_data[0], quint8('A'));
        ICHECK_EQ(p.video_pkt_data[udp_payload_len - 1], quint8('A'));
    }

    // ── 4. setVideoServiceData(): преамбула и геометрия кадра ──
    {
        const QByteArray ba = t.setVideoServiceData(7, 1920, 1080, 3);
        ICHECK_EQ(ba.size(), static_cast<qsizetype>(sizeof(Telemetry::udp_video_service_pack)));
        const auto p = videoServiceAsPack(ba);
        ICHECK_EQ(p.pkt_preambule, quint16(0));
        ICHECK_EQ(p.service_video_pkt_flag, quint16(0x0200));
        ICHECK_EQ(p.video_frame_num, quint16(7));
        ICHECK_EQ(p.video_width, quint16(1920));
        ICHECK_EQ(p.video_height, quint16(1080));
        ICHECK_EQ(p.video_frame_type, quint16(3));
    }

    // ── 5. IR FOV (таблица зумы J200) ──
    {
        float w = 0.0f, h = 0.0f;
        Telemetry::calcIrFov(0, w, h);
        ICHECK_NEAR(w, 26.99f, 0.01f);
        ICHECK_NEAR(h, 21.73f, 0.01f);
        Telemetry::calcIrFov(32000, w, h);
        ICHECK_NEAR(w, 2.75f, 0.01f);
        ICHECK_NEAR(h, 2.20f, 0.01f);
    }
}
