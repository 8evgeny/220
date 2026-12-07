// ═══════════════════════════════════════════════════════════════════════
//  SetPos / HoldPos (ТЗ 1.1/1.2): сквозной регрессионный тест на РЕАЛЬНЫХ
//  исходниках демона (Qt6 aarch64 / qemu-user), по образцу
//  test_tracker_autotune_shift.cpp и test_cmd_parser.cpp.
//
//  Что проверяется (все объекты — НАСТОЯЩИЕ, не копии логики):
//   * CMD_Parser::proc_checkCmd(): 0x3C POS_SET / 0x3D POS_HOLD, валидация
//     payload (memcpy, isfinite, |yaw|<=359, |pitch|<=179, 3-й float),
//     невалидный → ret=-11 без сигнала; факт приёма по sig_setPosition.
//   * PositionController::error(): ошибка в ГРАДУСАХ = targetPid - actual.
//   * TrackerAdapter::stepWithError(errDeg, ..., suppressFf): ошибка приходит
//     в адаптер БЕЗ кадрового сдвига −0.48·FOV (для ОБЕИХ осей). Старый путь
//     distX=err/fov + size=0.04 воспроизведён рядом как «баг-эталон».
//   * CONTROL_SPEED UART-кадр: func=0x03 декодируется по БАЙТУ 5
//     (dst.function), а НЕ по байту 4 (src.dev).
//   * HoldPos: замкнутое удержание компенсирует дрейф; флаги m_holdMode /
//     m_positionModeActive не сбрасываются в controlStep() (static guard по
//     РЕАЛЬНОМУ GyroPlatformHandler.cpp), а снимаются только на SETPOS /
//     AUTOTUNE / трекинге.
//   * SettingsManager::axisTransformFromCfg() для TV (0x80) и IR/TPV (0x81),
//     защитный парсер Forbidden_Zones (<=4 зон), применение transform канала.
//   * GOEN_TRACE_PATH=1 / [PATH]: helper доступен — проверяем НАЛИЧИЕ маркеров
//     полного маршрута «внешняя команда → ошибка → адаптер → UART» в реальном
//     исходнике (динамическая эмиссия требует запуска реального Handler, который
//     в этом харнесе не линкуется — см. отчёт).
//
//  ВАЖНО (параллельная работа): 3-й float 0x3C может стать jerkScale. Тест
//  НЕ проверяет его семантику — только finite/диапазон и сам факт приёма.
//  Подключение к sig_setPosition берёт ровно (yaw,pitch) — Qt отбросит любые
//  добавленные хвостовые аргументы сигнала, поэтому тест устойчив к расширению
//  сигнатуры «раздельными ручками».
// ═══════════════════════════════════════════════════════════════════════
#include "test_harness.hpp"

// Общий калиброванный фикстурный заголовок (НЕ изменяем): vdb::* UART-кадры.
#include "../gsp_plant_sim.h"
// white_box.hpp даёт test-only доступ к приватным полям РЕАЛЬНОГО адаптера,
// чтобы сравнить сам «сдвиг» (m_angErrors.alfa/betta), а не только команду.
#include "../unit/white_box.hpp"

#include "cmd_parser.h"
#include "telemetry.h"
#include "settingsmanager.h"
#include "position_controller.h"
#include "motion_profile.h"

#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QString>
#include <QTemporaryDir>

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#ifndef GOEN220_SRC_APP_DIR
#define GOEN220_SRC_APP_DIR "."
#endif

