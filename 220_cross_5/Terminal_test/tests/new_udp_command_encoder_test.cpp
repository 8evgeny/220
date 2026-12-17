#include "device_parts/cmd/cmd.h"
#include "device_parts/cmd/new_udp_command_encoder.h"

#include <iostream>

namespace {

quint16 readLe16(const QByteArray &data, qsizetype offset)
{
    return static_cast<quint8>(data[offset])
         | (static_cast<quint16>(static_cast<quint8>(data[offset + 1])) << 8);
}

quint32 readLe32(const QByteArray &data, qsizetype offset)
{
    return static_cast<quint32>(readLe16(data, offset))
         | (static_cast<quint32>(readLe16(data, offset + 2)) << 16);
}

bool expect(bool condition, const char *message)
{
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}

} // namespace

int main()
{
    Cmd speed(SET_SPEED_F, 0x1234);
    speed.append_data(90.0f);
    speed.append_data(-45.0f);

    QByteArray datagram;
    QString error;
    if (!expect(NewUdpCommandEncoder::encode(speed, datagram, error),
                "speed command should encode"))
        return 1;
    if (!expect(datagram.size() == 22, "speed datagram should be 12 + 10 bytes"))
        return 1;
    if (!expect(readLe16(datagram, 0) == 7, "speed descriptor should be 7"))
        return 1;
    if (!expect(readLe16(datagram, 2) == 0, "first message number should be zero"))
        return 1;
    if (!expect(readLe16(datagram, 12) == 2, "speed coordinate system should be local"))
        return 1;
    if (!expect(readLe32(datagram, 14) == 0x40000000, "90 degrees should encode as angle32"))
        return 1;
    if (!expect(readLe32(datagram, 18) == 0xE0000000, "-45 degrees should encode as angle32"))
        return 1;

    Cmd platformSpeed(SET_SPEED, 0x1234);
    platformSpeed.append_data(uint8_t(0xF4));
    platformSpeed.append_data(uint8_t(0xE2));
    platformSpeed.append_data(uint8_t(0x00));
    platformSpeed.append_data(uint8_t(0x0C));
    platformSpeed.append_data(uint8_t(0x1D));
    platformSpeed.append_data(uint8_t(0xFF));
    if (!expect(NewUdpCommandEncoder::encode(platformSpeed, datagram, error),
                "Set Platform Speed command should encode"))
        return 1;
    if (!expect(datagram.size() == 22 && readLe16(datagram, 0) == 7,
                "Set Platform Speed should use descriptor 7"))
        return 1;
    if (!expect(readLe32(datagram, 14) == 0xFF49F49F,
                "legacy second speed field should become protocol Z"))
        return 1;
    if (!expect(readLe32(datagram, 18) == 0x00B60B61,
                "legacy first speed field should become protocol X"))
        return 1;

    Cmd stabilization(STAB_EN, 0x1234);
    stabilization.append_data(uint8_t(1));
    if (!expect(NewUdpCommandEncoder::encode(stabilization, datagram, error),
                "stabilization command should encode"))
        return 1;
    if (!expect(datagram.size() == 12 && readLe16(datagram, 0) == 40,
                "stabilization-on should be descriptor 40 with no payload"))
        return 1;

    Cmd zoom(MAN_ZOOM_POSITION);
    zoom.append_data(uint8_t(0));
    zoom.append_data(uint16_t(0x8000));
    if (!expect(NewUdpCommandEncoder::encode(zoom, datagram, error),
                "TV zoom position should encode"))
        return 1;
    if (!expect(datagram.size() == 14 && readLe16(datagram, 0) == 10,
                "TV zoom should use descriptor 10"))
        return 1;
    if (!expect(static_cast<quint8>(datagram[12]) == 2
                && static_cast<quint8>(datagram[13]) == 4,
                "middle TV field of view should leave TPV unchanged"))
        return 1;

    Cmd zoomWide(MAN_ZOOM_POSITION);
    zoomWide.append_data(uint8_t(0x80));
    zoomWide.append_data(uint16_t(0));
    if (!expect(NewUdpCommandEncoder::encode(zoomWide, datagram, error)
                && static_cast<quint8>(datagram[12]) == 3,
                "minimum zoom position should select the closest field of view"))
        return 1;

    Cmd zoomWideBoundary(MAN_ZOOM_POSITION);
    zoomWideBoundary.append_data(uint8_t(0));
    zoomWideBoundary.append_data(uint16_t(16384));
    if (!expect(NewUdpCommandEncoder::encode(zoomWideBoundary, datagram, error)
                && static_cast<quint8>(datagram[12]) == 3,
                "first field-of-view boundary should select the closest field"))
        return 1;

    Cmd zoomMiddleBoundary(MAN_ZOOM_POSITION);
    zoomMiddleBoundary.append_data(uint8_t(0));
    zoomMiddleBoundary.append_data(uint16_t(16385));
    if (!expect(NewUdpCommandEncoder::encode(zoomMiddleBoundary, datagram, error)
                && static_cast<quint8>(datagram[12]) == 2,
                "position above first boundary should select middle"))
        return 1;

    Cmd zoomTele(MAN_ZOOM_POSITION);
    zoomTele.append_data(uint8_t(0));
    zoomTele.append_data(uint16_t(0xFFFF));
    if (!expect(NewUdpCommandEncoder::encode(zoomTele, datagram, error)
                && static_cast<quint8>(datagram[12]) == 1,
                "maximum zoom position should select the farthest field of view"))
        return 1;

    Cmd zoomTeleBoundary(MAN_ZOOM_POSITION);
    zoomTeleBoundary.append_data(uint8_t(0));
    zoomTeleBoundary.append_data(uint16_t(49152));
    if (!expect(NewUdpCommandEncoder::encode(zoomTeleBoundary, datagram, error)
                && static_cast<quint8>(datagram[12]) == 1,
                "position at second boundary should select the farthest field"))
        return 1;

    Cmd resetZoom(MAN_ZOOM_POSITION);
    resetZoom.append_data(uint8_t(0));
    resetZoom.append_data(uint16_t(0));
    if (!expect(NewUdpCommandEncoder::encode(resetZoom, datagram, error)
                && static_cast<quint8>(datagram[12]) == 3,
                "minimum zoom position should reset the current field of view"))
        return 1;

    Cmd zoomIn(MAN_ZOOM_IN);
    zoomIn.append_data(uint8_t(0));
    zoomIn.append_data(uint8_t(7));
    if (!expect(NewUdpCommandEncoder::encode(zoomIn, datagram, error)
                && readLe16(datagram, 0) == 10
                && static_cast<quint8>(datagram[12]) == 2
                && static_cast<quint8>(datagram[13]) == 4,
                "first zoom-in should select the middle TV field of view"))
        return 1;

    if (!expect(NewUdpCommandEncoder::encode(zoomIn, datagram, error)
                && static_cast<quint8>(datagram[12]) == 1,
                "second zoom-in should select the narrowest TV field of view"))
        return 1;

    if (!expect(NewUdpCommandEncoder::encode(zoomIn, datagram, error)
                && static_cast<quint8>(datagram[12]) == 1,
                "zoom-in should remain at the maximum field of view"))
        return 1;

    Cmd zoomOut(MAN_ZOOM_OUT);
    zoomOut.append_data(uint8_t(0));
    zoomOut.append_data(uint8_t(7));
    if (!expect(NewUdpCommandEncoder::encode(zoomOut, datagram, error)
                && readLe16(datagram, 0) == 10
                && static_cast<quint8>(datagram[12]) == 2
                && static_cast<quint8>(datagram[13]) == 4,
                "zoom-out should step from narrow to middle field of view"))
        return 1;

    Cmd zoomStop(MAN_ZOOM_STOP);
    zoomStop.append_data(uint8_t(0));
    if (!expect(NewUdpCommandEncoder::encode(zoomStop, datagram, error)
                && readLe16(datagram, 0) == 10
                && static_cast<quint8>(datagram[12]) == 4
                && static_cast<quint8>(datagram[13]) == 4,
                "zoom-stop should leave both fields of view unchanged"))
        return 1;

    if (!expect(NewUdpCommandEncoder::encode(zoomOut, datagram, error)
                && static_cast<quint8>(datagram[12]) == 3,
                "second zoom-out should select the widest field of view"))
        return 1;

    Cmd unsupportedZoom(MAN_ZOOM_POSITION);
    unsupportedZoom.append_data(uint8_t(3));
    unsupportedZoom.append_data(uint16_t(0));
    if (!expect(!NewUdpCommandEncoder::encode(unsupportedZoom, datagram, error),
                "non-TV zoom should be rejected"))
        return 1;

    Cmd unsupportedPosition(SET_POS);
    unsupportedPosition.append_data(uint8_t(en_gdp_zero));
    if (!expect(!NewUdpCommandEncoder::encode(unsupportedPosition, datagram, error),
                "unsupported position should be rejected"))
        return 1;
    return 0;
}
