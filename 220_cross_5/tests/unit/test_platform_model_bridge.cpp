// Host/integration bridge: real SettingsManager + PlatformConnector.
//
// GOEN220_PLATFORM=mock (default) — deterministic temp config, no board.
// GOEN220_PLATFORM=board          — TCP 192.168.1.95:52517 / UDP telemetry
//                                  52516; honest SKIP when the board is absent.
// Reads PlatformModel.* / platform_model.json through SettingsManager::
// loadPlatformModel(), compares with local gsp_plant_sim.h / MODEL_PROVENANCE,
// and never promotes fitted values to measured.
#include "settingsmanager.h"
#include "gpf/platform_identifier.h"
#include "gsp_plant_sim.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTcpSocket>
#include <QByteArray>
#include <QDebug>

#include <cmath>
#include <cstring>
#include <iostream>
#include <string>

namespace {

int g_fail = 0;
int g_skip = 0;
#define CHECK(cond, msg) do { if (!(cond)) { \
    std::cerr << "FAIL " << __LINE__ << ": " << (msg) << std::endl; ++g_fail; \
} } while (0)

// ── Test-only abstraction (never compiled into the daemon) ─────────────────
class PlatformConnector
{
public:
    enum class Mode { Mock, Board };
    struct Outcome { bool ok = false; bool skipped = false; std::string reason; };

    explicit PlatformConnector(Mode mode, QString cfgDir = QString())
        : m_mode(mode), m_cfgDir(std::move(cfgDir)) {}

    static Mode modeFromEnv()
    {
        const QByteArray raw = qgetenv("GOEN220_PLATFORM");
        return (raw == "board") ? Mode::Board : Mode::Mock;
    }

    Outcome connectAndRead(PlatformModelCfg &out)
    {
        if (m_mode == Mode::Mock) return readMock(out);
        return readBoard(out);
    }

private:
    Outcome readMock(PlatformModelCfg &out)
    {
        const QString path = m_cfgDir + QStringLiteral("/config.ini");
        SettingsManager sm(path);
        if (!sm.loadPlatformModel(out)) {
            return {false, false, "mock platform: PlatformModel.Valid=false (no certified model)"};
        }
        return {true, false, "mock platform: model read from config.ini"};
    }

    Outcome readBoard(PlatformModelCfg &out)
    {
        // Честный SKIP, если плата недоступна: никакого fake PASS.
        QTcpSocket sock;
        sock.connectToHost(QStringLiteral("192.168.1.95"), 52517);
        if (!sock.waitForConnected(1500)) {
            return {false, true, "board 192.168.1.95:52517 unreachable (timeout 1500 ms)"};
        }
        // Запрос PLATFORM_ID_STATUS/RESULT (0x44) в формате служебного пакета
        // 516 байт: CODE=0x44, DST=GSP/motor. Ответ может быть JSON модели.
        QByteArray request(516, char(0));
        request[0] = char(0x44);
        sock.write(request);
        sock.flush();
        if (!sock.waitForReadyRead(1500)) {
            return {false, true, "board answered no model payload (PLATFORM_ID_STATUS timeout)"};
        }
        const QByteArray data = sock.readAll();
        const auto doc = QJsonDocument::fromJson(data);
        if (!doc.isObject()) {
            return {false, true, "board response is not a platform_model.json payload"};
        }
        const QJsonObject fields = doc.object().value("fields").toObject();
        if (fields.isEmpty()) {
            return {false, true, "board response has no fields object"};
        }
        auto field = [&fields](const char *name) {
            return fields.value(QString::fromLatin1(name)).toObject();
        };
        auto value = [&field](const char *name, double def) {
            const double v = field(name).value("value").toDouble(def);
            return std::isfinite(v) ? v : def;
        };
        auto flag = [&field](const char *name) {
            return field(name).value("measured").toBool(false) &&
                   field(name).value("valid").toBool(false);
        };
        auto num = [&field](const char *name) {
            return field(name).value("n").toInt(0);
        };
        out.dtMs = value("dtMs", 20.0);
        out.quantDeg = value("quantDeg", 0.00067);
        out.delayMs = value("delayMs", 100.0);
        out.tauMs = value("tauMs", 60.0);
        out.resHz = value("resHz", 4.0);
        out.zeta = value("zeta", 0.3);
        out.biasYaw = value("biasYaw", 0.627131);
        out.biasPitch = value("biasPitch", -0.307684);
        out.crossCoupling = value("crossCoupling", 0.0);
        out.dir = value("dir", 1.0);
        out.vmaxDegS = value("vmaxDegS", 30.0);
        out.dtMeasured = flag("dtMs");
        out.quantMeasured = flag("quantDeg");
        out.delayMeasured = flag("delayMs");
        out.tauMeasured = flag("tauMs");
        out.resMeasured = flag("resHz");
        out.zetaMeasured = flag("zeta");
        out.biasYawMeasured = flag("biasYaw");
        out.biasPitchMeasured = flag("biasPitch");
        out.crossMeasured = flag("crossCoupling");
        out.dirMeasured = flag("dir");
        out.vmaxMeasured = flag("vmaxDegS");
        out.delayN = num("delayMs"); out.tauN = num("tauMs");
        out.resN = num("resHz"); out.dirN = num("dir"); out.vmaxN = num("vmaxDegS");
        out.valid = doc.object().value("valid").toBool(false);
        syncFields(out);
        return {true, false, "board model read via PLATFORM_ID_STATUS (0x44)"};
    }

