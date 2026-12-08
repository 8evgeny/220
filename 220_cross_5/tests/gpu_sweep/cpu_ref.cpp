// ═══════════════════════════════════════════════════════════════════════════
//  HOST CPU REFERENCE SWEEP for the GPU large-move experiment.
//
//  Purpose: independent ground truth for Software/tests/gpu_sweep/*.cu.
//  NO board, NO Qt, NO production/test/QML file is modified: the REAL
//  production sources (MotionProfile, PositionController, TrackerAdapter,
//  PIDRegulator, SlewRateLimiter) are compiled AS-IS and linked into this
//  binary through the existing test-only white-box adapters.  The plant is
//  the same gsp_plant_sim.h UartGspEmulator used by
//  Software/tests/integration/test_large_move.cpp.
//
//  Same three moves: (+50,+20), (-60,+30), (+120,-40) degrees.
//  Same metrics (exact definitions copied from the integration harness):
//    perp    = max perpendicular deviation from the start->finish chord
//    dZflip  = sign flips of dZ (dead band 0.002 deg) while dX is monotone
//    over    = max |tail overshoot| over both axes, whole trajectory
//    finalErr= max |target - last actual| over both axes
//    cmdFlip = max sign flips of cmd (dead band 0.05 deg/s) in the 3 s tail
//    TV      = max over axes of sum |delta cmd| over the whole trajectory
//  Thresholds: perp<=0.6, dZflip<=2, over<=1, finalErr<=0.6,
//              cmdFlip<=2, TV<=80 (units as above).
//
//  Knobs (identical semantics for every candidate):
//    Kp, Kd : base PID coefficients on BOTH axes of TrackerAdapter
//             (config path, gains=nullptr — exactly as in the integration
//             harness; Ki=0, iLim=1, outLim=20).
//    C      : explicit Koren cross-coupling coefficient: ccYaw=C*e_c*nx,
//             ccPitch=C*e_c*nz (same gate as production/integration:
//             !hold && !doneX && !doneZ && |Dx|>0.5 && |Dz|>0.5 && |e_c|>0.05).
//             C=0 disables the correction.  Integration default C=min(0.2*|Kp|,0.5).
//    ffGain : multiplier on the analytical virtual-setpoint speed passed as
//             feedYaw/feedPitch to stepWithError().  ffGain=1 is the production
//             baseline (the adapter itself divides by kPlantVelocityGain=2).
//             ffGain=0 means no profile feedforward at all (the adapter then
//             also does not enter its SETPOS velocity-damping path, because
//             gains=nullptr and the feed is zero).
//
//  Build (from repository root):
//    g++ -std=c++17 -O2 -o /tmp/opencode/cpu_ref
//       -ISoftware/src/app/gpf/tracker_adapter -ISoftware/src/app/gpf -ISoftware/tests/unit
//       Software/tests/gpu_sweep/cpu_ref.cpp
//       Software/tests/unit/white_box_adapter.cpp Software/tests/unit/white_box_pid.cpp
//       Software/src/app/gpf/motion_profile.cpp Software/src/app/gpf/position_controller.cpp
//  Run: /tmp/opencode/cpu_ref [--kp=..] [--kd=..] [--c=..] [--ff=..] [--json=..]
//
//  See SWEEP_SPEC.md in this directory for the shared grid/metric contract.
// ═══════════════════════════════════════════════════════════════════════════
#include "../unit/white_box.hpp"          // private->public, same class definition
#include "../gsp_plant_sim.h"
#include "../../src/app/gpf/motion_profile.h"
#include "../../src/app/gpf/position_controller.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

using goen220_test::GspPlantConfig;
using goen220_test::UartGspEmulator;
using goen220_test::vdb::decodeControlSpeed;
using goen220_test::vdb::decodeStatus;
using goen220_test::vdb::makeControlSpeedFrame;

