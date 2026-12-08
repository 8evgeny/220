// ═══════════════════════════════════════════════════════════════════════════
//  TV budget attribution — diagnostics ONLY (no board, no production change).
//
//  Question: who eats the TV<=80 budget?  2x2x2 factorial:
//    plant      : fitted (gsp_plant_sim.h defaults) vs disclosed in-service
//                 "measured" resonance claim (12.5 Hz, zeta=0.02)
//    feedback   : full closed loop vs feedforward only (error=0, cross=0)
//    telemetry  : q=0.00067 deg [R26] vs ideal q=0 (quantization disabled)
//
//  Model authority: the plant is EXACTLY goen220_test::UartGspEmulator /
//  GspPlantConfig from Software/tests/gsp_plant_sim.h.  No plant number is
//  invented here.  The "measured" variant uses ONLY the already-disclosed
//  in-service claim documented in gsp_sweep_core.h::measuredPlant() and
//  README.md (wn=2*pi*12.5 rad/s, zeta=0.02); it is a disclosure, NOT applied
//  to production.  The controller is the REAL production MotionProfile,
//  PositionController, TrackerAdapter and PIDRegulator compiled AS-IS through
//  the same white-box adapters as cpu_ref.cpp / integration/test_large_move.cpp.
//  Baseline gains are the integration reference Kp=5, Kd=0, C=0.5, ffGain=1
//  (byte-exact match of that test's TABLE, see CPU_REPORT.md).
//
//  Metrics are copied verbatim from cpu_ref.cpp::measure(), which is an exact
//  mirror of integration/test_large_move.cpp:
//    perp     = max |perpendicular deviation from start->finish chord|
//    dZflip   = dZ sign changes (db 0.002 deg) while dX advances
//    over     = max signed overshoot over both axes, whole trajectory
//    finalErr = max |target - last actual| over both axes
//    cmdFlip  = max sign flips of cmd (db 0.05 deg/s) in the 3 s hold
//    TV       = max over axes of sum |delta cmd| over the whole trajectory
//  Thresholds (perp<=0.6, dZflip<=2, over<=1, finalErr<=0.6, cmdFlip<=2,
//  TV<=80) are reported, NEVER changed or tuned.
//
//  Build (from repository root):
//    g++ -std=c++17 -O2 -o /tmp/opencode/tv_diagnostics
//       -ISoftware/src/app/gpf/tracker_adapter -ISoftware/src/app/gpf
//       -ISoftware/tests/unit
//       Software/tests/gpu_sweep/tv_diagnostics.cpp
//       Software/tests/unit/white_box_adapter.cpp
//       Software/tests/unit/white_box_pid.cpp
//       Software/src/app/gpf/motion_profile.cpp
//       Software/src/app/gpf/position_controller.cpp
//  Run: /tmp/opencode/tv_diagnostics --json=/tmp/opencode/tv_diag.json
// ═══════════════════════════════════════════════════════════════════════════
#include "../unit/white_box.hpp"
#include "../gsp_plant_sim.h"
#include "../../src/app/gpf/motion_profile.h"
#include "../../src/app/gpf/position_controller.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using goen220_test::GspPlantConfig;
using goen220_test::UartGspEmulator;
using goen220_test::vdb::decodeControlSpeed;
using goen220_test::vdb::decodeStatus;
using goen220_test::vdb::makeControlSpeedFrame;

// Real production / integration constants (unchanged).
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

// Integration reference gains (production calibration), NOT swept here.
constexpr float    kKp = 5.0f, kKd = 0.0f, kC = 0.5f, kFf = 1.0f;

// Phase buckets: 0 accel, 1 cruise, 2 brake, 3 one_axis_done, 4 hold.
constexpr int kPhases = 5;
const char *const kPhaseNames[kPhases] =
    {"accel", "cruise", "brake", "one_axis_done", "hold"};

// Histogram of |delta cmd|, bin edges as multiples of the MEASURED telemetry
// quantum q=0.00067 deg.  Kp*q = 0.00335 deg/s is one quantum-equivalent
// command step; 15*Kp*q = 0.05 deg/s is the cmdFlip dead band (integration
// comment: "0.05 °/с ≈ 15 квантов × Kp").
constexpr double kHistQ = goen220_test::gsp_board::kAngleQuantDeg;
const double kHistEdges[] = {1.0, 2.0, 5.0, 15.0, 50.0, 150.0};
constexpr int kHistBins = 7; // 0..1q, 1..2q, 2..5q, 5..15q, 15..50q, 50..150q, >150q
const char *const kHistNames[kHistBins] =
    {"0-1q", "1-2q", "2-5q", "5-15q", "15-50q", "50-150q", ">150q"};