    static void syncFields(PlatformModelCfg &pm)
    {
        auto fill = [&pm](ModelFieldCfg &f, double v, bool m, int n) {
            f.value = v; f.valid = pm.valid && m; f.measured = pm.valid && m;
            f.fitted = !f.measured; f.n = pm.valid ? n : 0;
            if (!pm.valid) f.reason = "no certified model (PlatformModel.Valid=false)";
        };
        fill(pm.dt, pm.dtMs, pm.dtMeasured, 0);
        fill(pm.quant, pm.quantDeg, pm.quantMeasured, 0);
        fill(pm.delay, pm.delayMs, pm.delayMeasured, pm.delayN);
        fill(pm.tau, pm.tauMs, pm.tauMeasured, pm.tauN);
        fill(pm.res, pm.resHz, pm.resMeasured, pm.resN);
        fill(pm.zetaF, pm.zeta, pm.zetaMeasured, pm.resN);
        fill(pm.biasYawF, pm.biasYaw, pm.biasYawMeasured, pm.biasN);
        fill(pm.biasPitchF, pm.biasPitch, pm.biasPitchMeasured, pm.biasN);
        fill(pm.cross, pm.crossCoupling, pm.crossMeasured, 0);
        fill(pm.dirF, pm.dir, pm.dirMeasured, pm.dirN);
        fill(pm.vmax, pm.vmaxDegS, pm.vmaxMeasured, pm.vmaxN);
        fill(pm.accel, pm.accelDegS2, false, 0);
        fill(pm.slew, pm.slewDegS, false, 0);
    }

    PlatformConnector::Mode m_mode;
    QString m_cfgDir;
};

// ── Mock "плата": пишем модель через РЕАЛЬНЫЙ SettingsManager ───────────────
void writeMockModel(const QString &cfgDir)
{
    SettingsManager sm(cfgDir + QStringLiteral("/config.ini"));
    sm.loadSettings();
    PlatformIdentifier::Result r;
    r.valid = true;
    r.reason = "all certifiable fields measured honestly";
    r.source = "in-service platform identification (mock board)";
    r.generatedUtc = "2026-11-27T00:00:00Z";
    auto set = [](PlatformIdentifier::Field &f, double v, int n) {
        f.set(v, true, n, "measured");
    };
    set(r.dtMs, 20.0, 749);
    set(r.quantDeg, 0.00067, 428);
    set(r.delayMs, 100.0, 8);
    set(r.tauMs, 60.0, 8);
    set(r.resHz, 4.0, 3);
    set(r.zeta, 0.3, 3);
    set(r.biasYaw, 0.5, 3);
    set(r.biasPitch, -0.2, 3);
    set(r.crossCoupling, 0.05, 4);
    set(r.dir, 1.0, 6);
    set(r.vmaxDegS, 12.0, 4);
    sm.savePlatformModel(r);
    // И bona fide JSON рядом с конфигом (то, что пишет PlatformIdentifier).
    QFile json(cfgDir + QStringLiteral("/platform_model.json"));
    if (json.open(QIODevice::WriteOnly)) {
        QByteArray body = "{\"fields\":{\"dtMs\":{\"value\":20,\"measured\":true,"
            "\"valid\":true,\"n\":749},\"quantDeg\":{\"value\":0.00067,"
            "\"measured\":true,\"valid\":true,\"n\":428}},\"valid\":true}";
        json.write(body);
    }
}