constexpr int      kDtMs       = 20;
constexpr double   kDtS        = kDtMs / 1000.0;
constexpr float    kSlew       = 30.0f;
constexpr float    kOutLim     = 20.0f;
constexpr double   kVMax       = 20.0;
constexpr double   kAMax       = 200.0;
constexpr double   kJMax       = 600.0;
constexpr int      kTailTicks  = 150;
constexpr int      kMaxTicks   = 2400;
constexpr int64_t  kT0         = 1700000000000LL;
constexpr double   kDzDb       = 0.002;
constexpr double   kCmdFlipDb  = 0.05;
constexpr double   kStraightLim= 0.6;
constexpr int      kMaxFlips   = 2;
constexpr double   kOverLim    = 1.0;
constexpr double   kFinalLim   = 0.6;
constexpr double   kTvLim      = 80.0;

struct Params { float kp = 0.0f, kd = 0.0f, c = 0.0f, ff = 1.0f; };

struct Tick {
    int    tick = 0;
    double ax = 0.0, az = 0.0;      // quantized actual angles
    double cx = 0.0, cz = 0.0;      // commands sent to the plant
    double refX = 0.0, refZ = 0.0;  // virtual target, or hold target
    bool   hold = false;
    bool   doneX = false, doneZ = false;
};

struct RunResult {
    std::vector<Tick> ticks;
    double targetX = 0.0, targetZ = 0.0;
    double holdX = 0.0, holdZ = 0.0;
    int doneX = -1, doneZ = -1, holdTick = -1;
    int commands = 0;
};

class CapturingSink : public ITrackerSpeedSink {
public:
    void onTrackerSpeed(float pitch, float yaw) override
    { m_pitch = pitch; m_yaw = yaw; ++m_calls; }
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    int calls() const { return m_calls; }
private:
    float m_yaw = 0.0f, m_pitch = 0.0f;
    int m_calls = 0;
};

