// Сборка кадров и расшифровка ответов дальномера.
#include "protocol.h"
#include "crc7.h"

namespace ldc {
namespace {
// Число по 7 бит на байт, младшие первыми: каждый байт данных < 0x80.
QByteArray pack7(uint32_t value)
{
    QByteArray bytes;
    for (int i = 0; i < 4; ++i)
        bytes.append(static_cast<char>((value >> (7 * i)) & 0x7F));

    return bytes;
}
}

QByteArray buildFrame(uint8_t cmd, const QByteArray &data)
{
    QByteArray frame;
    frame.append(static_cast<char>(kFrameHeader));
    frame.append(static_cast<char>(data.size() + 2));
    frame.append(static_cast<char>(cmd));
    frame.append(data);
    frame.append(static_cast<char>(crc7(frame)));

    return frame;
}

QByteArray frameGetMeasurements()
{
    return buildFrame(kCmdGetMeasurements);
}

QByteArray frameGetDistance()
{
    return buildFrame(kCmdGetDistance);
}

QByteArray frameSetThermoReg(bool on)
{
    return buildFrame(kCmdThermoReg, QByteArray(1, on ? 1 : 0));
}

QByteArray frameSetEmit(bool on)
{
    return buildFrame(kCmdEmitState, QByteArray(1, on ? 1 : 0));
}

QByteArray frameSetEmitMode(EmitMode mode)
{
    return buildFrame(kCmdEmitMode, QByteArray(1, static_cast<char>(mode)));
}

QByteArray frameSetFrequencyMilliHz(uint32_t millihertz)
{
    return buildFrame(kCmdEmitFrequency, pack7(millihertz));
}

QByteArray frameSetPeriodMicroSec(uint32_t microseconds)
{
    return buildFrame(kCmdEmitPeriod, pack7(microseconds));
}

bool parseFrame(const QByteArray &bytes, Frame *frame, QString *error)
{
    const int start = bytes.indexOf(static_cast<char>(kFrameHeader));

    if (start < 0) {
        *error = "no frame marker 0xFF";
        return false;
    }

    if (bytes.size() < start + 2) {
        *error = "frame too short: no LEN byte";
        return false;
    }

    const int len = static_cast<uint8_t>(bytes.at(start + 1));

    if (len < 2) {
        *error = "bad LEN (less than 2)";
        return false;
    }

    const int total = len + 2;

    if (bytes.size() < start + total) {
        *error = "frame truncated";
        return false;
    }

    const QByteArray body = bytes.mid(start, total - 1);
    const uint8_t received = static_cast<uint8_t>(bytes.at(start + total - 1));

    if (crc7(body) != received) {
        *error = "CRC mismatch";
        return false;
    }

    frame->cmd = static_cast<uint8_t>(bytes.at(start + 2));
    frame->data = bytes.mid(start + 3, len - 2);

    return true;
}

bool findFrame(const QByteArray &bytes, uint8_t wantedCmd, Frame *frame, QString *error)
{
    int badCrc = 0;
    int pos = bytes.indexOf(static_cast<char>(kFrameHeader));

    while (pos >= 0) {
        Frame candidate;
        QString reason;

        if (parseFrame(bytes.mid(pos), &candidate, &reason)) {
            if (candidate.cmd == wantedCmd || candidate.cmd == kAnsError) {
                *frame = candidate;
                return true;
            }

            pos += candidate.data.size() + 4;

        } else {
            if (reason.startsWith("CRC"))
                ++badCrc;
            ++pos;
        }

        pos = bytes.indexOf(static_cast<char>(kFrameHeader), pos);
    }

    if (badCrc > 0)
        *error = QString("CRC mismatch (%1 damaged frame(s) in %2 bytes)").arg(badCrc).arg(bytes.size());
    else
        *error = QString("no frame with cmd 0x%1 in %2 bytes").arg(wantedCmd, 2, 16, QChar('0')).arg(bytes.size());
    return false;
}

namespace {
uint32_t unpack7u(const QByteArray &bytes, int offset)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i)
        value |= static_cast<uint32_t>(static_cast<uint8_t>(bytes.at(offset + i))) << (7 * i);

    return value;
}

uint32_t unpackPlain(const QByteArray &bytes, int offset)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i)
        value |= static_cast<uint32_t>(static_cast<uint8_t>(bytes.at(offset + i))) << (8 * i);

    return value;
}

