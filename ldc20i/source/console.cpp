// Консоль: команды, защиты излучения, измерение.
#include "console.h"
#include "protocol.h"
#include "config.h"
#include "log_tee.h"
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QStringList>
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include <chrono>
#include <thread>

namespace {
bool g_debug = false;

QTextStream *g_debugOut = nullptr;

volatile std::sig_atomic_t g_stopRequested = 0;

void onSignal(int)
{
    g_stopRequested = 1;
}

void installSignalHandlers()
{
    struct sigaction action {};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGHUP, &action, nullptr);
}

class LineReader

{
public:
    enum class Status { Line, Timeout, Eof };

    Status read(QString *line, int timeoutMs)
    {
        while (true) {
            const int newline = m_buffer.indexOf('\n');

            if (newline >= 0) {
                *line = QString::fromUtf8(m_buffer.left(newline)).trimmed();
                m_buffer.remove(0, newline + 1);
                return Status::Line;
            }

            if (m_eof) {
                if (m_buffer.isEmpty())
                    return Status::Eof;
                *line = QString::fromUtf8(m_buffer).trimmed();
                m_buffer.clear();
                return Status::Line;
            }

            struct pollfd watch = { STDIN_FILENO, POLLIN, 0 };

            if (::poll(&watch, 1, timeoutMs) <= 0)
                return Status::Timeout;

            char chunk[256];
            const ssize_t count = ::read(STDIN_FILENO, chunk, sizeof(chunk));

            if (count > 0)
                m_buffer.append(chunk, static_cast<int>(count));
            else if (count == 0 || errno != EINTR)
                m_eof = true;
        }
    }

private:
    QByteArray m_buffer;
    bool m_eof = false;
};

struct Session {
    bool emitting = false;
    QElapsedTimer emitTimer;
};

// Отправляет запрос и ищет среди принятых байтов ответ с нужным кодом (CRC проверяется). Пакеты платы 55 xx пропускаются.
bool askDevice(SerialLink &link, const QByteArray &request, uint8_t wantedCmd, ldc::Frame *frame, QString *error)
{
    QByteArray response;
    QTextStream stderrStream(stderr);
    QTextStream &debug = g_debugOut ? *g_debugOut : stderrStream;

    if (g_debug)
        debug << "TX: " << request.toHex(' ').toUpper() << Qt::endl;

    const auto isComplete = [wantedCmd](const QByteArray &bytes) {
        ldc::Frame candidate;
        QString reason;
        return ldc::findFrame(bytes, wantedCmd, &candidate, &reason);
    };
    const bool received = link.transact(request, &response, cfg::kReplyTimeoutMs, error, isComplete);

    if (g_debug)
        debug << "RX: " << (response.isEmpty() ? QString("(nothing)") : QString(response.toHex(' ').toUpper()))
              << Qt::endl;

    if (!received)
        return false;

    if (!ldc::findFrame(response, wantedCmd, frame, error))
        return false;

    if (frame->cmd == ldc::kAnsError) {
        *error = "device answered: unknown command (0x40)";
        return false;
    }

    return true;
}

void printHelp(QTextStream &out)
{
    out << "commands:\n"
        << "  m                 MEASURE: one key = one pulse = distance (q exit, x exit + thermo off)\n"
        << "  note <text>       write a note into the log (conditions of the test: distance, weather...)\n"
        << "  cap [N]           record raw bytes around N shots (default 1) to logs/cap_*.txt\n"
        << "  dist              ask distance\n"
        << "  status            ask measurements (temperatures, voltage, state codes)\n"
        << "  power on|off      laser diode thermo-regulators (does not emit light)\n"
        << "  mode single|pulse emitter mode (setting only)\n"
        << "  freq <Hz>         pulse frequency in hertz, e.g. freq 10 (setting only)\n"
        << "  emit on           SWITCH EMISSION ON (checks readiness, asks confirmation)\n"
        << "  emit off          switch emission OFF (always allowed)\n"
        << "  debug on|off      print raw TX/RX bytes of every exchange\n"
        << "  listen <sec>      send nothing, show bytes the device sends by itself (1..10 s)\n"
        << "  help              this text\n"
        << "  quit              exit (emission is switched off first)\n" << Qt::flush;
}