TrackerAdapter::ChannelsPidMultiplexors makeKoefs(float kp, float kd)
{
    TrackerAdapter::ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &one = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            one.basePidK[ax] = {kp, 0.0f, kd, 1.0f, kOutLim};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            one.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                one.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

TrackerAdapter makeAdapterForSweep(CapturingSink &sink, const Params &p);

// Same closed loop as integration/test_large_move.cpp::runCase, with the two
// optional sweep knobs (explicit cross coefficient and feedforward gain).
RunResult runCase(double dx, double dz, const Params &p)
{
    RunResult r;
    r.targetX = dx; r.targetZ = dz;

    MotionProfileConfig cfg;
    cfg.maxSpeed = static_cast<float>(kVMax);
    cfg.maxAccel = static_cast<float>(kAMax);
    cfg.maxJerk  = static_cast<float>(kJMax);
    MotionProfile profX, profZ;
    profX.plan(0.0f, static_cast<float>(dx), cfg, kT0);
    profZ.plan(0.0f, static_cast<float>(dz), cfg, kT0);
    const double commonMs = std::max(profX.durationMs(), profZ.durationMs());
    profX.stretchTo(commonMs);
    profZ.stretchTo(commonMs);

    AxisTransform tx;                // X/course: no stops
    tx.minDeg = -180.0f; tx.maxDeg = 180.0f;
    PositionController posX, posZ;   // Z: default +/-90 deg
    posX.setTransform(tx);

    GspPlantConfig plantCfg = GspPlantConfig::defaults();
    plantCfg.dir = +1.0;             // motor-angle SETPOS path
    plantCfg.crossCoupling = 0.0;
    UartGspEmulator gsp(plantCfg);
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapterForSweep(sink, p);

    double measX = gsp.plant().measuredAngleYaw();
    double measZ = gsp.plant().measuredAnglePitch();
    const double startX = measX, startZ = measZ;
    const double Dx = static_cast<double>(profX.target()) - startX;
    const double Dz = static_cast<double>(profZ.target()) - startZ;

    bool hold = false;
    for (int tick = 0; tick < kMaxTicks; ++tick) {
        const int64_t now = kT0 + static_cast<int64_t>(tick) * kDtMs;
        float vx = 0.0f, vy = 0.0f, vz = 0.0f, vp = 0.0f;
        float accX = 0.0f, accZ = 0.0f;
        profX.sample(now, vx, vy, accX);
        profZ.sample(now, vz, vp, accZ);
        const bool doneX = profX.done(now), doneZ = profZ.done(now);
        if (r.doneX < 0 && doneX) r.doneX = tick;
        if (r.doneZ < 0 && doneZ) r.doneZ = tick;

        if (!hold && doneX && doneZ) {
            // production finishSetPosition(): the 0x3C target is NOT replaced.
            r.holdTick = tick;
            r.holdX = dx; r.holdZ = dz;
            hold = true;
            gsp.tick();
            float sy = 0.0f, sp = 0.0f, svy = 0.0f, svp = 0.0f;
            decodeStatus(gsp.popTx(), sy, sp, svy, svp);
            measX = sy; measZ = sp;
            Tick t{};
            t.tick = tick; t.hold = true;
            t.ax = measX; t.az = measZ;
            t.refX = r.holdX; t.refZ = r.holdZ;
            t.doneX = doneX; t.doneZ = doneZ;
            r.ticks.push_back(t);
            continue;
        }
        if (hold && tick >= r.holdTick + kTailTicks)
            break;

        const float finalX = hold ? static_cast<float>(r.holdX) : static_cast<float>(dx);
        const float finalZ = hold ? static_cast<float>(r.holdZ) : static_cast<float>(dz);
        bool cX = true, cZ = true;
        const float eX = posX.profileError(finalX, vx, static_cast<float>(measX), cX);
        const float eZ = posZ.profileError(finalZ, vz, static_cast<float>(measZ), cZ);

        float ccYaw = 0.0f, ccPitch = 0.0f;
        if (p.c != 0.0f && !hold && !doneX && !doneZ &&
            std::fabs(Dx) > 0.5 && std::fabs(Dz) > 0.5) {
            float e_c = 0.0f, nx = 0.0f, nz = 0.0f;
            if (straightPathLateralError(
                    static_cast<float>(startX), static_cast<float>(startZ),
                    static_cast<float>(profX.target()),
                    static_cast<float>(profZ.target()),
                    static_cast<float>(measX), static_cast<float>(measZ),
                    e_c, nx, nz) && std::fabs(e_c) > 0.05f) {
                ccYaw   = p.c * e_c * nx;
                ccPitch = p.c * e_c * nz;
            }
        }

        // Sign inversion of the motor-angle path, as in controlStep():822.
        adapter.stepWithError(-eX, -eZ, static_cast<float>(kDtMs), true,
                              p.ff * vy, p.ff * vp, nullptr, ccYaw, ccPitch);
        const auto frame = makeControlSpeedFrame(sink.yaw(), sink.pitch());
        float cmdX = 0.0f, cmdZ = 0.0f;
        decodeControlSpeed(frame, cmdX, cmdZ);
        gsp.pushRx(frame);
        gsp.tick();
        float sy = 0.0f, sp = 0.0f, svy = 0.0f, svp = 0.0f;
        decodeStatus(gsp.popTx(), sy, sp, svy, svp);
        measX = sy; measZ = sp;

        Tick t{};
        t.tick = tick;
        t.ax = measX; t.az = measZ;
        t.cx = cmdX; t.cz = cmdZ;
        t.refX = hold ? r.holdX : vx;
        t.refZ = hold ? r.holdZ : vz;
        t.hold = hold;
        t.doneX = doneX; t.doneZ = doneZ;
        r.ticks.push_back(t);
        ++r.commands;
    }
    return r;
}

// Make the adapter with the sweep's Kp/Kd; kept local so the rest of the file
// stays a direct mirror of the integration harness.
TrackerAdapter makeAdapterForSweep(CapturingSink &sink, const Params &p)
{
    TrackerAdapter a(makeKoefs(p.kp, p.kd));
    a.setSpeedSink(&sink);
    a.setSlewLimit(kSlew);
    a.startTracking();
    return a;
}

int signOf(double v, double db)
{ return (v > db) ? +1 : ((v < -db) ? -1 : 0); }

int signFlips(const std::vector<double> &u, double db)
{
    int n = 0, last = 0;
    for (double v : u) {
        const int s = signOf(v, db);
        if (s != 0) {
            if (last != 0 && s != last) ++n;
            last = s;
        }
    }
    return n;
}

struct TailMetrics {
    int flipsCmd = 0;
    double finalErr = 0.0;
    double overshoot = 0.0;
};

TailMetrics tailMetrics(const RunResult &r, bool isX, double target)
{
    TailMetrics m;
    const double dir = (target >= 0.0) ? +1.0 : -1.0;
    std::vector<double> cmds;
    double lastActual = 0.0;
    for (const Tick &t : r.ticks) {
        const double a = isX ? t.ax : t.az;
        const double d = dir * (a - target);
        m.overshoot = std::max(m.overshoot, d);   // WHOLE trajectory (as integration)
        if (t.hold) {
            cmds.push_back(isX ? t.cx : t.cz);
            lastActual = a;
        }
    }
    m.finalErr = target - lastActual;
    m.flipsCmd = signFlips(cmds, kCmdFlipDb);
    return m;
}

// The integration harness reports BOTH dzFlipsTotal and
// dzFlipsWhileXMonotone; the contract uses the monotone one.  We keep them
// separate here so the reported number is unambiguous.
struct Spiral { double maxDev = 0.0; int dzFlipsMono = 0; int dzFlipsTotal = 0; };

Spiral spiralMetrics(const RunResult &r, double dx)
{
    Spiral s;
    const Tick &a = r.ticks.front(), &b = r.ticks.back();
    const double vx = b.ax - a.ax, vz = b.az - a.az;
    const double len = std::hypot(vx, vz);
    const int xDir = (dx >= 0.0) ? +1 : -1;
    int dzLast = 0, dzLastMono = 0;
    for (std::size_t i = 0; i < r.ticks.size(); ++i) {
        const Tick &t = r.ticks[i];
        if (len > 1e-6) {
            const double px = t.ax - a.ax, pz = t.az - a.az;
            s.maxDev = std::max(s.maxDev, std::fabs(px * vz - pz * vx) / len);
        }
        if (i == 0) continue;
        const double ddx = t.ax - r.ticks[i - 1].ax;
        const double ddz = t.az - r.ticks[i - 1].az;
        const int sz = signOf(ddz, kDzDb);
        if (sz != 0) {
            if (dzLast != 0 && sz != dzLast) ++s.dzFlipsTotal;
            dzLast = sz;
        }
        if (ddx * xDir > 0.001 && sz != 0) {
            if (dzLastMono != 0 && sz != dzLastMono) ++s.dzFlipsMono;
            dzLastMono = sz;
        }
    }
    return s;
}

double totalVariation(const RunResult &r, bool isX)
{
    double tv = 0.0;
    double prev = 0.0;
    bool first = true;
    for (const Tick &t : r.ticks) {
        const double v = isX ? t.cx : t.cz;
        if (!first) tv += std::fabs(v - prev);
        prev = v;
        first = false;
    }
    return tv;
}

struct CaseMetrics {
    double perp = 0.0;
    int dzFlips = 0;
    double over = 0.0;
    double finalErr = 0.0;
    int cmdFlip = 0;
    double tv = 0.0;
    bool pass = false;
    double score = 0.0;
};

CaseMetrics measure(const RunResult &r, double dx)
{
    CaseMetrics m;
    const Spiral s = spiralMetrics(r, dx);
    const TailMetrics tx = tailMetrics(r, true,  r.targetX);
    const TailMetrics tz = tailMetrics(r, false, r.targetZ);
    m.perp     = s.maxDev;
    m.dzFlips  = s.dzFlipsMono;
    m.over     = std::max(std::fabs(tx.overshoot), std::fabs(tz.overshoot));
    m.finalErr = std::max(std::fabs(tx.finalErr),  std::fabs(tz.finalErr));
    m.cmdFlip  = std::max(tx.flipsCmd, tz.flipsCmd);
    m.tv       = std::max(totalVariation(r, true), totalVariation(r, false));
    m.pass = m.perp <= kStraightLim && m.dzFlips <= kMaxFlips &&
             m.over <= kOverLim && m.finalErr <= kFinalLim &&
             m.cmdFlip <= kMaxFlips && m.tv <= kTvLim;
    m.score = std::max({m.perp / kStraightLim,
                        double(m.dzFlips) / kMaxFlips,
                        m.over / kOverLim,
                        m.finalErr / kFinalLim,
                        double(m.cmdFlip) / kMaxFlips,
                        m.tv / kTvLim});
    return m;
}

struct Result {
    Params p{};
    CaseMetrics c[3];
    int passes = 0;
    double worstScore = 0.0;
    double sumScore = 0.0;
};

const double kDx[3] = {+50.0, -60.0, +120.0};
const double kDz[3] = {+20.0, +30.0, -40.0};
const char  *kNames[3] = {"+50/+20", "-60/+30", "+120/-40"};

Result evaluate(const Params &p)
{
    Result r{};
    r.p = p;
    for (int i = 0; i < 3; ++i) {
        const RunResult run = runCase(kDx[i], kDz[i], p);
        r.c[i] = measure(run, kDx[i]);
        r.passes += r.c[i].pass ? 1 : 0;
        r.worstScore = std::max(r.worstScore, r.c[i].score);
        r.sumScore += r.c[i].score;
    }
    return r;
}

std::vector<double> parseList(const std::string &s)
{
    std::vector<double> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (item.empty()) continue;
        out.push_back(std::stod(item));
    }
    if (out.empty()) out.push_back(0.0);
    return out;
}