struct DiagCfg {
    bool measured = false;   // false = fitted defaults of gsp_plant_sim.h
    bool feedback = true;    // false = feedforward only (error=0, cc=0)
    bool quant    = true;    // false = ideal measurement q=0
};

struct Tick {
    int    tick = 0;
    double ax = 0.0, az = 0.0;      // quantized actual angles
    double cx = 0.0, cz = 0.0;      // commands sent to the plant
    double refX = 0.0, refZ = 0.0;  // virtual target, or hold target
    double vx = 0.0, vz = 0.0;      // profile virtual speed
    double accX = 0.0, accZ = 0.0;  // profile virtual acceleration
    int    phase = 1;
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

TrackerAdapter::ChannelsPidMultiplexors makeKoefs()
{
    TrackerAdapter::ChannelsPidMultiplexors k{};
    for (int ch = 0; ch < int(Channel::channelsCounter); ++ch) {
        auto &one = k.oneChannelK[ch];
        for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
            one.basePidK[ax] = {kKp, 0.0f, kKd, 1.0f, kOutLim};
        for (int f = 0; f < int(FOVType::fovCounter); ++f) {
            one.multiAxisK[f].fovVal = (f == int(FOVType::wide)) ? 60.0f : 1.0f;
            for (int ax = 0; ax < int(Axis::counterAxis); ++ax)
                one.multiAxisK[f].oneAxisPIDFov[ax] = {1.0f, 1.0f, 1.0f, 1.0f};
        }
    }
    return k;
}

static TrackerAdapter makeAdapter(CapturingSink &sink)
{
    TrackerAdapter a(makeKoefs());
    a.setSpeedSink(&sink);
    a.setSlewLimit(kSlew);
    a.startTracking();
    return a;
}

// Exactly the cpu_ref.cpp / integration runCase loop, with two diagnostic
// switches: feedback=0 passes zero error and zero cross-coupling (the adapter
// then produces only the profile feedforward v/G(0), since gains are nullptr
// and Ki=0), quant=0 disables telemetry quantization inside GspPlant.
RunResult runCase(double dx, double dz, const DiagCfg &cfg)
{
    RunResult r;
    r.targetX = dx; r.targetZ = dz;

    MotionProfileConfig pc;
    pc.maxSpeed = static_cast<float>(kVMax);
    pc.maxAccel = static_cast<float>(kAMax);
    pc.maxJerk  = static_cast<float>(kJMax);
    MotionProfile profX, profZ;
    profX.plan(0.0f, static_cast<float>(dx), pc, kT0);
    profZ.plan(0.0f, static_cast<float>(dz), pc, kT0);
    const double commonMs = std::max(profX.durationMs(), profZ.durationMs());
    profX.stretchTo(commonMs);
    profZ.stretchTo(commonMs);

    AxisTransform tx;
    tx.minDeg = -180.0f; tx.maxDeg = 180.0f;
    PositionController posX, posZ;
    posX.setTransform(tx);

    GspPlantConfig plantCfg = GspPlantConfig::defaults();
    plantCfg.dir = +1.0;             // motor-angle SETPOS path (as cpu_ref.cpp)
    plantCfg.crossCoupling = 0.0;
    if (cfg.measured) {
        // ONLY the disclosed in-service claim from gsp_sweep_core.h::measuredPlant()
        // and README.md.  NOT applied to production, no number invented here.
        plantCfg.resonanceWn   = static_cast<float>(2.0 * 3.14159265358979323846 * 12.5);
        plantCfg.resonanceZeta = 0.02f;
    }
    if (!cfg.quant) {
        plantCfg.angleQuantDeg = 0.0;       // ideal measurement q=0
        plantCfg.setQuantizationEnabled(false);
    }
    UartGspEmulator gsp(plantCfg);
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapter(sink);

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
            r.holdTick = tick;
            r.holdX = dx; r.holdZ = dz;
            hold = true;
            gsp.tick();
            float sy = 0.0f, sp = 0.0f, svy = 0.0f, svp = 0.0f;
            decodeStatus(gsp.popTx(), sy, sp, svy, svp);
            measX = sy; measZ = sp;
            Tick t{};
            t.tick = tick; t.hold = true; t.phase = 4;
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
        // Cross-coupling is a feedback term: disabled together with feedback.
        if (cfg.feedback && kC != 0.0f && !hold && !doneX && !doneZ &&
            std::fabs(Dx) > 0.5 && std::fabs(Dz) > 0.5) {
            float e_c = 0.0f, nx = 0.0f, nz = 0.0f;
            if (straightPathLateralError(
                    static_cast<float>(startX), static_cast<float>(startZ),
                    static_cast<float>(profX.target()),
                    static_cast<float>(profZ.target()),
                    static_cast<float>(measX), static_cast<float>(measZ),
                    e_c, nx, nz) && std::fabs(e_c) > 0.05f) {
                ccYaw   = kC * e_c * nx;
                ccPitch = kC * e_c * nz;
            }
        }

        const float errX = cfg.feedback ? -eX : 0.0f;
        const float errZ = cfg.feedback ? -eZ : 0.0f;
        adapter.stepWithError(errX, errZ, static_cast<float>(kDtMs), true,
                              kFf * vy, kFf * vp, nullptr, ccYaw, ccPitch);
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
        t.vx = vx; t.vz = vz; t.accX = accX; t.accZ = accZ;
        t.hold = hold;
        t.doneX = doneX; t.doneZ = doneZ;
        if (hold) t.phase = 4;
        else if (doneX || doneZ) t.phase = 3;
        else {
            const double vmag = std::hypot(vx, vz);
            const double vdotA = vx * accX + vz * accZ;
            if (vmag < 1e-3) t.phase = 1;             // still at rest / jerk onset
            else if (vdotA >  0.05 * vmag) t.phase = 0; // accel
            else if (vdotA < -0.05 * vmag) t.phase = 2; // brake
            else t.phase = 1;                          // cruise
        }
        r.ticks.push_back(t);
        ++r.commands;
    }
    return r;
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

struct TailMetrics { int flipsCmd = 0; double finalErr = 0.0; double overshoot = 0.0; };

TailMetrics tailMetrics(const RunResult &r, bool isX, double target)
{
    TailMetrics m;
    const double dir = (target >= 0.0) ? +1.0 : -1.0;
    std::vector<double> cmds;
    double lastActual = 0.0;
    for (const Tick &t : r.ticks) {
        const double a = isX ? t.ax : t.az;
        const double d = dir * (a - target);
        m.overshoot = std::max(m.overshoot, d);
        if (t.hold) {
            cmds.push_back(isX ? t.cx : t.cz);
            lastActual = a;
        }
    }
    m.finalErr = target - lastActual;
    m.flipsCmd = signFlips(cmds, kCmdFlipDb);
    return m;
}

struct Spiral { double maxDev = 0.0; int dzFlipsMono = 0; };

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
            if (dzLast != 0 && sz != dzLast) { /* total not needed by contract */ }
            dzLast = sz;
        }
        if (ddx * xDir > 0.001 && sz != 0) {
            if (dzLastMono != 0 && sz != dzLastMono) ++s.dzFlipsMono;
            dzLastMono = sz;
        }
    }
    return s;
}