void cmdDist(SerialLink &link, QTextStream &out)
{
    ldc::Frame frame;
    QString error;

    if (!askDevice(link, ldc::frameGetDistance(), ldc::kAnsDistance, &frame, &error)) {
        out << "error: " << error << Qt::endl;
        return;
    }

    out << "data bytes: " << frame.data.toHex(' ').toUpper() << "\n";
    ldc::Distance packed;
    ldc::Distance plain;
    QString packedError;
    QString plainError;
    const bool packedOk = ldc::decodeDistance(frame, &packed, &packedError);
    const bool plainOk = ldc::decodeDistancePlain(frame, &plain, &plainError);

    if (!plainOk) {
        out << "error: " << plainError << Qt::endl;
        return;
    }

    if (packedOk) {
        out << "7-bit reading : emitted " << packed.emitCount << ", received " << packed.recvCount
            << ", raw " << packed.raw << "  (x" << ldc::kDistanceRawScale << " = "
            << packed.raw * ldc::kDistanceRawScale << ")\n";
    } else {
        out << "7-bit reading : impossible (" << packedError << ")\n";
    }

    if (!packedOk || plain.emitCount != packed.emitCount || plain.recvCount != packed.recvCount
        || plain.raw != packed.raw) {
        out << "plain reading : emitted " << plain.emitCount << ", received " << plain.recvCount
            << ", raw " << plain.raw << "  (x" << ldc::kDistanceRawScale << " = "
            << plain.raw * ldc::kDistanceRawScale << ")\n";
    } else {
        out << "plain reading : same as 7-bit\n";
    }

    out << "(units not confirmed)" << Qt::endl;
}

void cmdStatus(SerialLink &link, QTextStream &out)
{
    ldc::Frame frame;
    QString error;
    ldc::Measurements m;

    if (!askDevice(link, ldc::frameGetMeasurements(), ldc::kAnsMeasurements, &frame, &error)
        || !ldc::decodeMeasurements(frame, &m, &error)) {
        out << "error: " << error << Qt::endl;
        return;
    }

    out << "emitter state code: " << m.emitStateCode << "\n"
        << "radiator thermo-controller code: " << m.radTcStateCode << "\n"
        << "laser diode thermo-controller code: " << m.ldTcStateCode
        << " (" << cfg::kLdReadyCode << " = ready)\n"
        << "power switch temp: " << m.tempPowerSw << "\n"
        << "radiator temp: " << m.tempRad << "\n"
        << "laser diode temp: " << m.tempLd << "\n"
        << "heater current: " << m.radHeaterCurr << "\n"
        << "supply voltage: " << m.voltage << "\n"
        << "TEM current: " << m.temLdCurr << "\n"
        << "TEM voltage drop: " << m.temLdVoltageDrop << "\n"
        << "photodiode temp: " << m.tempFd << "\n"
        << "(units not confirmed)" << Qt::endl;
}

bool sendWrite(SerialLink &link, QTextStream &out, const QByteArray &request, uint8_t expectedAnswer)
{
    ldc::Frame frame;
    QString error;

    if (!askDevice(link, request, expectedAnswer, &frame, &error)) {
        out << "error: " << error << Qt::endl;
        return false;
    }

    out << "ok, device answered 0x" << QString::number(frame.cmd, 16).toUpper()
        << ", data: " << frame.data.toHex(' ').toUpper() << Qt::endl;
    return true;
}

bool switchEmissionOff(SerialLink &link, QTextStream &out, Session &session)
{
    for (int attempt = 1; attempt <= 3; ++attempt) {
        if (sendWrite(link, out, ldc::frameSetEmit(false), ldc::kAnsEmitState)) {
            session.emitting = false;
            return true;
        }
        out << "emit off: attempt " << attempt << " of 3 failed" << Qt::endl;
    }
    return false;
}

void cmdPower(SerialLink &link, QTextStream &out, const QStringList &words)
{
    if (words.size() != 2 || (words.at(1) != "on" && words.at(1) != "off")) {
        out << "usage: power on|off" << Qt::endl;
        return;
    }

    sendWrite(link, out, ldc::frameSetThermoReg(words.at(1) == "on"), ldc::kAnsThermoReg);
}

void cmdMode(SerialLink &link, QTextStream &out, const QStringList &words)
{
    if (words.size() != 2 || (words.at(1) != "single" && words.at(1) != "pulse")) {
        out << "usage: mode single|pulse" << Qt::endl;
        return;
    }

    const ldc::EmitMode mode = (words.at(1) == "single") ? ldc::EmitMode::Single : ldc::EmitMode::Pulse;
    sendWrite(link, out, ldc::frameSetEmitMode(mode), ldc::kAnsEmitMode);
}