void usage()
{
    std::puts("usage: cpu_ref [--kp=1,2,3] [--kd=0,2,4] [--c=0,0.1,0.5] "
              "[--ff=0.5,1,1.5] [--json=/tmp/opencode/cpu_sweep.json]");
    std::puts("defaults: kp=0.5,1,2,3,5,8 kd=0,2,4,6 c=0,0.05,0.1,0.2,0.5 ff=0.5,1,1.5");
}

void writeJson(const std::string &path, const std::vector<Result> &rs)
{
    std::ofstream f(path);
    if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); return; }
    f << "{\n  \"model\": \"gsp_plant_sim.h UartGspEmulator + real production profile/PID/adapter\",\n"
      << "  \"metrics\": [\"perp\", \"dZflip\", \"over\", \"finalErr\", \"cmdFlip\", \"tv\"],\n"
      << "  \"thresholds\": [0.6, 2, 1, 0.6, 2, 80],\n"
      << "  \"results\": [\n";
    for (std::size_t i = 0; i < rs.size(); ++i) {
        const Result &r = rs[i];
        f << "    {\"kp\":" << r.p.kp << ",\"kd\":" << r.p.kd
          << ",\"c\":" << r.p.c << ",\"ff\":" << r.p.ff
          << ",\"passes\":" << r.passes
          << ",\"score\":" << r.worstScore << ",\"cases\":[\n";
        for (int j = 0; j < 3; ++j) {
            const CaseMetrics &m = r.c[j];
            f << "      {\"name\":\"" << kNames[j] << "\",\"perp\":" << m.perp
              << ",\"dZflip\":" << m.dzFlips << ",\"over\":" << m.over
              << ",\"finalErr\":" << m.finalErr << ",\"cmdFlip\":" << m.cmdFlip
              << ",\"tv\":" << m.tv << ",\"pass\":" << (m.pass ? 1 : 0) << "}"
              << (j == 2 ? "\n" : ",\n");
        }
        f << "    ]}" << (i + 1 == rs.size() ? "\n" : ",\n");
    }
    f << "  ]\n}\n";
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<double> kps = {0.5, 1.0, 2.0, 3.0, 5.0, 8.0};
    std::vector<double> kds = {0.0, 2.0, 4.0, 6.0};
    std::vector<double> cs  = {0.0, 0.05, 0.1, 0.2, 0.5};
    std::vector<double> ffs = {0.5, 1.0, 1.5};
    std::string jsonPath;

    for (int i = 1; i < argc; ++i) {
        const std::string a(argv[i]);
        auto value = [&a](const char *prefix) -> std::string {
            const std::string p(prefix);
            if (a.rfind(p, 0) == 0 && a.size() > p.size() && a[p.size()] == '=')
                return a.substr(p.size() + 1);
            return {};
        };
        if (!value("--kp").empty())   kps = parseList(value("--kp"));
        else if (!value("--kd").empty()) kds = parseList(value("--kd"));
        else if (!value("--c").empty())  cs = parseList(value("--c"));
        else if (!value("--cc").empty()) cs = parseList(value("--cc"));
        else if (!value("--cross").empty()) cs = parseList(value("--cross"));
        else if (!value("--ff").empty()) ffs = parseList(value("--ff"));
        else if (!value("--ffgain").empty()) ffs = parseList(value("--ffgain"));
        else if (!value("--json").empty()) jsonPath = value("--json");
        else { usage(); return 2; }
    }

    const auto t0 = std::chrono::steady_clock::now();
    std::vector<Result> results;
    results.reserve(kps.size() * kds.size() * cs.size() * ffs.size());
    for (double kp : kps)
        for (double kd : kds)
            for (double c : cs)
                for (double ff : ffs)
                    results.push_back(evaluate({float(kp), float(kd), float(c), float(ff)}));
    const auto t1 = std::chrono::steady_clock::now();
    const double secs = std::chrono::duration<double>(t1 - t0).count();

    std::printf("CPU REF SWEEP: %zu kp x %zu kd x %zu c x %zu ff = %zu candidates, "
                "3 moves each, %.3f s (%.0f candidates/s)\n",
                kps.size(), kds.size(), cs.size(), ffs.size(), results.size(),
                secs, secs > 0.0 ? double(results.size()) / secs : 0.0);
    std::printf("THRESHOLDS: perp<=%.1f dZflip<=%d over<=%.1f finalErr<=%.1f "
                "cmdFlip<=%d TV<=%.0f\n",
                kStraightLim, kMaxFlips, kOverLim, kFinalLim, kMaxFlips, kTvLim);

    for (const Result &r : results) {
        std::printf("RESULT kp=%g kd=%g c=%g ff=%g passes=%d/3 score=%.4f |",
                    r.p.kp, r.p.kd, r.p.c, r.p.ff, r.passes, r.worstScore);
        for (int j = 0; j < 3; ++j) {
            const CaseMetrics &m = r.c[j];
            std::printf(" %s: perp=%.4f dZ=%d over=%.4f final=%.4f flip=%d TV=%.2f",
                        kNames[j], m.perp, m.dzFlips, m.over, m.finalErr,
                        m.cmdFlip, m.tv);
        }
        std::puts("");
    }

    std::stable_sort(results.begin(), results.end(),
        [](const Result &a, const Result &b) {
            if (a.passes != b.passes) return a.passes > b.passes;
            if (a.worstScore != b.worstScore) return a.worstScore < b.worstScore;
            if (a.sumScore != b.sumScore) return a.sumScore < b.sumScore;
            return false;
        });
    std::printf("\nTOP-10 (passes desc, worst normalized score asc):\n");
    std::printf("%3s %-22s %6s %9s %9s %5s %9s %9s %6s %9s\n",
                "#", "Kp/Kd/C/ff", "pass", "score", "perp", "dZ", "over",
                "finalErr", "flip", "TV");
    for (std::size_t i = 0; i < std::min<std::size_t>(10, results.size()); ++i) {
        const Result &r = results[i];
        std::ostringstream pp;
        pp << r.p.kp << "/" << r.p.kd << "/" << r.p.c << "/" << r.p.ff;
        // worst per metric over the three moves
        double perp = 0, over = 0, final = 0, tv = 0;
        int dz = 0, flip = 0;
        for (int j = 0; j < 3; ++j) {
            perp  = std::max(perp, r.c[j].perp);
            over  = std::max(over, r.c[j].over);
            final = std::max(final, r.c[j].finalErr);
            tv    = std::max(tv, r.c[j].tv);
            dz    = std::max(dz, r.c[j].dzFlips);
            flip  = std::max(flip, r.c[j].cmdFlip);
        }
        std::printf("%3zu %-22s %6d/3 %9.4f %9.4f %5d %9.4f %9.4f %6d %9.2f\n",
                    i + 1, pp.str().c_str(), r.passes, r.worstScore, perp, dz,
                    over, final, flip, tv);
    }
    if (!jsonPath.empty()) writeJson(jsonPath, results);
    return 0;
}
