// Точка входа.
#include <QCoreApplication>
#include <QStringList>
#include <QTextStream>
#include "protocol.h"
#include "serial_link.h"
#include "console.h"
#include "config.h"
#include "log_tee.h"
#include <memory>

static bool check(QTextStream &out, const char *name, const QByteArray &got, const char *expectedHex)
{
    const QByteArray expected = QByteArray::fromHex(expectedHex);
    const bool ok = (got == expected);
    out << name << ": " << got.toHex(' ').toUpper();

    if (ok)
        out << "  OK" << Qt::endl;
    else
        out << "  FAIL, expected " << expected.toHex(' ').toUpper() << Qt::endl;

    return ok;
}

static bool expect(QTextStream &out, const char *name, bool condition)
{
    out << name << (condition ? ": OK" : ": FAIL") << Qt::endl;
    return condition;
}

static bool runParserTest(QTextStream &out)
{
    bool allOk = true;
    ldc::Frame frame;
    QString error;
    const QByteArray distData = QByteArray::fromHex("010000000200000064000000");
    const QByteArray good = ldc::buildFrame(ldc::kAnsDistance, distData);

    allOk &= expect(out, "PARSE good frame",
                    ldc::parseFrame(good, &frame, &error) && frame.cmd == 0x4A && frame.data == distData);

    allOk &= expect(out, "PARSE garbage before FF",
                    ldc::parseFrame(QByteArray::fromHex("0102") + good, &frame, &error) && frame.cmd == 0x4A);

    QByteArray broken = good;
    broken[broken.size() - 1] = static_cast<char>(broken.at(broken.size() - 1) ^ 0x01);
    allOk &= expect(out, "PARSE bad CRC rejected", !ldc::parseFrame(broken, &frame, &error));
    allOk &= expect(out, "PARSE truncated rejected", !ldc::parseFrame(good.left(good.size() - 3), &frame, &error));
    allOk &= expect(out, "PARSE no marker rejected", !ldc::parseFrame(QByteArray::fromHex("010203"), &frame, &error));
    const QByteArray boardPacket = QByteArray::fromHex("55AA0000 10C60908 017406B9 00002A42 FFFF0000");
    const QByteArray otherFrame = ldc::buildFrame(ldc::kAnsMeasurements, QByteArray(36, '\0'));

    allOk &= expect(out, "FIND wanted frame after board packet and foreign frame",
                    ldc::findFrame(boardPacket + otherFrame + good, ldc::kAnsDistance, &frame, &error)
                        && frame.cmd == 0x4A && frame.data == distData);

    QByteArray damaged = good;
    damaged[5] = static_cast<char>(damaged.at(5) ^ 0x20);
    allOk &= expect(out, "FIND skips damaged copy, finds good one",
                    ldc::findFrame(damaged + good, ldc::kAnsDistance, &frame, &error) && frame.data == distData);

    allOk &= expect(out, "FIND reports missing frame",
                    !ldc::findFrame(boardPacket + otherFrame, ldc::kAnsDistance, &frame, &error));

    ldc::Distance dist;
    ldc::parseFrame(good, &frame, &error);
    allOk &= expect(out, "DECODE distance values",
                    ldc::decodeDistance(frame, &dist, &error) && dist.emitCount == 1 && dist.recvCount == 2 && dist.raw == 100);

    ldc::parseFrame(ldc::buildFrame(ldc::kAnsDistance, QByteArray::fromHex("68070000") + QByteArray::fromHex("00000000") + QByteArray::fromHex("10270000")), &frame, &error);
    allOk &= expect(out, "DECODE distance 7-bit numbers (1000, 0, 5008)",
                    ldc::decodeDistance(frame, &dist, &error) && dist.emitCount == 1000 && dist.recvCount == 0 && dist.raw == 5008);

    ldc::parseFrame(ldc::buildFrame(ldc::kAnsDistance, QByteArray::fromHex("E8030000") + QByteArray::fromHex("00000000") + QByteArray::fromHex("01000000")), &frame, &error);
    allOk &= expect(out, "DECODE distance rejects bytes >= 0x80 as 7-bit", !ldc::decodeDistance(frame, &dist, &error));
    allOk &= expect(out, "DECODE distance plain reading (1000, 0, 1)",
                    ldc::decodeDistancePlain(frame, &dist, &error) && dist.emitCount == 1000 && dist.raw == 1);

    ldc::parseFrame(ldc::buildFrame(ldc::kAnsMeasurements, distData), &frame, &error);
    allOk &= expect(out, "DECODE wrong cmd rejected", !ldc::decodeDistance(frame, &dist, &error));
    ldc::parseFrame(ldc::buildFrame(ldc::kAnsDistance, QByteArray::fromHex("0102")), &frame, &error);
    allOk &= expect(out, "DECODE wrong size rejected", !ldc::decodeDistance(frame, &dist, &error));

    return allOk;
}