void cmdFreq(SerialLink &link, QTextStream &out, const QStringList &words)
{
    if (words.size() != 2) {
        out << "usage: freq <Hz>" << Qt::endl;
        return;
    }

    QString text = words.at(1);
    text.replace(',', '.');
    bool ok = false;
    const double hz = text.toDouble(&ok);

    if (!ok || hz <= 0.0 || hz > cfg::kMaxFrequencyHz) {
        out << "frequency must be a number from 0 to " << cfg::kMaxFrequencyHz << " Hz" << Qt::endl;
        return;
    }

    const uint32_t millihertz = static_cast<uint32_t>(qRound64(hz * 1000.0));
    sendWrite(link, out, ldc::frameSetFrequencyMilliHz(millihertz), ldc::kAnsEmitFrequency);
}

void cmdNote(QTextStream &out, const QString &line)
{
    const QString text = line.mid(line.indexOf(' ') + 1).trimmed();

    if (!line.contains(' ') || text.isEmpty()) {
        out << "usage: note <text>" << Qt::endl;
        return;
    }
    out << "[note] " << text << Qt::endl;
}

void cmdDebug(QTextStream &out, const QStringList &words)
{
    if (words.size() != 2 || (words.at(1) != "on" && words.at(1) != "off")) {
        out << "usage: debug on|off" << Qt::endl;
        return;
    }
    g_debug = (words.at(1) == "on");
    out << "debug " << (g_debug ? "on" : "off") << Qt::endl;
}

void cmdListen(SerialLink &link, QTextStream &out, const QStringList &words)
{
    bool ok = false;
    const int seconds = (words.size() == 2) ? words.at(1).toInt(&ok) : 0;
    if (!ok || seconds < 1 || seconds > 10) {
        out << "usage: listen <seconds 1..10>" << Qt::endl;
        return;
    }

    out << "listening for " << seconds << " s..." << Qt::endl;
    QList<QPair<qint64, QByteArray>> chunks;
    link.listen(seconds * 1000, &chunks);

    if (chunks.isEmpty()) {
        out << "nothing received" << Qt::endl;
        return;
    }

    QByteArray all;
    for (const auto &chunk : chunks) {
        out << "t=" << chunk.first << " ms: " << chunk.second.toHex(' ').toUpper() << "\n";
        all += chunk.second;
    }

    out << "frames found:" << Qt::endl;
    int pos = 0;
    while (pos < all.size()) {
        ldc::Frame frame;
        QString error;
        if (!ldc::parseFrame(all.mid(pos), &frame, &error)) {
            out << "  (rest is not a complete valid frame: " << error << ")" << Qt::endl;
            break;
        }
        out << "  cmd 0x" << QString::number(frame.cmd, 16).toUpper()
            << ", " << frame.data.size() << " data bytes" << Qt::endl;
        pos += all.mid(pos).indexOf(static_cast<char>(ldc::kFrameHeader)) + frame.data.size() + 4;
    }
}

bool waitForConfirmation(LineReader &reader, QString *answer)
{
    QElapsedTimer timer;
    timer.start();

    while (!g_stopRequested && !timer.hasExpired(cfg::kConfirmTimeoutSeconds * 1000)) {
        const LineReader::Status status = reader.read(answer, 200);

        if (status == LineReader::Status::Line)
            return true;
        if (status == LineReader::Status::Eof)
            return false;
    }
    return false;
}