bool all7bit(const QByteArray &bytes, int offset, QString *error)
{
    for (int i = 0; i < 4; ++i) {
        if (static_cast<uint8_t>(bytes.at(offset + i)) & 0x80) {
            *error = QString("field at byte %1 is not 7-bit packed: %2")
                         .arg(offset).arg(QString(bytes.mid(offset, 4).toHex(' ').toUpper()));
            return false;
        }
    }
    return true;
}
}

bool decodeDistance(const Frame &frame, Distance *out, QString *error)
{
    if (frame.cmd != kAnsDistance) {
        *error = QString("not a distance answer (cmd 0x%1)").arg(frame.cmd, 2, 16, QChar('0'));
        return false;
    }

    if (frame.data.size() != 12) {
        *error = QString("distance answer must have 12 data bytes, got %1").arg(frame.data.size());
        return false;
    }

    for (int offset = 0; offset < 12; offset += 4) {
        if (!all7bit(frame.data, offset, error))
            return false;
    }

    out->emitCount = unpack7u(frame.data, 0);
    out->recvCount = unpack7u(frame.data, 4);
    out->raw       = unpack7u(frame.data, 8);
    return true;
}

int32_t unpack7(const QByteArray &bytes, int offset)
{
    auto b = [&](int i) { return static_cast<uint32_t>(static_cast<uint8_t>(bytes.at(offset + i))); };
    const uint32_t value = (b(0) << 0) | (b(1) << 7) | (b(2) << 14) | (b(3) << 21);

    return static_cast<int32_t>(value << 4) >> 4;
}

bool decodeDistancePlain(const Frame &frame, Distance *out, QString *error)
{
    if (frame.cmd != kAnsDistance) {
        *error = QString("not a distance answer (cmd 0x%1)").arg(frame.cmd, 2, 16, QChar('0'));
        return false;
    }

    if (frame.data.size() != 12) {
        *error = QString("distance answer must have 12 data bytes, got %1").arg(frame.data.size());
        return false;
    }

    out->emitCount = unpackPlain(frame.data, 0);
    out->recvCount = unpackPlain(frame.data, 4);
    out->raw       = unpackPlain(frame.data, 8);
    return true;
}

bool decodeDistanceMixed(const Frame &frame, Distance *out, QString *error)
{
    if (!decodeDistancePlain(frame, out, error))
        return false;

    QString ignored;
    if (all7bit(frame.data, 0, &ignored))
        out->emitCount = unpack7u(frame.data, 0);
    if (all7bit(frame.data, 4, &ignored))
        out->recvCount = unpack7u(frame.data, 4);
    if (all7bit(frame.data, 8, &ignored)) {
        out->raw7 = unpack7u(frame.data, 8);
        out->raw7Ok = true;
    }

    return true;
}

bool decodeMeasurements(const Frame &frame, Measurements *out, QString *error)
{
    if (frame.cmd != kAnsMeasurements) {
        *error = QString("not a measurements answer (cmd 0x%1)").arg(frame.cmd, 2, 16, QChar('0'));
        return false;
    }

    if (frame.data.size() != kMeasurementsDataSize) {
        *error = QString("measurements answer must have %1 data bytes, got %2")
                     .arg(kMeasurementsDataSize).arg(frame.data.size());
        return false;
    }

    const QByteArray &d = frame.data;

    for (int offset = 4; offset < kMeasurementsDataSize; offset += 4) {
        if (!all7bit(d, offset, error))
            return false;
    }

    out->emitStateCode  = static_cast<uint8_t>(d.at(0));
    out->radTcStateCode = static_cast<uint8_t>(d.at(1));
    out->ldTcStateCode  = static_cast<uint8_t>(d.at(2));
    out->tempPowerSw      = unpack7(d, 4)  / 100.0;
    out->tempRad          = unpack7(d, 8)  / 100.0;
    out->tempLd           = unpack7(d, 12) / 100.0;
    out->radHeaterCurr    = unpack7u(d, 16) / 10.0;
    out->voltage          = unpack7u(d, 20) / 10.0;
    out->temLdCurr        = unpack7(d, 24) / 10.0;
    out->temLdVoltageDrop = unpack7(d, 28) / 10.0;
    out->tempFd           = unpack7(d, 32) / 100.0;
    return true;
}
}
