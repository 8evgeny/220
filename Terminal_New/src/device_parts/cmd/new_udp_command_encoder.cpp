#include "new_udp_command_encoder.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "cmd.h"

namespace {

constexpr quint16 HEADER_SIZE = 12;
constexpr double ANGLE32_SCALE = 4294967296.0 / 360.0;
constexpr float LEGACY_SPEED_UNITS_PER_DEGREE_PER_SECOND = 58100.0f;
std::atomic<quint16> messageNumber{0};
std::atomic<quint8> currentTvFieldOfView{3};

quint16 readLe16(const std::vector<uint8_t> &data, size_t offset)
{
    return static_cast<quint16>(data[offset])
         | (static_cast<quint16>(data[offset + 1]) << 8);
}

qint32 readLe24Signed(const std::vector<uint8_t> &data, size_t offset)
{
    const quint32 value = static_cast<quint32>(data[offset])
                        | (static_cast<quint32>(data[offset + 1]) << 8)
                        | (static_cast<quint32>(data[offset + 2]) << 16);
    return value & 0x800000
        ? static_cast<qint32>(value) - 0x1000000
        : static_cast<qint32>(value);
}

void appendLe16(QByteArray &data, quint16 value)
{
    data.append(static_cast<char>(value & 0xFF));
    data.append(static_cast<char>((value >> 8) & 0xFF));
}

void appendLe32(QByteArray &data, quint32 value)
{
    appendLe16(data, static_cast<quint16>(value & 0xFFFF));
    appendLe16(data, static_cast<quint16>(value >> 16));
}

bool readFloatLe(const std::vector<uint8_t> &data, size_t offset, float &value)
{
    static_assert(sizeof(float) == sizeof(quint32));
    static_assert(std::numeric_limits<float>::is_iec559);

    const quint32 bits = static_cast<quint32>(data[offset])
                       | (static_cast<quint32>(data[offset + 1]) << 8)
                       | (static_cast<quint32>(data[offset + 2]) << 16)
                       | (static_cast<quint32>(data[offset + 3]) << 24);
    std::memcpy(&value, &bits, sizeof(value));
    return std::isfinite(value);
}

bool appendAngle32(QByteArray &payload, float degrees, QString &error)
{
    if (!std::isfinite(degrees) || degrees < -180.0f || degrees >= 180.0f) {
        error = QStringLiteral("angle must be finite and in the range [-180, 180) degrees");
        return false;
    }

    const auto fixedAngle = static_cast<qint32>(
        std::llround(static_cast<double>(degrees) * ANGLE32_SCALE));
    appendLe32(payload, static_cast<quint32>(fixedAngle));
    return true;
}

void makeDatagram(quint16 descriptor, const QByteArray &payload, QByteArray &datagram)
{
    datagram.clear();
    datagram.reserve(HEADER_SIZE + payload.size());
    appendLe16(datagram, descriptor);
    appendLe16(datagram, messageNumber.fetch_add(1, std::memory_order_relaxed));
    datagram.append(8, '\0');
    datagram.append(payload);
}

bool requireSize(const std::vector<uint8_t> &data, size_t expected, QString &error)
{
    if (data.size() == expected)
        return true;

    error = QStringLiteral("unexpected command payload size (%1, expected %2)")
                .arg(data.size())
                .arg(expected);
    return false;
}

bool appendAnglePairValues(float z, float x, QByteArray &payload, QString &error)
{
    appendLe16(payload, 2);
    return appendAngle32(payload, z, error)
        && appendAngle32(payload, x, error);
}

bool appendAnglePair(const std::vector<uint8_t> &data, QByteArray &payload,
                     QString &error)
{
    float z = 0.0f;
    float x = 0.0f;
    if (!readFloatLe(data, 0, z) || !readFloatLe(data, 4, x)) {
        error = QStringLiteral("angle command contains a non-finite value");
        return false;
    }

    return appendAnglePairValues(z, x, payload, error);
}

quint8 tvFieldOfViewForZoomPosition(quint16 position)
{
    if (position <= 16384)
        return 3;
    if (position <= 49151)
        return 2;
    return 1;
}

quint8 stepTvFieldOfView(bool zoomIn)
{
    quint8 current = currentTvFieldOfView.load(std::memory_order_relaxed);
    while (true) {
        const quint8 next = zoomIn
            ? static_cast<quint8>(current > 1 ? current - 1 : current)
            : static_cast<quint8>(current < 3 ? current + 1 : current);
        if (currentTvFieldOfView.compare_exchange_weak(
                current, next, std::memory_order_relaxed))
            return next;
    }
}

} // namespace