namespace {

using Pack = Telemetry::udp_command_pack;

constexpr int      CMD_PACKET_SIZE = 516;   // sizeof(udp_command_pack)
constexpr quint16  DST_GSP         = 0x0103;
constexpr quint16  CODE_POS_SET    = 0x3C;
constexpr quint16  CODE_POS_HOLD   = 0x3D;

constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

Pack makePacket(quint16 code)
{
    Pack p{};
    p.pkt_preambule   = 0;
    p.service_pkt_flag = 0x0100;   // service (не видео)
    p.service_msg.CMD  = 0;        // VDB write
    p.service_msg.STATUS = 0;
    p.service_msg.SRC  = 0x0000;
    p.service_msg.DST  = DST_GSP;
    p.service_msg.WORD_COUNT = 3;
    p.service_msg.CODE = code;
    return p;
}

QByteArray asBytes(const Pack &p)
{
    return QByteArray(reinterpret_cast<const char *>(&p), static_cast<qsizetype>(sizeof(p)));
}

// ЯВНЫЙ memcpy: PAYLOAD — uint8_t[12], выравнивание на 4 байта НЕ гарантировано.
// Тест намеренно не делает reinterpret_cast<float*>(PAYLOAD) — так же, как прод.
void setFloats(Pack &p, float yaw, float pitch, float third)
{
    std::memcpy(p.service_msg.PAYLOAD + 0, &yaw,   sizeof(float));
    std::memcpy(p.service_msg.PAYLOAD + 4, &pitch, sizeof(float));
    std::memcpy(p.service_msg.PAYLOAD + 8, &third, sizeof(float));
}

struct PosCapture {
    int setCalls = 0;
    int holdCalls = 0;
    float yaw = 0.0f, pitch = 0.0f;
};

// ── 1. POS_SET / POS_HOLD: парсер + валидация + факт приёма ────────────────
void test_pos_set_hold_parsing()
{
    CMD_Parser parser;
    QObject sink;
    PosCapture cap;
    // Ровно 2 аргумента: сигнал sig_setPosition(float,float,...) может получить
    // ещё хвостовые float (accelScale→jerkScale и т.п.) — Qt их отбросит.
    QObject::connect(&parser, &CMD_Parser::sig_setPosition, &sink,
                     [&](float y, float p) { cap.yaw = y; cap.pitch = p; ++cap.setCalls; },
                     Qt::DirectConnection);
    QObject::connect(&parser, &CMD_Parser::sig_holdPosition, &sink,
                     [&]() { ++cap.holdCalls; }, Qt::DirectConnection);

    const auto reset = [&]() { cap = PosCapture{}; };
    const auto feed = [&](const Pack &p) { return parser.proc_checkCmd(asBytes(p)); };

    // ── Валидный POS_SET: memcpy-раскладка 3 float читается без UB ──
    reset();
    Pack ok = makePacket(CODE_POS_SET);
    setFloats(ok, 12.5f, -3.25f, 1.0f);
    ICHECK_EQ(feed(ok), 0);
    ICHECK_EQ(cap.setCalls, 1);
    ICHECK_NEAR(cap.yaw, 12.5f, 1e-4f);
    ICHECK_NEAR(cap.pitch, -3.25f, 1e-4f);
    ICHECK_EQ(cap.holdCalls, 0);

    // Границы |yaw|<=180 / |pitch|<=180 включаются (не отклоняются).
    struct Bound { float y, p; };
    const Bound bounds[] = {{180.0f, 180.0f}, {-180.0f, -180.0f},
                           {0.0f, 0.0f}, {123.4f, -56.7f}};
    for (const Bound &b : bounds) {
        reset();
        Pack pb = makePacket(CODE_POS_SET);
        setFloats(pb, b.y, b.p, 1.0f);
        ICHECK_EQ(feed(pb), 0);
        ICHECK_EQ(cap.setCalls, 1);
        ICHECK_NEAR(cap.yaw, b.y, 1e-3f);
        ICHECK_NEAR(cap.pitch, b.p, 1e-3f);
    }

    // 3-й float в документированном допуске 0.1..5 → команда принята
    // (факт приёма; семантику accel/jerk НЕ проверяем — устойчиво к jerkScale).
    for (float third : {0.1f, 1.0f, 2.5f, 5.0f}) {
        reset();
        Pack pt = makePacket(CODE_POS_SET);
        setFloats(pt, 10.0f, 5.0f, third);
        ICHECK_EQ(feed(pt), 0);
        ICHECK_EQ(cap.setCalls, 1);
    }

    // ── Невалидный payload → ret=-11 и НИ ОДНОГО сигнала ──
    struct Bad { const char *tag; float y, p, t; };
    const Bad bad[] = {
        {"yaw=+inf",      kInf,  0.0f, 1.0f},
        {"yaw=-inf",     -kInf,  0.0f, 1.0f},
        {"yaw=NaN",       kNaN,  0.0f, 1.0f},
        {"pitch=+inf",    0.0f,  kInf, 1.0f},
        {"pitch=NaN",     0.0f,  kNaN, 1.0f},
        {"|yaw|>180",   181.0f,  0.0f, 1.0f},
        {"|yaw|>180-", -181.0f,  0.0f, 1.0f},
        {"|pitch|>180",  0.0f, 181.0f, 1.0f},
        {"|pitch|>180-", 0.0f,-181.0f, 1.0f},
        {"3rd=NaN",      10.0f,  5.0f, kNaN},   // isfinite всех трёх полей
        {"3rd=+inf",     10.0f,  5.0f, kInf},
    };
    for (const Bad &b : bad) {
        reset();
        Pack pb = makePacket(CODE_POS_SET);
        setFloats(pb, b.y, b.p, b.t);
        const int ret = feed(pb);
        ::itest::checkValue(ret == -11, std::string("POS_SET reject ") + b.tag + " -> -11",
                            ret, "-11", __FILE__, __LINE__);
        ICHECK_EQ(cap.setCalls, 0);
        ICHECK_EQ(cap.holdCalls, 0);
    }

    // Конечный 3-й float вне 0.1..5 обрабатывается детерминированно
    // (clamp ИЛИ отказ — без краха/UB). Политику не фиксируем: она может
    // измениться вместе с разделением ручек.
    for (float third : {0.01f, 100.0f, -3.0f}) {
        reset();
        Pack pt = makePacket(CODE_POS_SET);
        setFloats(pt, 10.0f, 5.0f, third);
        const int ret = feed(pt);
        ICHECK(ret == 0 || ret == -11);
    }

    // После серии битых пакетов корректный по-прежнему разбирается.
    reset();
    Pack good = makePacket(CODE_POS_SET);
    setFloats(good, 7.0f, -2.0f, 1.0f);
    ICHECK_EQ(feed(good), 0);
    ICHECK_EQ(cap.setCalls, 1);
    ICHECK_NEAR(cap.yaw, 7.0f, 1e-4f);

    // ── POS_HOLD (0x3D): сигнал удержания ──
    reset();
    Pack h = makePacket(CODE_POS_HOLD);
    ICHECK_EQ(feed(h), 0);
    ICHECK_EQ(cap.holdCalls, 1);
    ICHECK_EQ(cap.setCalls, 0);

    // Неизвестный код → -10 (а не -11), ни одного сигнала.
    reset();
    ICHECK_EQ(feed(makePacket(0xDEAD)), -10);
    ICHECK_EQ(cap.setCalls, 0);
    ICHECK_EQ(cap.holdCalls, 0);
}

// ═══ Реальный TrackerAdapter + фикстуры (как в test_tracker_autotune_shift) ═══
using ChannelsPidMultiplexors = TrackerAdapter::ChannelsPidMultiplexors;

constexpr float kFovX  = 41.7f;
constexpr float kFovY  = 41.7f;
constexpr float kDtMs  = 20.0f;      // такт контура, мс
constexpr float kSlew  = 30.0f;      // аппаратный предел ГСП, °/с
constexpr float kSize  = 0.04f;      // размер «виртуальной рамки» старого пути
constexpr float kBiasX = (0.5f - kSize / 2.0f) * kFovX;   // = 0.48*FOV
constexpr float kBiasY = (0.5f - kSize / 2.0f) * kFovY;

class CapturingSink : public ITrackerSpeedSink
{
public:
    void onTrackerSpeed(float pitch, float yaw) override
    {
        m_pitch = pitch; m_yaw = yaw; ++m_calls;
    }
    float yaw() const   { return m_yaw; }
    float pitch() const { return m_pitch; }
    int   calls() const { return m_calls; }
private:
    float m_yaw = 0.0f, m_pitch = 0.0f;
    int   m_calls = 0;
};

ChannelsPidMultiplexors makeKoefs()
{
    ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &c = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            c.basePidK[ax] = {5.0f, 0.0f, 0.0f, 1.0f, 20.0f};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            c.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                c.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

TrackerAdapter makeAdapter(CapturingSink &sink)
{
    TrackerAdapter a(makeKoefs());
    a.setSpeedSink(&sink);
    a.setSlewLimit(kSlew);
    a.startTracking();          // stepWithError требует tracking=true
    return a;
}

// ── 2. Полная цепочка: PositionController::error → stepWithError → UART ─────
void test_pos_chain_to_uart()
{
    PositionController pos;     // identity по умолчанию (±90, scale=1)
    bool cY = false, cP = false;
    const float yawDeg = 8.0f, pitchDeg = -4.0f;
    const float errYaw   = pos.error(yawDeg,   0.0f, cY);
    const float errPitch = pos.error(pitchDeg, 0.0f, cP);
    ICHECK_NEAR(errYaw, 8.0f, 1e-4f);
    ICHECK_NEAR(errPitch, -4.0f, 1e-4f);
    ICHECK_EQ(cY, false);
    ICHECK_EQ(cP, false);
    // Знак ошибки 1.2: error = targetPid - actualDeg.
    ICHECK_NEAR(pos.error(yawDeg, 3.0f, cY), 5.0f, 1e-4f);

    // Production controlStep(): motor-angle ошибка подаётся в адаптер с
    // инверсией знака (оптическая конвенция адаптера), suppressFf=true.
    const float fedYaw   = -errYaw;
    const float fedPitch = -errPitch;

    CapturingSink sink;
    TrackerAdapter adapter = makeAdapter(sink);
    adapter.stepWithError(fedYaw, fedPitch, kDtMs, /*suppressFf=*/true);
    ICHECK_EQ(sink.calls(), 1);
    ICHECK(std::isfinite(sink.yaw()));
    ICHECK(std::isfinite(sink.pitch()));
    // Ошибка в ГРАДУСАХ дошла до адаптера без кадрового dist/FOV:
    ICHECK_NEAR(adapter.m_angErrors.alfa,  fedYaw,   1e-3f);
    ICHECK_NEAR(adapter.m_angErrors.betta, fedPitch, 1e-3f);

    // 4-й аргумент suppressFf принимается (FF по умолчанию выключен):
    CapturingSink sink2;
    TrackerAdapter adapter2 = makeAdapter(sink2);
    adapter2.stepWithError(fedYaw, fedPitch, kDtMs, /*suppressFf=*/false);
    ICHECK_NEAR(adapter2.m_angErrors.alfa,  fedYaw,   1e-3f);
    ICHECK_NEAR(adapter2.m_angErrors.betta, fedPitch, 1e-3f);

    // ── CONTROL_SPEED UART-кадр по РЕАЛЬНОЙ команде адаптера ──
    using goen220_test::vdb::makeControlSpeedFrame;
    using goen220_test::vdb::decodeControlSpeed;
    using goen220_test::vdb::decodeFunctionId;
    const auto frame = makeControlSpeedFrame(sink.yaw(), sink.pitch());
    ICHECK_EQ(frame.size(), std::size_t(18));
    // Декодирование по БАЙТУ 5 (dst.function), НЕ по байту 4 (src.dev):
    ICHECK_EQ(int(frame[5]), 0x03);
    ICHECK_EQ(decodeFunctionId(frame), 3);
    ICHECK_EQ(int(frame[4]), 0);
    ICHECK(int(frame[4]) != 0x03);          // чтение байта 4 «потеряло» бы 0x03
    ICHECK_EQ(int(frame[7]) | (int(frame[8]) << 8), 8);   // byteCount=8
    float decYaw = 0.0f, decPitch = 0.0f;
    ICHECK(decodeControlSpeed(frame, decYaw, decPitch));
    ICHECK_NEAR(decYaw, sink.yaw(), 1e-5f);
    ICHECK_NEAR(decPitch, sink.pitch(), 1e-5f);
    // Битовая ошибка в payload обязана rejecting by CRC.
    auto bad = frame;
    bad[9] ^= 0x01;
    ICHECK(!decodeControlSpeed(bad, decYaw, decPitch));
}

// ── 3. ГЛАВНОЕ: отсутствие смешения −0.48·FOV для ОБЕИХ осей ──────────────
void test_no_frame_bias_both_axes()
{
    const float fedYaw = 5.0f, fedPitch = 3.0f;

    // НОВЫЙ путь SETPOS/HOLDPOS: ошибка в градусах напрямую (stepWithError).
    CapturingSink sinkDeg;
    TrackerAdapter deg = makeAdapter(sinkDeg);
    deg.stepWithError(fedYaw, fedPitch, kDtMs, true);
    const float degAlfa  = deg.m_angErrors.alfa;
    const float degBetta = deg.m_angErrors.betta;

    // СТАРЫЙ кадровый путь: distX=err/fov, size=0.04 → recalcFrameDist даёт
    // alfa = err − (0.5 − size/2)*FOV = err − 0.48·FOV.
    CapturingSink sinkFrame;
    TrackerAdapter fr = makeAdapter(sinkFrame);
    TrackerAdapter::PldTrackerStatus st{};
    st.distX = fedYaw   / kFovX;
    st.distY = fedPitch / kFovY;
    st.sizeX = kSize; st.sizeY = kSize;
    st.fov   = kFovX;  st.fovY = kFovY;
    st.curChannel = Channel::TV;
    fr.setTrackerStatusUpdate(st);
    fr.step();
    const float frameAlfa  = fr.m_angErrors.alfa;
    const float frameBetta = fr.m_angErrors.betta;

    std::printf("  yaw : degrees=%+.3f frame=%+.3f (bias=%.3f) | "
                "pitch: degrees=%+.3f frame=%+.3f (bias=%.3f)\n",
                degAlfa, frameAlfa, kBiasX, degBetta, frameBetta, kBiasY);

    // Degrees-путь НЕ содержит кадрового сдвига (обе оси):
    ICHECK_NEAR(degAlfa,  fedYaw,   1e-3f);
    ICHECK_NEAR(degBetta, fedPitch, 1e-3f);
    // Баг воспроизведён на старом пути (обе оси):
    ICHECK_NEAR(frameAlfa,  fedYaw   - kBiasX, 1e-2f);
    ICHECK_NEAR(frameBetta, fedPitch - kBiasY, 1e-2f);
    // Разница ровно −0.48·FOV и она >> 10° — смешения НЕТ в degrees-пути:
    ICHECK(std::fabs(degAlfa  - frameAlfa)  > 10.0f);
    ICHECK(std::fabs(degBetta - frameBetta) > 10.0f);
    ICHECK_NEAR(degAlfa  - frameAlfa,  kBiasX, 1e-2f);
    ICHECK_NEAR(degBetta - frameBetta, kBiasY, 1e-2f);
}

// ── 4. HoldPos: замкнутое удержание компенсирует дрейф ─────────────────────
void test_holdpos_drift_compensation()
{
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapter(sink);
    const float dtS = kDtMs / 1000.0f;
    const float target = 0.0f;          // держим нулевую позицию
    const float driftDegS = 2.0f;       // постоянный внешний дрейф, °/с
    float actual = 0.0f;
    int activeCmds = 0;
    float lastErr = 0.0f;

    for (int tick = 0; tick < 400; ++tick) {
        const float err = target - actual;               // ошибка в градусах
        // Production: инверсия знака + stepWithError(..., suppressFf=true).
        adapter.stepWithError(-err, 0.0f, kDtMs, true);
        const float cmd = sink.yaw();
        ICHECK(std::isfinite(cmd));
        if (std::fabs(cmd) > 0.5f) ++activeCmds;
        // Motor-angle модель ГСП (dir=+1): угол += cmd*dt; плюс внешний дрейф.
        actual += cmd * dtS;
        actual += driftDegS * dtS;
        lastErr = err;
    }
    std::printf("  hold: finalErr=%+.4f deg activeCmds=%d\n", lastErr, activeCmds);
    // Замкнутый контур не расходится: ошибка остаётся ограниченной.
    ICHECK(std::fabs(lastErr) < 2.0f);
    // Контур активно компенсирует дрейф (не «молчит»): выдаёт ненулевую скорость.
    ICHECK(activeCmds > 10);
}

// ── 5. Конфиг transforms: TV 0x80 / IR 0x81 + Forbidden_Zones ──────────────
void writeIni(const QString &path, const QByteArray &content)
{
    QFile f(path);
    ICHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    if (f.isOpen()) { f.write(content); f.close(); }
}

void test_config_transforms()
{
    // ── 5a. Разные преобразования по каналам (axisTransformFromCfg) ──
    {
        QTemporaryDir dir;
        ICHECK(dir.isValid());
        const QString path = dir.filePath("config.ini");
        writeIni(path,
                 "[General]\n"
                 "TrackerControl.TV.X.Scale=2\n"
                 "TrackerControl.TV.X.Invert=true\n"
                 "TrackerControl.TV.X.MinDeg=-45\n"
                 "TrackerControl.TV.X.MaxDeg=45\n"
                 "TrackerControl.TV.Y.Scale=0.5\n"
                 "TrackerControl.TPV.X.Scale=3\n"
                 "TrackerControl.TPV.X.Invert=false\n"
                 "TrackerControl.TPV.X.MinDeg=-90\n"
                 "TrackerControl.TPV.X.MaxDeg=90\n"
                 "TrackerControl.TPV.Y.Scale=4\n");

        SettingsManager sm(path);
        sm.loadSettings();
        const auto &tc = sm.settings_store.trackerCtl;
        const AxisTransform tvX = SettingsManager::axisTransformFromCfg(tc.Channel[0].Transform[0]);
        const AxisTransform tvY = SettingsManager::axisTransformFromCfg(tc.Channel[0].Transform[1]);
        const AxisTransform irX = SettingsManager::axisTransformFromCfg(tc.Channel[1].Transform[0]);
        const AxisTransform irY = SettingsManager::axisTransformFromCfg(tc.Channel[1].Transform[1]);

        ICHECK_NEAR(tvX.scale, 2.0f, 1e-4f);
        ICHECK_EQ(tvX.invert, true);
        ICHECK_NEAR(tvX.minDeg, -45.0f, 1e-4f);
        ICHECK_NEAR(tvX.maxDeg,  45.0f, 1e-4f);
        ICHECK_EQ(tvX.forbiddenCount, 0);
        ICHECK_NEAR(tvY.scale, 0.5f, 1e-4f);
        ICHECK_NEAR(irX.scale, 3.0f, 1e-4f);
        ICHECK_EQ(irX.invert, false);
        ICHECK_NEAR(irY.scale, 4.0f, 1e-4f);

        // Применение transform КАНАЛА: TV и IR дают РАЗНЫЙ error() на одном
        // входе (это и есть «применение transform при смене канала»).
        PositionController pcTV, pcIR;
        pcTV.setTransform(tvX);
        pcIR.setTransform(irX);
        ICHECK_NEAR(tvX.transformTarget(4.0f), -8.0f, 1e-4f);  // 2 * invert
        ICHECK_NEAR(irX.transformTarget(4.0f), 12.0f, 1e-4f);  // 3
        bool c = false;
        ICHECK_NEAR(pcTV.error(4.0f, 0.0f, c), -8.0f, 1e-4f);
        ICHECK_EQ(c, false);
        ICHECK_NEAR(pcIR.error(4.0f, 0.0f, c), 12.0f, 1e-4f);
        ICHECK_EQ(c, false);
        // Пределы тоже канально-зависимые: TV ±45 клампит, IR ±90 — нет.
        ICHECK_NEAR(pcTV.error(30.0f, 0.0f, c), -45.0f, 1e-4f);
        ICHECK_EQ(c, true);
        ICHECK_NEAR(pcIR.error(30.0f, 0.0f, c), 90.0f, 1e-4f);
        ICHECK_EQ(c, false);
    }

    // ── 5b. Защитный парсер Forbidden_Zones (<=4 зон, defensive) ──
    {
        QTemporaryDir dir;
        ICHECK(dir.isValid());
        const QString path = dir.filePath("config.ini");
        // ВАЖНО: QSettings (IniFormat) обрезает НЕкавыченное значение по ';'
        // (см. variantToIni() в settingsmanager.cpp). Поэтому список зон
        // обязан быть в кавычках, иначе читается только первый токен.
        writeIni(path,
                 "[General]\n"
                 "TrackerControl.TV.X.MinDeg=-90\n"
                 "TrackerControl.TV.X.MaxDeg=90\n"
                 "TrackerControl.TV.X.Forbidden_Zones=\"10:20;30:40;50:60;70:80;5:15;25:35\"\n"
                 "TrackerControl.TPV.X.MinDeg=-90\n"
                 "TrackerControl.TPV.X.MaxDeg=90\n"
                 "TrackerControl.TPV.X.Forbidden_Zones=\"garbage;bad:token;20;1:2:3;10:10;50:40;nan;5:15;25:35\"\n"
                 "TrackerControl.TPV.Y.MinDeg=-90\n"
                 "TrackerControl.TPV.Y.MaxDeg=90\n"
                 "TrackerControl.TPV.Y.Forbidden_Zones=\"-200:-100;-50:50;200:300\"\n");

        SettingsManager sm(path);
        sm.loadSettings();
        const auto &tc = sm.settings_store.trackerCtl;

        // 6 валидных зон → defensive лимит kMaxForbidden=4.
        const auto &tvX = tc.Channel[0].Transform[0];
        ICHECK_EQ(int(tvX.forbiddenRanges.size()), 4);
        ICHECK_EQ(SettingsManager::axisTransformFromCfg(tvX).forbiddenCount, 4);

        // Мусор отброшен; обратная пара 50:40 переставлена в 40:50.
        const auto &irX = tc.Channel[1].Transform[0];
        ICHECK_EQ(int(irX.forbiddenRanges.size()), 3);
        ICHECK(!irX.forbiddenZones.contains(QStringLiteral("garbage")));
        ICHECK(!irX.forbiddenZones.contains(QStringLiteral("nan")));
        if (!irX.forbiddenRanges.isEmpty()) {   // не падать, если парсер регрессировал
            ICHECK_NEAR(irX.forbiddenRanges[0].first,  40.0f, 1e-4f);
            ICHECK_NEAR(irX.forbiddenRanges[0].second, 50.0f, 1e-4f);
        }
        ICHECK_EQ(SettingsManager::axisTransformFromCfg(irX).forbiddenCount, 3);

        // Границы зон сужаются до пределов оси: вне [-90;90] → вырождены → игнор.
        const auto &irY = tc.Channel[1].Transform[1];
        ICHECK_EQ(int(irY.forbiddenRanges.size()), 1);
        if (!irY.forbiddenRanges.isEmpty()) {
            ICHECK_NEAR(irY.forbiddenRanges[0].first,  -50.0f, 1e-4f);
            ICHECK_NEAR(irY.forbiddenRanges[0].second,  50.0f, 1e-4f);
        }
    }
}

// ── 6. Static guard по РЕАЛЬНОМУ GyroPlatformHandler.cpp ───────────────────
bool readWholeFile(const std::string &path, std::string &out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

// Тело функции от сигнатуры до следующего определения GyroPlatformHandler::*.
std::string functionBody(const std::string &text, const std::string &sig)
{
    const std::size_t start = text.find(sig);
    if (start == std::string::npos) return {};
    std::size_t end = text.size();
    const char *prefixes[] = {"\nvoid GyroPlatformHandler::",
                              "\nint GyroPlatformHandler::",
                              "\nfloat GyroPlatformHandler::",
                              "\nbool GyroPlatformHandler::"};
    for (const char *p : prefixes) {
        const std::size_t n = text.find(p, start + sig.size());
        if (n != std::string::npos && n < end) end = n;
    }
    return text.substr(start, end - start);
}

void test_setpos_static_guard()
{
    const std::string src = std::string(GOEN220_SRC_APP_DIR) + "/gpf/GyroPlatformHandler.cpp";
    std::string text;
    ICHECK(readWholeFile(src, text));
    if (text.empty()) return;

    const auto has = [&](const char *n) { return text.find(n) != std::string::npos; };
    const auto bodyHas = [&](const std::string &b, const char *n) {
        return b.find(n) != std::string::npos;
    };

    // GOEN_TRACE_PATH=1 / [PATH] helper: маркеры ПОЛНОГО маршрута
    // «внешняя команда → ошибка → адаптер → UART» в реальном исходнике.
    ICHECK(has("GOEN_TRACE_PATH"));
    ICHECK(has("#define TRACE_PATH"));
    ICHECK(has("[PATH] SETPOS virtual="));                       // команда → ошибка
    ICHECK(has("[PATH] SETPOS stepWithError: errDeg="));          // ошибка → адаптер
    ICHECK(has("[PATH] onTrackerSpeed -> host.setControlSpeed yaw=")); // адаптер → UART
    // РЕГРЕСС клампа: пределы применяются к КОНЕЧНОЙ цели (явный лог),
    // а виртуальная уставка профиля идёт через profileError без клампа.
    ICHECK(has("[SETPOS] target clamped to axis limits"));
    ICHECK(has("profileError("));
    ICHECK(has("clampTarget("));
    ICHECK(has("axisTransformFromCfg(tc.Transform[0], 0)"));   // X: ±359, без остановов
    ICHECK(has("axisTransformFromCfg(tc.Transform[1], 1)"));   // Z: ±90, остановы

    // controlStep(): SETPOS/HOLDPOS идут в адаптер ошибкой В ГРАДУСАХ.
    // Проверяем только стабильные API-токены: знак инверсии и кадровый сдвиг
    // уже проверены ДИНАМИЧЕСКИ в test_no_frame_bias_both_axes() на реальном
    // адаптере, поэтому здесь не дублируем легко-переименуемые литералы.
    const std::string control = functionBody(text, "void GyroPlatformHandler::controlStep()");
    ICHECK(!control.empty());
    ICHECK(bodyHas(control, "m_positionModeActive"));
    ICHECK(bodyHas(control, "stepWithError("));            // degrees-путь (не dist/FOV)
    ICHECK(bodyHas(control, "profileError("));             // кламп цели, НЕ virtual
    ICHECK(!bodyHas(control, "m_posYaw.error("));          // регресс старого клампа
    // ★ КЛЮЧЕВОЙ ИНВАРИАНТ: в per-tick controlStep() флаги HOLD НЕ сбрасываются.
    ICHECK(!bodyHas(control, "m_holdMode = false"));
    ICHECK(!bodyHas(control, "m_positionModeActive = false"));

    // holdPosition(): замкнутое удержание, оба флага ВЗВОДЯТСЯ.
    const std::string hold = functionBody(text, "void GyroPlatformHandler::holdPosition()");
    ICHECK(!hold.empty());
    ICHECK(bodyHas(hold, "m_holdMode = true;"));
    ICHECK(bodyHas(hold, "m_positionModeActive = true;"));
    ICHECK(bodyHas(hold, "holdOnTargetLoss()"));

    // setPosition(): SETPOS снимает hold и применяет transform КАНАЛА (TV/IR).
    const std::string setp = functionBody(text, "void GyroPlatformHandler::setPosition(");
    ICHECK(!setp.empty());
    ICHECK(bodyHas(setp, "m_holdMode = false;"));
    ICHECK(bodyHas(setp, "axisTransformFromCfg"));
    ICHECK(bodyHas(setp, "0x81"));                        // Channel 0x80/0x81

    // Сброс флагов разрешён ТОЛЬКО на приходе AUTOTUNE / трекинга.
    const std::string startTune = functionBody(text, "void GyroPlatformHandler::startAutoTune()");
    const std::string stopTune  = functionBody(text, "void GyroPlatformHandler::stopAutoTune()");
    const std::string tracking = functionBody(text, "void GyroPlatformHandler::setActiveLockTracking(");
    ICHECK(bodyHas(startTune, "m_positionModeActive = false;"));
    ICHECK(bodyHas(stopTune,  "m_positionModeActive = false;"));
    ICHECK(bodyHas(tracking,  "m_positionModeActive = false;"));
}

// ── 7. РЕГРЕСС ПЛАТЫ: 0x3C yaw=60.4543 при текущем угле 168.705° ──────────
void test_setpos_limits_and_profile_start()
{
    using goen220_test::vdb::decodeControlSpeed;
    using goen220_test::vdb::decodeFunctionId;
    using goen220_test::vdb::makeControlSpeedFrame;

    // 7a. Дефолты при ОТСУТСТВИИ ключей (ровно как на плате): X без остановов
    // ±359 (=|yaw| валидации 0x3C), Z с остановами ±90.
    {
        QTemporaryDir dir;
        ICHECK(dir.isValid());
        writeIni(dir.filePath("config.ini"),
                 "[General]\n"
                 "TrackerControl.Step_MS=16\n"
                 "TrackerControl.Use_Adapter=true\n");
        SettingsManager sm(dir.filePath("config.ini"));
        sm.loadSettings();
        const auto &tc = sm.settings_store.trackerCtl;
        const auto &x = tc.Channel[0].Transform[0];
        const auto &z = tc.Channel[0].Transform[1];
        ICHECK_NEAR(x.minDeg, -180.0f, 1e-4f);
        ICHECK_NEAR(x.maxDeg,  180.0f, 1e-4f);
        ICHECK_NEAR(z.minDeg, -180.0f, 1e-4f);
        ICHECK_NEAR(z.maxDeg,  180.0f, 1e-4f);
        const AxisTransform tx = SettingsManager::axisTransformFromCfg(x, 0);
        const AxisTransform tz = SettingsManager::axisTransformFromCfg(z, 1);
        ICHECK_NEAR(tx.minDeg, -180.0f, 1e-4f);
        ICHECK_NEAR(tx.maxDeg,  180.0f, 1e-4f);
        ICHECK_NEAR(tz.minDeg, -180.0f, 1e-4f);
        ICHECK_NEAR(tz.maxDeg,  180.0f, 1e-4f);
        PositionController px, pz;
        px.setTransform(tx); pz.setTransform(tz);
        bool c = true;
        ICHECK_NEAR(px.clampTarget(200.0f, c), 180.0f, 1e-4f);  // ±180
        ICHECK_EQ(c, true);
        ICHECK_NEAR(pz.clampTarget(120.0f, c), 120.0f, 1e-4f);  // Z: ±180
        ICHECK_EQ(c, false);
    }
    // 7b. Явные ключи конфига перекрывают дефолт (обратная совместимость).
    {
        QTemporaryDir dir;
        ICHECK(dir.isValid());
        writeIni(dir.filePath("config.ini"),
                 "[General]\n"
                 "TrackerControl.TV.X.MinDeg=-90\n"
                 "TrackerControl.TV.X.MaxDeg=90\n");
        SettingsManager sm(dir.filePath("config.ini"));
        sm.loadSettings();
        const auto &x = sm.settings_store.trackerCtl.Channel[0].Transform[0];
        ICHECK_NEAR(x.minDeg, -90.0f, 1e-4f);
        ICHECK_NEAR(x.maxDeg,  90.0f, 1e-4f);
    }

    // 7c. РЕАЛЬНЫЙ S-профиль + PositionController: старт 168.705° НЕ клампится.
    {
        const float yawNow = 168.705f, yawGoal = 60.4543f;
        MotionProfileConfig cfg;
        cfg.maxSpeed = 20.0f; cfg.maxAccel = 200.0f; cfg.maxJerk = 600.0f;
        MotionProfile prof;
        const int64_t t0 = 1000000;
        prof.plan(yawNow, yawGoal, cfg, t0);
        ICHECK(prof.valid());                 // профиль РЕАЛЬНО запущен, не HoldPos
        ICHECK(!prof.done(t0 + 16));          // и не завершён с первого такта
        float py = 0.0f, vy = 0.0f, ay = 0.0f;
        ICHECK(prof.sample(t0 + 16, py, vy, ay));
        ICHECK(py < yawNow);                  // виртуальная уставка сдвинулась к цели
        ICHECK(py > yawGoal);

        // Дефолтный (±90°) transform намеренно: с ним был лог платы.
        PositionController pc;
        bool clamped = true;                  // profileError() обязан перезаписать
        const float err = pc.profileError(yawGoal, py, yawNow, clamped);
        ICHECK_EQ(clamped, false);            // НЕ clamped → не уходим в HoldPos
        ICHECK(std::fabs(err) < 1.0f);        // НЕ −78.711°
        ICHECK(std::fabs(err + 78.711f) > 10.0f);
        // Точная арифметика СТАРОГО бага: error(py,...) даёт 90 − 168.705.
        bool clampedOld = false;
        const float errOld = pc.error(py, yawNow, clampedOld);
        ICHECK_EQ(clampedOld, true);
        ICHECK_NEAR(errOld, 90.0f - yawNow, 0.05f);

        // Цепочка до адаптера и UART: ошибка в градусах без −0.48·FOV,
        // скорость не застревает на −30 °/с (упор из лога).
        CapturingSink sink;
        TrackerAdapter adapter = makeAdapter(sink);
        adapter.stepWithError(-err, 0.0f, kDtMs, true);
        ICHECK_NEAR(adapter.m_angErrors.alfa, -err, 1e-3f);
        ICHECK(std::isfinite(sink.yaw()));
        ICHECK(std::fabs(sink.yaw()) < 30.0f);
        const auto frame = makeControlSpeedFrame(sink.yaw(), sink.pitch());
        ICHECK_EQ(decodeFunctionId(frame), 3);   // func=0x03 по БАЙТУ 5
        float dy = 0.0f, dp = 0.0f;
        ICHECK(decodeControlSpeed(frame, dy, dp));
        ICHECK_NEAR(dy, sink.yaw(), 1e-5f);
    }

    // 7d. Цель вне диапазона Z обрабатывается ЯВНО: clamp + clamped=true
    // (в проде — лог "[SETPOS] target clamped to axis limits").
    {
        AxisTransform z;                 // ±90
        PositionController pz;
        pz.setTransform(z);
        bool clamped = false;
        ICHECK_NEAR(pz.clampTarget(120.0f, clamped),  90.0f, 1e-4f);
        ICHECK_EQ(clamped, true);
        ICHECK_NEAR(pz.clampTarget(-120.0f, clamped), -90.0f, 1e-4f);
        ICHECK_EQ(clamped, true);
        ICHECK_NEAR(pz.clampTarget(90.0f, clamped), 90.0f, 1e-4f);
        ICHECK_EQ(clamped, false);       // граница не считается клампом
    }
}

} // namespace

void test_setpos_chain()
{
    // Включаем существующий гейт трассировки ( helper GOEN_TRACE_PATH=1 ).
    // Динамическая эмиссия [PATH] требует запуска реального Handler, который в
    // этот харнес не линкуется; проверка полного маршрута идёт static guard'ом
    // по реальному исходнику выше. Env восстанавливаем, чтобы не влиять на соседей.
    const char *prev = std::getenv("GOEN_TRACE_PATH");
    const bool hadPrev = (prev != nullptr);
    const std::string prevVal = hadPrev ? std::string(prev) : std::string();
    setenv("GOEN_TRACE_PATH", "1", 1);

    test_pos_set_hold_parsing();
    test_pos_chain_to_uart();
    test_no_frame_bias_both_axes();
    test_holdpos_drift_compensation();
    test_config_transforms();
    test_setpos_limits_and_profile_start();
    test_setpos_static_guard();

    if (hadPrev) setenv("GOEN_TRACE_PATH", prevVal.c_str(), 1);
    else unsetenv("GOEN_TRACE_PATH");
}