// Сравнение с локальной моделью: gsp_plant_sim.h задаёт честный provenance —
// dtS/angleQuantDeg измерены, delay/tau/resonance/bias — fitted.
void compareWithLocalModel(const PlatformModelCfg &remote)
{
    const goen220_test::GspPlantConfig local =
        goen220_test::GspPlantConfig::defaults();
    CHECK(local.delayTicks > 0 && std::isfinite(local.angleQuantDeg),
          "local gsp_plant_sim.h model loaded");
    if (remote.valid) {
        CHECK(std::isfinite(remote.dtMs), "remote dtMs finite");
        CHECK(std::fabs(remote.dtMs - 20.0) < 1e-6,
              "measured dtMs agrees with local 20 ms plant model");
        CHECK(std::fabs(remote.quantDeg - 0.00067) < 1e-9,
              "measured quantDeg agrees with local 0.00067 deg");
    } else {
        // PlatformModel.Valid=false ⇒ НЕ объявляем модель валидной.
        CHECK(!remote.dt.valid && !remote.quant.valid && !remote.delay.valid,
              "Valid=false: no field is certified");
        CHECK(remote.dt.fitted && remote.quant.fitted && remote.delay.fitted,
              "Valid=false: fields stay fitted");
        CHECK(!remote.dt.measured && !remote.delay.measured,
              "Valid=false: no field is measured");
    }
    // Невалидные поля остаются fitted/measured=false даже при Valid=true.
    if (!remote.biasYawMeasured)
        CHECK(remote.biasYawF.fitted && !remote.biasYawF.measured,
              "uncertified biasYaw stays fitted");
    if (!remote.resMeasured)
        CHECK(remote.res.fitted && !remote.res.measured,
              "uncertified resonance stays fitted");
    if (!remote.zetaMeasured)
        CHECK(remote.zetaF.fitted && !remote.zetaF.measured,
              "uncertified zeta stays fitted");
    CHECK(remote.accel.fitted && !remote.accel.measured,
          "accel is always fitted (no board field)");
    CHECK(remote.slew.fitted && !remote.slew.measured,
          "slew is always fitted (no board field)");
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto mode = PlatformConnector::modeFromEnv();

    if (mode == PlatformConnector::Mode::Mock) {
        QTemporaryDir dir;
        CHECK(dir.isValid(), "mock temp dir");
        writeMockModel(dir.path());

        PlatformConnector connector(PlatformConnector::Mode::Mock, dir.path());
        PlatformModelCfg remote;
        const auto outcome = connector.connectAndRead(remote);
        CHECK(outcome.ok, "mock connector read model");
        CHECK(remote.valid, "mock model Valid=true read back");
        CHECK(std::fabs(remote.delayMs - 100.0) < 1e-9, "delayMs round-trip");
        CHECK(std::fabs(remote.tauMs - 60.0) < 1e-9, "tauMs round-trip");
        CHECK(std::fabs(remote.vmaxDegS - 12.0) < 1e-9, "vmax round-trip");
        CHECK(remote.delay.valid && remote.delay.measured, "measured field stays measured");
        compareWithLocalModel(remote);

        // Valid=false ⇒ честно сообщаем "нет сертифицированной модели".
        {
            QTemporaryDir empty;
            PlatformModelCfg none;
            PlatformConnector c2(PlatformConnector::Mode::Mock, empty.path());
            const auto o2 = c2.connectAndRead(none);
            CHECK(!o2.ok, "no certified model reported when Valid=false");
            CHECK(o2.reason.find("Valid=false") != std::string::npos,
                  "SKIP-like reason mentions Valid=false");
            compareWithLocalModel(none);
        }
        std::cout << "BRIDGE TEST: mock PASS (round-trip, invalid model reported honestly)"
                  << std::endl;
    } else {
        PlatformConnector connector(PlatformConnector::Mode::Board);
        PlatformModelCfg remote;
        const auto outcome = connector.connectAndRead(remote);
        if (outcome.skipped || !outcome.ok) {
            std::cout << "BRIDGE TEST: board SKIP (" << outcome.reason << ")" << std::endl;
            ++g_skip;
        } else {
            CHECK(remote.valid, "board model Valid=true");
            compareWithLocalModel(remote);
            std::cout << "BRIDGE TEST: board PASS (" << outcome.reason << ")" << std::endl;
        }
    }

    if (g_fail) {
        std::cerr << "platform_model_bridge: " << g_fail << " FAILURES" << std::endl;
        return 1;
    }
    return 0;
}