bool NewUdpCommandEncoder::encode(const Cmd &command, QByteArray &datagram, QString &error)
{
    const std::vector<uint8_t> data = command.data();
    QByteArray payload;
    quint16 descriptor = 0;
    error.clear();

    switch (command.cmd_cmd()) {
    case SET_SPEED:
        if (!requireSize(data, 6, error))
            return false;
        {
            // The legacy 516-byte parser reads these as Wy, Wz and emits them as x, z.
            const float x = static_cast<float>(readLe24Signed(data, 0))
                          / LEGACY_SPEED_UNITS_PER_DEGREE_PER_SECOND;
            const float z = static_cast<float>(readLe24Signed(data, 3))
                          / LEGACY_SPEED_UNITS_PER_DEGREE_PER_SECOND;
            if (!appendAnglePairValues(z, x, payload, error))
                return false;
        }
        descriptor = 7;
        break;
    case SET_SPEED_F:
        if (!requireSize(data, 8, error) || !appendAnglePair(data, payload, error))
            return false;
        descriptor = 7;
        break;
    case SET_ABS_ANGLE_F:
        if (!requireSize(data, 8, error) || !appendAnglePair(data, payload, error))
            return false;
        descriptor = 8;
        break;
    case SET_ABS_ANGLE:
        if (!requireSize(data, 4, error))
            return false;
        appendLe16(payload, 2);
        for (size_t offset : {size_t(0), size_t(2)}) {
            const quint16 rawAngle = readLe16(data, offset);
            const qint32 signedAngle = rawAngle < 0x8000
                ? static_cast<qint32>(rawAngle)
                : static_cast<qint32>(rawAngle) - 0x10000;
            appendLe32(payload, static_cast<quint32>(signedAngle * 65536));
        }
        descriptor = 8;
        break;
    case MAN_ZOOM_POSITION: {
        if (!requireSize(data, 3, error))
            return false;
        if (data[0] != 0 && data[0] != 0x80) {
            error = QStringLiteral("field-of-view control is supported only for the TV camera");
            return false;
        }
        const quint8 fieldOfView = tvFieldOfViewForZoomPosition(readLe16(data, 1));
        currentTvFieldOfView.store(fieldOfView, std::memory_order_relaxed);
        payload.append(static_cast<char>(fieldOfView));
        payload.append(static_cast<char>(4));
        descriptor = 10;
        break;
    }
    case MAN_ZOOM_IN:
    case MAN_ZOOM_OUT:
        if (!requireSize(data, 2, error))
            return false;
        if (data[0] != 0 && data[0] != 0x80) {
            error = QStringLiteral("field-of-view control is supported only for the TV camera");
            return false;
        }
        payload.append(static_cast<char>(
            stepTvFieldOfView(command.cmd_cmd() == MAN_ZOOM_IN)));
        payload.append(static_cast<char>(4));
        descriptor = 10;
        break;
    case MAN_ZOOM_STOP:
        if (!requireSize(data, 1, error))
            return false;
        if (data[0] != 0 && data[0] != 0x80) {
            error = QStringLiteral("field-of-view control is supported only for the TV camera");
            return false;
        }
        payload.append(static_cast<char>(4));
        payload.append(static_cast<char>(4));
        descriptor = 10;
        break;
    case STAB_EN:
        if (!requireSize(data, 1, error))
            return false;
        if (data[0] > 1) {
            error = QStringLiteral("stabilization state must be 0 or 1");
            return false;
        }
        descriptor = data[0] ? 40 : 41;
        break;
    case THERMOSTAT_ON:
        descriptor = 20;
        break;
    case THERMOSTAT_OFF:
        descriptor = 21;
        break;
    case SET_POS:
        if (!requireSize(data, 1, error))
            return false;
        if (data[0] != en_gdp_parking) {
            error = QStringLiteral("only the park position is supported by the new protocol");
            return false;
        }
        descriptor = 17;
        break;
    case AUTOFOCUS:
        if (!requireSize(data, 1, error))
            return false;
        if (data[0] != 0) {
            error = QStringLiteral("autofocus is supported only for the TV camera");
            return false;
        }
        appendLe16(payload, 0);
        appendLe16(payload, 0);
        descriptor = 24;
        break;
    case MAN_FOCUS_POSITION:
        if (!requireSize(data, 3, error))
            return false;
        if (data[0] != 0) {
            error = QStringLiteral("absolute focus is supported only for the TV camera");
            return false;
        }
        if (readLe16(data, 1) > 46000) {
            error = QStringLiteral("TV focus value is outside the supported range");
            return false;
        }
        appendLe16(payload, 0);
        appendLe16(payload, readLe16(data, 1));
        descriptor = 24;
        break;
    case CONTR_PROCESSING_CONTRAST:
        if (!requireSize(data, 3, error))
            return false;
        if (data[0] != 0) {
            error = QStringLiteral("contrast control is supported only for the TV camera");
            return false;
        }
        {
            const quint16 value = readLe16(data, 1);
            const quint8 contrast = static_cast<quint8>(
                (static_cast<quint32>(value) * 254 + 32767) / 65535);
            if (contrast == 0) {
                error = QStringLiteral("zero TV contrast is not supported by the new protocol");
                return false;
            }
            payload.append(static_cast<char>(0));
            payload.append(static_cast<char>(contrast));
        }
        descriptor = 27;
        break;
    case CONTR_INVERSION_MW:
        if (!requireSize(data, 1, error))
            return false;
        if (data[0] > 1) {
            error = QStringLiteral("thermal video inversion state must be 0 or 1");
            return false;
        }
        payload.append(static_cast<char>(data[0]));
        descriptor = 28;
        break;
    default:
        error = QStringLiteral("legacy command 0x%1 has no implemented new-protocol mapping")
                    .arg(command.cmd_cmd(), 4, 16, QLatin1Char('0'));
        return false;
    }

    makeDatagram(descriptor, payload, datagram);
    return true;
}