static QByteArray pack7(int32_t value)
{
    const uint32_t v = static_cast<uint32_t>(value) & 0x0FFFFFFF;
    QByteArray bytes;
    for (int i = 0; i < 4; ++i)
        bytes.append(static_cast<char>((v >> (7 * i)) & 0x7F));
    return bytes;
}

static bool runMeasurementsTest(QTextStream &out)
{
    bool allOk = true;
    ldc::Frame frame;
    QString error;
    QByteArray data;
    data.append(char(1)).append(char(2)).append(char(3)).append(char(0));
    data += pack7(-1250);
    data += pack7(0);
    data += pack7(2550);
    data += pack7(123);
    data += pack7(270);
    data += pack7(0);
    data += pack7(0);
    data += pack7(0);
    allOk &= expect(out, "MEAS data size is 36", data.size() == ldc::kMeasurementsDataSize);
    ldc::parseFrame(ldc::buildFrame(ldc::kAnsMeasurements, data), &frame, &error);
    ldc::Measurements m;
    const bool ok = ldc::decodeMeasurements(frame, &m, &error);
    allOk &= expect(out, "MEAS codes", ok && m.emitStateCode == 1 && m.radTcStateCode == 2 && m.ldTcStateCode == 3);
    allOk &= expect(out, "MEAS negative temp -12.5", ok && qAbs(m.tempPowerSw + 12.5) < 1e-9);
    allOk &= expect(out, "MEAS fractional temp 25.5", ok && qAbs(m.tempLd - 25.5) < 1e-9);
    allOk &= expect(out, "MEAS current and voltage", ok && qAbs(m.radHeaterCurr - 12.3) < 1e-9 && qAbs(m.voltage - 27.0) < 1e-9);
    QByteArray notPacked = data;
    notPacked[4] = static_cast<char>(0x80);
    ldc::parseFrame(ldc::buildFrame(ldc::kAnsMeasurements, notPacked), &frame, &error);
    allOk &= expect(out, "MEAS rejects field with bit 7 set", !ldc::decodeMeasurements(frame, &m, &error));
    ldc::parseFrame(ldc::buildFrame(ldc::kAnsMeasurements, data.left(35)), &frame, &error);
    allOk &= expect(out, "MEAS wrong size rejected", !ldc::decodeMeasurements(frame, &m, &error));

    return allOk;
}

static bool runSelfTest(QTextStream &out)
{
    bool allOk = true;
    allOk &= check(out, "GET_MEASUREMENTS", ldc::frameGetMeasurements(),                    "FF020934");
    allOk &= check(out, "GET_DISTANCE",     ldc::frameGetDistance(),                        "FF020A2F");
    allOk &= check(out, "THERMO_REG ON",    ldc::frameSetThermoReg(true),                   "FF03100152");
    allOk &= check(out, "THERMO_REG OFF",   ldc::frameSetThermoReg(false),                  "FF0310005B");
    allOk &= check(out, "EMIT ON",          ldc::frameSetEmit(true),                        "FF03300120");
    allOk &= check(out, "EMIT OFF",         ldc::frameSetEmit(false),                       "FF03300029");
    allOk &= check(out, "MODE SINGLE",      ldc::frameSetEmitMode(ldc::EmitMode::Single),   "FF03350107");
    allOk &= check(out, "MODE PULSE",       ldc::frameSetEmitMode(ldc::EmitMode::Pulse),    "FF0335021C");
    allOk &= check(out, "FREQ 10 Hz",       ldc::frameSetFrequencyMilliHz(10000),           "FF0639104E000074");
    allOk &= check(out, "FREQ 31 Hz",       ldc::frameSetFrequencyMilliHz(31000),           "FF06391872010056");
    allOk &= check(out, "PERIOD 100000 us", ldc::frameSetPeriodMicroSec(100000),            "FF0638200D06003F");
    allOk &= runParserTest(out);
    allOk &= runMeasurementsTest(out);

    return allOk;
}

// ldc_cli <порт> m: одно измерение. ldc_cli <порт>: консоль. Без аргументов: самопроверка кадров и разбора.
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    const QStringList args = app.arguments();

    if (args.size() < 2)
        return runSelfTest(out) ? 0 : 1;

    SerialLink link;
    QString error;

    if (!link.open(args.at(1), cfg::kBaudRate, &error)) {
        out << "open " << args.at(1) << " failed: " << error << Qt::endl;
        return 2;
    }

    if (args.size() == 3 && (args.at(2) == "m" || args.at(2) == "measure")) {
        QTextStream diag(stderr);
        return measureOnceExitCode(link, diag, out);
    }

    std::unique_ptr<LogTee> tee;
    QTextStream logged;

    if (cfg::kLogEnabled) {
        tee = std::make_unique<LogTee>();
        QString logError;
        if (tee->start(cfg::kLogDir, args, &logError)) {
            logged.setDevice(tee.get());
        } else {
            out << "log disabled: " << logError << Qt::endl;
            tee.reset();
        }
    }
    QTextStream &active = tee ? logged : out;

    if (tee)
        active << "log: " << tee->path() << Qt::endl;

    return runConsole(link, active);
}