void cmdEmit(SerialLink &link, QTextStream &out, const QStringList &words,
             LineReader &reader, Session &session)
{
    if (words.size() != 2 || (words.at(1) != "on" && words.at(1) != "off")) {
        out << "usage: emit on|off" << Qt::endl;
        return;
    }

    if (words.at(1) == "off") {
        switchEmissionOff(link, out, session);
        return;
    }

    if (session.emitting) {
        out << "already emitting" << Qt::endl;
        return;
    }

    ldc::Frame frame;
    QString error;
    ldc::Measurements m;

    if (!askDevice(link, ldc::frameGetMeasurements(), ldc::kAnsMeasurements, &frame, &error)
        || !ldc::decodeMeasurements(frame, &m, &error)) {
        out << "refused: cannot read laser state (" << error << ")" << Qt::endl;
        return;
    }

    if (m.ldTcStateCode != cfg::kLdReadyCode) {
        out << "refused: laser diode is not ready (code " << m.ldTcStateCode
            << ", need " << cfg::kLdReadyCode << "). Run 'power on' and wait." << Qt::endl;
        return;
    }

    out << "Laser will EMIT. Type '" << cfg::kConfirmWord << "' within "
        << cfg::kConfirmTimeoutSeconds << " s to confirm: " << Qt::flush;

    QString answer;
    if (!waitForConfirmation(reader, &answer) || answer.toLower() != cfg::kConfirmWord) {
        out << "\ncancelled, emission NOT switched on" << Qt::endl;
        return;
    }

    session.emitting = true;
    session.emitTimer.start();

    if (sendWrite(link, out, ldc::frameSetEmit(true), ldc::kAnsEmitState)) {
        out << "emit command accepted by device (auto-off in " << cfg::kEmitMaxSeconds << " s)" << Qt::endl;
        ldc::Measurements after;
        if (askDevice(link, ldc::frameGetMeasurements(), ldc::kAnsMeasurements, &frame, &error)
            && ldc::decodeMeasurements(frame, &after, &error))
            out << "device reports emitter state code: " << after.emitStateCode
                << " (meaning not confirmed; check 'dist' counters)" << Qt::endl;
        else
            out << "could not read emitter state: " << error << Qt::endl;

    } else {
        out << "no confirmed answer: emission state unknown, sending OFF" << Qt::endl;
        switchEmissionOff(link, out, session);
    }
}

// Терминал без ожидания Enter; при выходе настройки возвращаются.
class RawKeyMode

{
public:
    RawKeyMode()
    {
        if (::tcgetattr(STDIN_FILENO, &m_saved) != 0)
            return;

        struct termios raw = m_saved;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        if (::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0)
            m_active = true;
    }

    ~RawKeyMode()
    {
        if (m_active)
            ::tcsetattr(STDIN_FILENO, TCSANOW, &m_saved);
    }

    RawKeyMode(const RawKeyMode &) = delete;
    RawKeyMode &operator=(const RawKeyMode &) = delete;

private:
    struct termios m_saved {};
    bool m_active = false;
};

enum class KeyStatus { Key, Timeout, Eof };

KeyStatus readKey(char *key, int timeoutMs)
{
    struct pollfd watch = { STDIN_FILENO, POLLIN, 0 };
    if (::poll(&watch, 1, timeoutMs) <= 0)
        return KeyStatus::Timeout;

    const ssize_t count = ::read(STDIN_FILENO, key, 1);
    if (count == 1)
        return KeyStatus::Key;
    if (count < 0 && errno == EINTR)
        return KeyStatus::Timeout;
    return KeyStatus::Eof;
}

bool readDistancePlain(SerialLink &link, ldc::Distance *dist, QString *error)
{
    ldc::Frame frame;
    return askDevice(link, ldc::frameGetDistance(), ldc::kAnsDistance, &frame, error)
        && ldc::decodeDistanceMixed(frame, dist, error);
}

bool quietEmissionOff(SerialLink &link, Session &session)
{
    for (int attempt = 1; attempt <= 3; ++attempt) {
        ldc::Frame frame;
        QString error;
        if (askDevice(link, ldc::frameSetEmit(false), ldc::kAnsEmitState, &frame, &error)) {
            session.emitting = false;
            return true;
        }
    }
    return false;
}