struct AxisPhaseTV {
    double tv[kPhases] = {0.0, 0.0, 0.0, 0.0, 0.0};
};
struct Hist {
    long long n[kHistBins] = {0, 0, 0, 0, 0, 0, 0};
    long long total = 0;
    long long leKpQ = 0;       // |du| <= Kp*q  (one quantum-equivalent cmd step)
    long long leFlipDb = 0;    // |du| <= 0.05 deg/s (cmdFlip dead band)
    double sum = 0.0;
};

// Sum |delta cmd|, attributed to the phase of the CURRENT tick (same sum as
// integration/cpu_ref.cpp::totalVariation, only bucketed additionally).
struct TVDetail { double total = 0.0; AxisPhaseTV phase; Hist hist, histHold; };

TVDetail tvDetail(const RunResult &r, bool isX)
{
    TVDetail d;
    double prev = 0.0;
    bool first = true;
    for (const Tick &t : r.ticks) {
        const double v = isX ? t.cx : t.cz;
        if (!first) {
            const double du = std::fabs(v - prev);
            d.total += du;
            d.phase.tv[t.phase] += du;
            const double inQ = du / kHistQ;
            int b = kHistBins - 1;
            for (int i = 0; i < kHistBins - 1; ++i)
                if (inQ < kHistEdges[i]) { b = i; break; }
            ++d.hist.n[b]; ++d.hist.total; d.hist.sum += du;
            if (du <= kKp * kHistQ) ++d.hist.leKpQ;
            if (du <= kCmdFlipDb) ++d.hist.leFlipDb;
            if (t.hold) {
                ++d.histHold.n[b]; ++d.histHold.total; d.histHold.sum += du;
                if (du <= kKp * kHistQ) ++d.histHold.leKpQ;
                if (du <= kCmdFlipDb) ++d.histHold.leFlipDb;
            }
        }
        prev = v;
        first = false;
    }
    return d;
}

