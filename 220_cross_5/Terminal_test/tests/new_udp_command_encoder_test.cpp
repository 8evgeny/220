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

    Cmd unsupportedPosition(SET_POS);
    unsupportedPosition.append_data(uint8_t(en_gdp_zero));
    if (!expect(!NewUdpCommandEncoder::encode(unsupportedPosition, datagram, error),
                "unsupported position should be rejected"))
        return 1;
    return 0;
}
