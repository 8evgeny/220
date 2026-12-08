// Протокол дальномера: сборка запросов, разбор ответов.
#pragma once

#include <cstdint>
#include <QString>
#include <QByteArray>

namespace ldc {
// Кадр: FF | LEN | CMD | данные | CRC7 (LEN = CMD + данные + CRC). Ответ = код запроса + 0x40; 0x40 = неизвестная команда.
constexpr uint8_t kFrameHeader = 0xFF;
constexpr uint8_t kCmdGetMeasurements = 0x09;
constexpr uint8_t kCmdGetDistance     = 0x0A;
constexpr uint8_t kCmdThermoReg       = 0x10;
constexpr uint8_t kCmdEmitState       = 0x30;
constexpr uint8_t kCmdEmitMode        = 0x35;
constexpr uint8_t kCmdEmitPeriod      = 0x38;
constexpr uint8_t kCmdEmitFrequency   = 0x39;

enum class EmitMode : uint8_t {
    Single = 1,
    Pulse  = 2
};

QByteArray buildFrame(uint8_t cmd, const QByteArray &data = QByteArray());
QByteArray frameGetMeasurements();
QByteArray frameGetDistance();
QByteArray frameSetThermoReg(bool on);
QByteArray frameSetEmit(bool on);
QByteArray frameSetEmitMode(EmitMode mode);
QByteArray frameSetFrequencyMilliHz(uint32_t millihertz);
QByteArray frameSetPeriodMicroSec(uint32_t microseconds);

constexpr uint8_t kAnsMeasurements = 0x49;
constexpr uint8_t kAnsDistance     = 0x4A;
constexpr uint8_t kAnsError        = 0x40;
constexpr uint8_t kAnsThermoReg    = 0x50;
constexpr uint8_t kAnsEmitState    = 0x70;
constexpr uint8_t kAnsEmitMode     = 0x75;
constexpr uint8_t kAnsEmitFrequency = 0x79;

struct Frame {
    uint8_t cmd = 0;
    QByteArray data;
};

bool parseFrame(const QByteArray &bytes, Frame *frame, QString *error);
bool findFrame(const QByteArray &bytes, uint8_t wantedCmd, Frame *frame, QString *error);

// Ответ 0x4A: три 32-битных числа (излучено, принято, дальность). По ИКД они упакованы по 7 бит на байт (raw7).
// raw: обычное чтение тех же байт, оставлено только для сверки.
struct Distance {
    uint32_t emitCount = 0;
    uint32_t recvCount = 0;
    uint32_t raw       = 0;
    uint32_t raw7      = 0;
    bool     raw7Ok    = false;
};

bool decodeDistance(const Frame &frame, Distance *out, QString *error);
bool decodeDistancePlain(const Frame &frame, Distance *out, QString *error);
bool decodeDistanceMixed(const Frame &frame, Distance *out, QString *error);

// Метры на единицу дальности (по ИКД 1,79 м).
constexpr double kDistanceRawScale = 1.79;
constexpr int kMeasurementsDataSize = 36;

struct Measurements {
    uint8_t emitStateCode = 0;
    uint8_t radTcStateCode = 0;
    uint8_t ldTcStateCode = 0;
    double tempPowerSw = 0;
    double tempRad = 0;
    double tempLd = 0;
    double radHeaterCurr = 0;
    double voltage = 0;
    double temLdCurr = 0;
    double temLdVoltageDrop = 0;
    double tempFd = 0;
};

int32_t unpack7(const QByteArray &bytes, int offset);

bool decodeMeasurements(const Frame &frame, Measurements *out, QString *error);
}