struct CaseMetrics {
    double perp = 0.0;
    int    dzFlips = 0;
    double over = 0.0;
    double finalErr = 0.0;
    int    cmdFlip = 0;
    double tv = 0.0, tvX = 0.0, tvZ = 0.0;
    int    flipX = 0, flipZ = 0;
    double finalX = 0.0, finalZ = 0.0;
    TVDetail detX, detZ;
    bool worstX = true;                  // axis that attains the reported TV
    double phaseWorst[kPhases] = {0.0, 0.0, 0.0, 0.0, 0.0}; // sums to m.tv
    bool pass = false;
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
    m.flipX = tx.flipsCmd; m.flipZ = tz.flipsCmd;
    m.finalX = tx.finalErr; m.finalZ = tz.finalErr;
    m.cmdFlip  = std::max(m.flipX, m.flipZ);
    m.detX = tvDetail(r, true);
    m.detZ = tvDetail(r, false);
    m.tvX = m.detX.total; m.tvZ = m.detZ.total;
    m.tv  = std::max(m.tvX, m.tvZ);
    m.worstX = (m.tvX >= m.tvZ);
    for (int p = 0; p < kPhases; ++p)
        m.phaseWorst[p] = m.worstX ? m.detX.phase.tv[p] : m.detZ.phase.tv[p];
    m.pass = m.perp <= kStraightLim && m.dzFlips <= kMaxFlips &&
             m.over <= kOverLim && m.finalErr <= kFinalLim &&
             m.cmdFlip <= kMaxFlips && m.tv <= kTvLim;
    return m;
}

const double kDx[3] = {+50.0, -60.0, +120.0};
const double kDz[3] = {+20.0, +30.0, -40.0};
const char  *kNames[3] = {"+50/+20", "-60/+30", "+120/-40"};

struct RunDiag {
    DiagCfg cfg;
    CaseMetrics c[3];
};