// Выстрел только при готовом лазерном диоде (код 3); выключенные терморегуляторы включаются, ожидание до kReadyWaitSeconds.
bool prepareForShot(SerialLink &link, QTextStream &out)
{
    QElapsedTimer timer;
    timer.start();
    bool powerSent = false;
    bool waitingPrinted = false;

    while (!g_stopRequested) {
        ldc::Frame frame;
        QString error;
        ldc::Measurements m;

        if (!askDevice(link, ldc::frameGetMeasurements(), ldc::kAnsMeasurements, &frame, &error)
            || !ldc::decodeMeasurements(frame, &m, &error)) {
            out << "refused: cannot read laser state (" << error << ")" << Qt::endl;
            return false;
        }

        if (m.ldTcStateCode == cfg::kLdReadyCode)
            return true;

        if (m.ldTcStateCode == 0 && !powerSent) {
            out << "thermo-regulators are off, switching on..." << Qt::endl;
            if (!askDevice(link, ldc::frameSetThermoReg(true), ldc::kAnsThermoReg, &frame, &error)) {
                out << "refused: cannot switch thermo-regulators on (" << error << ")" << Qt::endl;
                return false;
            }
            powerSent = true;
        }

        if (timer.hasExpired(cfg::kReadyWaitSeconds * 1000)) {
            out << "refused: laser diode not ready after " << cfg::kReadyWaitSeconds
                << " s (code " << m.ldTcStateCode << ", need " << cfg::kLdReadyCode << ")" << Qt::endl;
            return false;
        }

        if (!waitingPrinted) {
            out << "waiting for laser diode (code " << m.ldTcStateCode << ", need " << cfg::kLdReadyCode
                << "), q = cancel..." << Qt::endl;
            waitingPrinted = true;
        }

        char key = 0;
        const KeyStatus keyStatus = readKey(&key, 1000);
        if (keyStatus == KeyStatus::Key && (key == 'q' || key == 'Q')) {
            out << "cancelled" << Qt::endl;
            return false;
        }
        if (keyStatus == KeyStatus::Eof)
            std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return false;
}

// Режим single обязателен: в pulse одно нажатие запустило бы серию импульсов.
bool setSingleMode(SerialLink &link, QTextStream &out)
{
    ldc::Frame frame;
    QString error;
    if (!askDevice(link, ldc::frameSetEmitMode(ldc::EmitMode::Single), ldc::kAnsEmitMode, &frame, &error)) {
        out << "error: cannot set single mode (" << error << ")" << Qt::endl;
        return false;
    }
    if (frame.data.size() != 1 || static_cast<uint8_t>(frame.data.at(0)) != 1) {
        out << "refused: device did not confirm single mode (answer " << frame.data.toHex(' ').toUpper()
            << "), a pulse series is not allowed here" << Qt::endl;
        return false;
    }
    return true;
}

struct ShotResult {
    uint32_t pulses = 0;
    uint32_t echoes = 0;
    uint32_t raw = 0;
    bool rawOk = false;
};

// Один выстрел: готовность, счётчики до, emit on, пауза kReadDelayMs, одно чтение дальности, emit off (всегда).
bool fireAndRead(SerialLink &link, QTextStream &out, Session &session, ShotResult *result)
{
    QString error;

    if (!prepareForShot(link, out))
        return false;

    ldc::Distance before;
    if (!readDistancePlain(link, &before, &error)) {
        out << "error: cannot read counters before shot (" << error << ")" << Qt::endl;
        return false;
    }

    session.emitting = true;
    session.emitTimer.start();
    ldc::Frame frame;
    if (!askDevice(link, ldc::frameSetEmit(true), ldc::kAnsEmitState, &frame, &error)) {
        out << "error: no confirmed answer to emit on (" << error << "), sending OFF" << Qt::endl;
        if (!quietEmissionOff(link, session))
            out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;
        return false;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(cfg::kReadDelayMs));
    ldc::Distance after;
    const bool readOk = readDistancePlain(link, &after, &error);

    if (!quietEmissionOff(link, session))
        out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;

    if (!readOk) {
        out << "error: cannot read distance after shot (" << error << ")" << Qt::endl;
        return false;
    }

    result->pulses = after.emitCount - before.emitCount;
    result->echoes = after.recvCount - before.recvCount;
    result->raw = after.raw7;
    result->rawOk = after.raw7Ok;
    return true;
}

bool shootOnce(SerialLink &link, QTextStream &out, Session &session, int number, uint32_t *lastRaw)
{
    ShotResult shot;
    const bool ok = fireAndRead(link, out, session, &shot);
    ::tcflush(STDIN_FILENO, TCIFLUSH);

    if (!ok)
        return false;

    out << "#" << number << "  ";
    if (shot.pulses == 0)
        out << "no pulse: emitted counter did not grow";
    else if (shot.echoes == 0)
        out << "no echo: pulse emitted, received counter did not grow (raw " << shot.raw << " is NOT a new result)";
    else if (!shot.rawOk)
        out << "error: distance bytes are not 7-bit (a byte >= 0x80), result not trusted";
    else if (shot.raw == 0)
        out << "detection without distance: received +" << shot.echoes << ", but raw is 0 (read "
            << cfg::kReadDelayMs << " ms after the pulse; maybe too late, device clears raw after ~1 s)";
    else
        out << "distance " << QString::number(shot.raw * ldc::kDistanceRawScale, 'f', 1) << " m"
            << "  (raw " << shot.raw << ", was " << *lastRaw << ", emitted +" << shot.pulses << ", received +"
            << shot.echoes << ")"
            << (shot.echoes >= 2 ? "  WARNING: several detections for one pulse" : "");
    out << Qt::endl;
    *lastRaw = shot.rawOk ? shot.raw : 0;
    return true;
}

void cmdMeasure(SerialLink &link, QTextStream &out, Session &session)
{
    if (session.emitting) {
        out << "refused: emission is on, run 'emit off' first" << Qt::endl;
        return;
    }
    if (!setSingleMode(link, out))
        return;

    out << "MEASURE mode: m / Space / Enter = one pulse, q = exit + laser OFF, x = exit + laser and thermo-regulators OFF"
        << Qt::endl;

    int shotNumber = 0;
    uint32_t lastRaw = 0;
    bool powerDown = false;
    {
        RawKeyMode keys;
        bool shootNow = true;

        while (!g_stopRequested) {
            if (!shootNow) {
                char key = 0;
                const KeyStatus status = readKey(&key, 200);
                if (status == KeyStatus::Timeout)
                    continue;
                if (status == KeyStatus::Eof)
                    break;
                if (key == 'q' || key == 'Q') {
                    logInput(out, "key 'q'");
                    break;
                }
                if (key == 'x' || key == 'X') {
                    logInput(out, "key 'x'");
                    powerDown = true;
                    break;
                }
                if (key != ' ' && key != '\n' && key != '\r' && key != 'm' && key != 'M')
                    continue;

                logInput(out, QString("key '%1'").arg(key == ' ' ? QString("space")
                                                       : (key == '\n' || key == '\r') ? QString("enter")
                                                                                      : QString(QChar(key))));
            }
            shootNow = false;
            ++shotNumber;
            if (!shootOnce(link, out, session, shotNumber, &lastRaw))
                break;
        }
    }

    if (quietEmissionOff(link, session))
        out << "laser emission OFF (confirmed by device)" << Qt::endl;
    else
        out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;

    if (powerDown) {
        ldc::Frame frame;
        QString error;
        if (askDevice(link, ldc::frameSetThermoReg(false), ldc::kAnsThermoReg, &frame, &error))
            out << "laser diode thermo-regulators OFF" << Qt::endl;
        else
            out << "WARNING: could not switch thermo-regulators off (" << error << ")" << Qt::endl;
    }
    out << "measure mode finished (" << shotNumber << " shots, device mode stays 'single')" << Qt::endl;
}

QString hexOf(const QByteArray &bytes)
{
    return QString(bytes.toHex(' ').toUpper());
}

QString describeStream(const QByteArray &all)
{
    QString text;
    int i = 0;
    while (i + 1 < all.size()) {
        if (static_cast<uint8_t>(all.at(i)) == 0x55) {
            const uint8_t type = static_cast<uint8_t>(all.at(i + 1));
            const int length = (type == 0xAA) ? 24 : (type == 0xAB || type == 0xAC) ? 32 : 0;
            if (length > 0) {
                const bool whole = i + length <= all.size();
                text += QString("    %1 packet at byte %2%3: %4\n")
                            .arg(type == 0xAA ? "55 AA" : type == 0xAB ? "55 AB" : "55 AC (length guessed)")
                            .arg(i)
                            .arg(whole ? "" : " (cut off)")
                            .arg(hexOf(all.mid(i, length)));
                i += whole ? length : all.size();
                continue;
            }
        }
        ++i;
    }
    return text.isEmpty() ? QString("    (no 55 AA/AB/AC packets in this window)\n") : text;
}

QString describeWindow(const QString &title, qint64 startMs, const QList<QPair<qint64, QByteArray>> &chunks)
{
    QString text = QString("  %1\n").arg(title);
    QByteArray all;
    for (const auto &chunk : chunks) {
        text += QString("    t=%1 ms: %2\n").arg(startMs + chunk.first).arg(hexOf(chunk.second));
        all += chunk.second;
    }
    if (chunks.isEmpty())
        text += "    (nothing received)\n";
    text += describeStream(all);
    return text;
}

bool capOneShot(SerialLink &link, QTextStream &out, Session &session, int number, QString *report)
{
    QString error;
    if (!prepareForShot(link, out))
        return false;

    QList<QPair<qint64, QByteArray>> quiet;
    link.listen(1200, &quiet);
    ldc::Distance before;
    if (!readDistancePlain(link, &before, &error)) {
        out << "error: cannot read counters before shot (" << error << ")" << Qt::endl;
        return false;
    }

    session.emitting = true;
    session.emitTimer.start();
    ldc::Frame frame;
    if (!askDevice(link, ldc::frameSetEmit(true), ldc::kAnsEmitState, &frame, &error)) {
        out << "error: no confirmed answer to emit on (" << error << "), sending OFF" << Qt::endl;
        if (!quietEmissionOff(link, session))
            out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;
        return false;
    }

    QList<QPair<qint64, QByteArray>> early;
    link.listen(cfg::kReadDelayMs, &early);
    ldc::Frame distFrame;
    ldc::Distance after;
    const bool readOk = askDevice(link, ldc::frameGetDistance(), ldc::kAnsDistance, &distFrame, &error)
        && ldc::decodeDistanceMixed(distFrame, &after, &error);

    QList<QPair<qint64, QByteArray>> tail;
    link.listen(900, &tail);

    if (!quietEmissionOff(link, session))
        out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;

    QString text = QString("=== shot %1 ===\n").arg(number);
    if (readOk) {
        const uint32_t pulses = after.emitCount - before.emitCount;
        const uint32_t echoes = after.recvCount - before.recvCount;
        text += QString("  RESULT 7-bit: raw %1 = %2 m\n")
                    .arg(after.raw7Ok ? QString::number(after.raw7) : QString("n/a"))
                    .arg(after.raw7Ok ? QString::number(after.raw7 * ldc::kDistanceRawScale, 'f', 1) : QString("n/a"));
        text += QString("  RESULT plain: emitted +%1, received +%2, raw %3 = %4 m (counters before: %5/%6, after: %7/%8)\n")
                    .arg(pulses).arg(echoes).arg(after.raw)
                    .arg(after.raw * ldc::kDistanceRawScale, 0, 'f', 1)
                    .arg(before.emitCount).arg(before.recvCount).arg(after.emitCount).arg(after.recvCount);
        text += QString("  distance reply data: %1\n").arg(hexOf(distFrame.data));
    } else {
        text += QString("  RESULT: cannot read distance (%1)\n").arg(error);
    }
    text += describeWindow("quiet window (no shot), 1200 ms:", 0, quiet);
    text += describeWindow(QString("after emit on, before distance request, %1 ms:").arg(cfg::kReadDelayMs), 0, early);
    text += describeWindow("after distance request, 900 ms:", 0, tail);
    *report = text;
    return readOk;
}

void cmdCap(SerialLink &link, QTextStream &out, Session &session, const QStringList &words)
{
    bool ok = true;
    int count = 1;
    if (words.size() >= 2)
        count = words.at(1).toInt(&ok);
    if (!ok || count < 1 || count > 20 || words.size() > 2) {
        out << "usage: cap [shots 1..20]" << Qt::endl;
        return;
    }
    if (session.emitting) {
        out << "refused: emission is on, run 'emit off' first" << Qt::endl;
        return;
    }
    if (!setSingleMode(link, out))
        return;

    QDir().mkpath("logs");
    const QString path = "logs/cap_" + QDateTime::currentDateTime().toString("yyyy-MM-dd_HHmmss") + ".txt";
    QFile file(path);
    const bool fileOk = file.open(QIODevice::WriteOnly | QIODevice::Text);
    if (!fileOk)
        out << "WARNING: cannot write " << path << " (" << file.errorString() << "), screen only" << Qt::endl;
    else
        out << "writing to " << path << Qt::endl;

    for (int number = 1; number <= count && !g_stopRequested; ++number) {
        QString report;
        const bool good = capOneShot(link, out, session, number, &report);
        if (!report.isEmpty()) {
            out << report << Qt::flush;
            if (fileOk) {
                file.write(report.toUtf8());
                file.flush();
            }
        }
        if (!good)
            break;
        if (number < count)
            std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    if (!quietEmissionOff(link, session))
        out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;
    out << "cap finished" << Qt::endl;
}
}

// Разовое измерение: число метров в result, диагностика в diag.
// Коды выхода: 0 есть результат, 3 нет эха или дальность 0, 4 нет импульса, 5 выключение излучения не подтверждено,
// 6 ошибка обмена или лазер не готов, 130 Ctrl+C.
int measureOnceExitCode(SerialLink &link, QTextStream &diag, QTextStream &result)
{
    installSignalHandlers();
    g_debugOut = &diag;
    Session session;
    int code = 6;

    if (setSingleMode(link, diag)) {
        ShotResult shot;
        if (fireAndRead(link, diag, session, &shot)) {
            if (shot.pulses == 0) {
                diag << "no pulse: emitted counter did not grow" << Qt::endl;
                code = 4;
            } else if (shot.echoes == 0) {
                diag << "no echo: pulse emitted, received counter did not grow" << Qt::endl;
                code = 3;
            } else if (!shot.rawOk) {
                diag << "error: distance bytes are not 7-bit, result not trusted" << Qt::endl;
                code = 6;
            } else if (shot.raw == 0) {
                diag << "detection without distance: received +" << shot.echoes << ", but raw is 0" << Qt::endl;
                code = 3;
            } else {
                if (shot.echoes >= 2)
                    diag << "warning: received +" << shot.echoes << " for one pulse, result is ambiguous" << Qt::endl;
                result << QString::number(shot.raw * ldc::kDistanceRawScale, 'f', 1) << Qt::endl;
                code = 0;
            }
        }
    }

    if (session.emitting && !quietEmissionOff(link, session)) {
        diag << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;
        code = 5;
    }

    if (g_stopRequested && code != 0 && code != 5)
        code = 130;
    return code;
}

int runConsole(SerialLink &link, QTextStream &out)
{
    installSignalHandlers();
    g_debugOut = &out;
    LineReader reader;
    Session session;
    out << "type 'help' for commands" << Qt::endl;
    bool needPrompt = true;

    while (!g_stopRequested) {
        if (session.emitting && session.emitTimer.hasExpired(cfg::kEmitMaxSeconds * 1000)) {
            out << "\nauto-off: emission limit of " << cfg::kEmitMaxSeconds << " s reached" << Qt::endl;
            switchEmissionOff(link, out, session);
            needPrompt = true;
        }

        if (needPrompt) {
            out << "> " << Qt::flush;
            needPrompt = false;
        }

        QString line;
        const LineReader::Status status = reader.read(&line, 200);

        if (status == LineReader::Status::Timeout)
            continue;
        if (status == LineReader::Status::Eof) {
            out << Qt::endl;
            break;
        }

        needPrompt = true;

        if (line.isEmpty())
            continue;

        logInput(out, line);
        const QStringList words = line.toLower().split(' ', Qt::SkipEmptyParts);
        const QString name = words.first();

        if (session.emitting
            && (name == "power" || name == "mode" || name == "freq")) {
            out << "refused while emitting: run 'emit off' first" << Qt::endl;
            continue;
        }

        if (name == "quit" || name == "exit")
            break;
        else if (name == "help")
            printHelp(out);
        else if (name == "m" || name == "measure")
            cmdMeasure(link, out, session);
        else if (name == "note")
            cmdNote(out, line);
        else if (name == "cap")
            cmdCap(link, out, session, words);
        else if (name == "dist")
            cmdDist(link, out);
        else if (name == "status")
            cmdStatus(link, out);
        else if (name == "power")
            cmdPower(link, out, words);
        else if (name == "mode")
            cmdMode(link, out, words);
        else if (name == "freq")
            cmdFreq(link, out, words);
        else if (name == "debug")
            cmdDebug(out, words);
        else if (name == "listen")
            cmdListen(link, out, words);
        else if (name == "emit")
            cmdEmit(link, out, words, reader, session);
        else
            out << "unknown command: " << line << " (type 'help')" << Qt::endl;
    }

    int exitCode = 0;

    if (session.emitting) {
        out << "\nswitching emission OFF before exit..." << Qt::endl;
        if (!switchEmissionOff(link, out, session)) {
            out << "WARNING: emission OFF was NOT confirmed. Switch the device off manually!" << Qt::endl;
            exitCode = 5;
        }
    }

    if (g_stopRequested && exitCode == 0)
        exitCode = 130;

    return exitCode;
}