std::string jsonRun(const RunDiag &rd)
{
    std::ostringstream o;
    o << "{\"plant\":\"" << (rd.cfg.measured ? "measured" : "fitted")
      << "\",\"feedback\":" << (rd.cfg.feedback ? 1 : 0)
      << ",\"quant\":" << (rd.cfg.quant ? 1 : 0) << ",\"cases\":[\n";
    for (int j = 0; j < 3; ++j) {
        const CaseMetrics &m = rd.c[j];
        o << "{\"name\":\"" << kNames[j] << "\",\"perp\":" << m.perp
          << ",\"dZflip\":" << m.dzFlips << ",\"over\":" << m.over
          << ",\"finalErr\":" << m.finalErr << ",\"cmdFlip\":" << m.cmdFlip
          << ",\"tv\":" << m.tv << ",\"tvX\":" << m.tvX << ",\"tvZ\":" << m.tvZ
          << ",\"flipX\":" << m.flipX << ",\"flipZ\":" << m.flipZ
          << ",\"finalX\":" << m.finalX << ",\"finalZ\":" << m.finalZ
          << ",\"pass\":" << (m.pass ? 1 : 0) << ",\"phaseX\":[";
        for (int p = 0; p < kPhases; ++p)
            o << (p ? "," : "") << m.detX.phase.tv[p];
        o << "],\"phaseZ\":[";
        for (int p = 0; p < kPhases; ++p)
            o << (p ? "," : "") << m.detZ.phase.tv[p];
        o << "],\"worstAxis\":\"" << (m.worstX ? "X" : "Z") << "\",\"phaseWorst\":[";
        for (int p = 0; p < kPhases; ++p)
            o << (p ? "," : "") << m.phaseWorst[p];
        o << "],\"hist\":[";
        for (int b = 0; b < kHistBins; ++b)
            o << (b ? "," : "") << m.detX.hist.n[b] + m.detZ.hist.n[b];
        o << "],\"histHold\":[";
        for (int b = 0; b < kHistBins; ++b)
            o << (b ? "," : "") << m.detX.histHold.n[b] + m.detZ.histHold.n[b];
        o << "],\"histStat\":{\"total\":" << m.detX.hist.total + m.detZ.hist.total
          << ",\"leKpQ\":" << m.detX.hist.leKpQ + m.detZ.hist.leKpQ
          << ",\"leFlipDb\":" << m.detX.hist.leFlipDb + m.detZ.hist.leFlipDb
          << ",\"sum\":" << m.detX.hist.sum + m.detZ.hist.sum << "}"
          << ",\"histHoldStat\":{\"total\":" << m.detX.histHold.total + m.detZ.histHold.total
          << ",\"leKpQ\":" << m.detX.histHold.leKpQ + m.detZ.histHold.leKpQ
          << ",\"leFlipDb\":" << m.detX.histHold.leFlipDb + m.detZ.histHold.leFlipDb
          << ",\"sum\":" << m.detX.histHold.sum + m.detZ.histHold.sum << "}"
          << "}" << (j == 2 ? "\n" : ",\n");
    }
    o << "]}";
    return o.str();
}

void usage()
{
    std::puts("usage: tv_diagnostics [--json=/tmp/opencode/tv_diag.json]");
    std::puts("2x2x2 factorial: fitted/measured x feedback on/off x q on/off, 3 moves.");
}

} // namespace

int main(int argc, char **argv)
{
    std::string jsonPath;
    for (int i = 1; i < argc; ++i) {
        const std::string a(argv[i]);
        const std::string p = "--json=";
        if (a.rfind(p, 0) == 0) jsonPath = a.substr(p.size());
        else { usage(); return 2; }
    }

    std::vector<RunDiag> runs;
    for (int plant = 0; plant < 2; ++plant)
        for (int fb = 0; fb < 2; ++fb)
            for (int q = 0; q < 2; ++q) {
                RunDiag rd;
                rd.cfg = DiagCfg{plant != 0, fb != 0, q != 0};
                for (int i = 0; i < 3; ++i)
                    rd.c[i] = measure(runCase(kDx[i], kDz[i], rd.cfg), kDx[i]);
                runs.push_back(rd);
            }

    // Human-readable contribution table (thresholds printed, never changed).
    std::printf("TV BUDGET DIAGNOSTICS — real production loop + gsp_plant_sim.h\n");
    std::printf("baseline Kp=%g Kd=%g C=%g ff=%g | THRESHOLDS perp<=%.1f dZ<=%d "
                "over<=%.1f final<=%.1f flip<=%d TV<=%.0f\n",
                kKp, kKd, kC, kFf, kStraightLim, kMaxFlips, kOverLim,
                kFinalLim, kMaxFlips, kTvLim);
    std::printf("%-9s %-4s %-4s | %8s %8s %8s %8s %8s %8s %6s\n",
                "plant", "fb", "q", "TV", "perp", "dZflip", "over", "final", "cmdFlip", "fails");
    for (const RunDiag &rd : runs) {
        double tv = 0, perp = 0, over = 0, final = 0;
        int dz = 0, flip = 0, pass = 3;
        for (int j = 0; j < 3; ++j) {
            const CaseMetrics &m = rd.c[j];
            tv = std::max(tv, m.tv); perp = std::max(perp, m.perp);
            over = std::max(over, m.over); final = std::max(final, m.finalErr);
            dz = std::max(dz, m.dzFlips); flip = std::max(flip, m.cmdFlip);
            pass -= m.pass ? 1 : 0;
        }
        std::printf("%-9s %-4s %-4s | %8.2f %8.4f %8d %8.4f %8.4f %8d %6d/3\n",
                    rd.cfg.measured ? "measured" : "fitted",
                    rd.cfg.feedback ? "on" : "off", rd.cfg.quant ? "on" : "off",
                    tv, perp, dz, over, final, flip, pass);
    }
    // Phase attribution + |du| histogram for the baseline (fb on, q on).
    for (const RunDiag &rd : runs) {
        if (!rd.cfg.feedback || !rd.cfg.quant) continue;
        std::printf("\nPHASE TV (worst-axis sum |du| by phase) and |du| histogram, plant=%s:\n",
                    rd.cfg.measured ? "measured" : "fitted");
        std::printf("%-10s %9s %9s %9s %4s | %s\n",
                    "case", "X", "Z", "max", "axis", "worst-axis phases: accel/cruise/brake/one_done/hold (sum=max)");
        for (int j = 0; j < 3; ++j) {
            const CaseMetrics &m = rd.c[j];
            std::printf("%-10s %9.2f %9.2f %9.2f %4s |", kNames[j], m.tvX, m.tvZ, m.tv,
                        m.worstX ? "X" : "Z");
            for (int p = 0; p < kPhases; ++p)
                std::printf(" %s=%.2f", kPhaseNames[p], m.phaseWorst[p]);
            std::puts("");
            std::printf("  |du| hist [0-1q,1-2q,2-5q,5-15q,15-50q,50-150q,>150q] (q=%g deg, Kp*q=%g deg/s): ",
                        kHistQ, kKp * kHistQ);
            for (int b = 0; b < kHistBins; ++b)
                std::printf("%lld%s", m.detX.hist.n[b] + m.detZ.hist.n[b],
                            b + 1 == kHistBins ? "\n" : ",");
            std::printf("  |du|<=Kp*q: %lld/%lld (%.1f%%); <=cmdFlipDb(0.05): %lld/%lld (%.1f%%); "
                        "hold-only: %lld steps, <=Kp*q %lld, <=0.05 %lld\n",
                        m.detX.hist.leKpQ + m.detZ.hist.leKpQ,
                        m.detX.hist.total + m.detZ.hist.total,
                        100.0 * double(m.detX.hist.leKpQ + m.detZ.hist.leKpQ) /
                            std::max<long long>(1, m.detX.hist.total + m.detZ.hist.total),
                        m.detX.hist.leFlipDb + m.detZ.hist.leFlipDb,
                        m.detX.hist.total + m.detZ.hist.total,
                        100.0 * double(m.detX.hist.leFlipDb + m.detZ.hist.leFlipDb) /
                            std::max<long long>(1, m.detX.hist.total + m.detZ.hist.total),
                        m.detX.histHold.total + m.detZ.histHold.total,
                        m.detX.histHold.leKpQ + m.detZ.histHold.leKpQ,
                        m.detX.histHold.leFlipDb + m.detZ.histHold.leFlipDb);
        }
    }

    if (!jsonPath.empty()) {
        std::ofstream f(jsonPath);
        if (!f) { std::fprintf(stderr, "cannot write %s\n", jsonPath.c_str()); return 1; }
        f << "{\n  \"model\": \"gsp_plant_sim.h UartGspEmulator + real production sources "
             "(cpu_ref.cpp / integration loop)\",\n"
          << "  \"params\": {\"kp\":" << kKp << ",\"kd\":" << kKd << ",\"c\":" << kC
          << ",\"ff\":" << kFf << "},\n"
          << "  \"quantumDeg\": " << kHistQ << ",\n"
          << "  \"phaseNames\": [";
        for (int p = 0; p < kPhases; ++p)
            f << (p ? "," : "") << "\"" << kPhaseNames[p] << "\"";
        f << "],\n  \"histNames\": [";
        for (int b = 0; b < kHistBins; ++b)
            f << (b ? "," : "") << "\"" << kHistNames[b] << "\"";
        f << "],\n  \"thresholds\": {\"perp\":" << kStraightLim << ",\"dZflip\":" << kMaxFlips
          << ",\"over\":" << kOverLim << ",\"finalErr\":" << kFinalLim
          << ",\"cmdFlip\":" << kMaxFlips << ",\"TV\":" << kTvLim << "},\n"
          << "  \"runs\": [\n";
        for (std::size_t i = 0; i < runs.size(); ++i)
            f << "    " << jsonRun(runs[i])
              << (i + 1 == runs.size() ? "\n" : ",\n");
        f << "  ]\n}\n";
        std::printf("\nJSON written to %s\n", jsonPath.c_str());
    }
    return 0;
}
