#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
lp_profile_export.py — export the LP-optimal command sequence u[k] and turn it
into a POSITION profile for D = 30/50/120 deg diagonals (D1 = D2 = D).

NEW FILE ONLY (Software/tests/gpu_sweep/).  No production / integration / QML /
fixture / threshold edit, no board, no commit.  The calibrated plant, LP,
profile_T() and thresholds are imported VERBATIM from lp_tv_bound.py; the
reference "current profile" metrics are the DIAG_*_REPORT.md numbers already
used by lp_diag_curve.py.  Nothing is re-implemented or retuned here.

What is exported (to /tmp/opencode by default, never into the repository)
-------------------------------------------------------------------------
For every D and plant:

  * u1[k], u2[k]  — LP-optimal RAW commands (deg/s) of stage 2 of the two-stage
                    solver, i.e. exactly the u that L.replay() pushes through
                    the calibrated discrete plant.  Command TV is measured on
                    these samples (same definition as cpu_ref.cpp::totalVariation).
  * y1[k], y2[k]  — "integral of u through the SAME model":
                    y = Theta*u + b from L.build_model(), i.e. the plant angle
                    trajectory (also returned by L.replay()).  This is the
                    natural positional profile to inject as a virtual setpoint.
  * s1[k], s2[k]  — the IDEAL path G0 * integral(u dt), G0 = 2 deg/s per deg/s
                    (measured DC gain, see LP_DIAG_CURVE_REPORT.md §5).  Useful
                    to show the difference between "plant response" and
                    "reference path" — they are NOT the same object.
  * met           — LP replay metrics from L.replay(): perp/over/final/tv/
                    tv1/tv2/flips/mono_bad/lin_err (all thresholds unchanged).

Outputs
-------
  /tmp/opencode/lp_profile_export.json  — full data, arrays included
  /tmp/opencode/lp_profile_export.txt   — flat, whitespace-separated table for
                                          the C++ verification harness:
        D kT N G0
        k u1[k] u2[k] y1[k] y2[k] s1[k] s2[k]  (one line per tick)
    A line starting with '#' is a comment.  The harness reads this file and
    replays the arrays through the REAL cpu_ref.cpp closed loop.

Usage
-----
  python3 Software/tests/gpu_sweep/lp_profile_export.py --emit-harness
  python3 Software/tests/gpu_sweep/lp_profile_export.py --plants fitted \
      --ds 30 50 120 --out /tmp/opencode/lp_profile_export --emit-harness

No PASS is declared: the LP is an ideal open-loop lower bound (no slew, no
PID, no quantisation feedback) and the RK3588 board is unavailable.
"""

import argparse
import json
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lp_tv_bound as L           # verbatim model / solver / thresholds
import lp_diag_curve as CURVE     # verbatim DIAG_*_REPORT.md reference metrics

DS = (30.0, 50.0, 120.0)

# Reproducible verification harness.  It is written to /tmp (NEVER into the
# repo), includes the UNMODIFIED cpu_ref.cpp with main renamed, and therefore
# reuses every real metric and production class of cpu_ref.cpp verbatim.
HARNESS_CPP = r"""// TEMPORARY verification harness (NOT in the repository, no repo file edited).
// Includes the UNMODIFIED Software/tests/gpu_sweep/cpu_ref.cpp with main renamed,
// so every metric (measure/tailMetrics/spiralMetrics/totalVariation) and every
// production class instance is literally the cpu_ref.cpp one.  Only a new
// runCaseLP() injects the exported LP profile instead of MotionProfile.
#define main cpu_ref_original_main
#include "cpu_ref.cpp"
#undef main

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

namespace {

struct LPTable {
    int D = 0, kT = 0, N = 0;
    double G0 = 2.0;
    std::vector<float> u1, u2, y1, y2, s1, s2;
};

std::vector<LPTable> loadTables(const char *path)
{
    std::ifstream f(path);
    if (!f) { std::fprintf(stderr, "cannot open %s\n", path); std::exit(2); }
    std::vector<LPTable> out;
    std::string line;
    LPTable cur;
    bool have = false;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::vector<double> v;
        double x;
        while (ss >> x) v.push_back(x);
        if (v.size() == 4) {                 // header: D kT N G0
            if (have) out.push_back(cur);
            cur = LPTable{};
            cur.D = int(v[0]); cur.kT = int(v[1]); cur.N = int(v[2]);
            cur.G0 = v[3];
            cur.u1.resize(cur.N); cur.u2.resize(cur.N);
            cur.y1.resize(cur.N); cur.y2.resize(cur.N);
            cur.s1.resize(cur.N); cur.s2.resize(cur.N);
            have = true;
        } else if (v.size() == 7) {          // k u1 u2 y1 y2 s1 s2
            int k = int(v[0]);
            if (!have || k < 0 || k >= cur.N) { std::fprintf(stderr, "bad LP row\n"); std::exit(2); }
            cur.u1[k] = float(v[1]); cur.u2[k] = float(v[2]);
            cur.y1[k] = float(v[3]); cur.y2[k] = float(v[4]);
            cur.s1[k] = float(v[5]); cur.s2[k] = float(v[6]);
        }
    }
    if (have) out.push_back(cur);
    return out;
}

// 0 = baseline MotionProfile (cpu_ref.cpp::runCase)
// 1 = LP plant-response position y[k], no feed
// 2 = LP plant-response position y[k], feed = 2*u[k] (G(0)-matched)
// 3 = LP ideal path s[k] = G0*integral(u), feed = 2*u[k]
// 4 = LP plant-response position y[k], feed = u[k] (production scaling)
// 5 = LP plant response PROJECTED on the chord: sigma = (y1+y2)/2 on both axes,
//     feed = 2u (experimental chord projection to repair perp)
enum Mode { BASE = 0, LP_Y = 1, LP_Y_FF2 = 2, LP_S_FF2 = 3,
            LP_Y_FF1 = 4, LP_CHORD = 5 };

const char *modeName(int m)
{
    static const char *n[] = {"BASE(min-jerk)", "LP:y,ff=0",
                              "LP:y,ff=2u", "LP:s,ff=2u", "LP:y,ff=u",
                              "LP:chord,ff=2u"};
    return n[m];
}

RunResult runCaseLP(double dx, double dz, const Params &p, const LPTable &t, int mode)
{
    RunResult r;
    r.targetX = dx; r.targetZ = dz;
    AxisTransform tx; tx.minDeg = -180.0f; tx.maxDeg = 180.0f;
    PositionController posX, posZ;
    posX.setTransform(tx);

    GspPlantConfig plantCfg = GspPlantConfig::defaults();
    plantCfg.dir = +1.0f;
    plantCfg.crossCoupling = 0.0f;
    UartGspEmulator gsp(plantCfg);
    CapturingSink sink;
    TrackerAdapter adapter = makeAdapterForSweep(sink, p);

    double measX = gsp.plant().measuredAngleYaw();
    double measZ = gsp.plant().measuredAnglePitch();
    const double startX = measX, startZ = measZ;
    const double Dx = dx - startX, Dz = dz - startZ;

    bool hold = false;
    for (int tick = 0; tick < t.N; ++tick) {
        const int k = std::min(tick, t.kT);
        float vx, vz, feedX = 0.0f, feedZ = 0.0f;
        if (mode == LP_S_FF2) { vx = t.s1[k]; vz = t.s2[k]; }
        else if (mode == LP_CHORD) {
            vx = 0.5f * (t.y1[k] + t.y2[k]);
            vz = vx;
        } else                { vx = t.y1[k]; vz = t.y2[k]; }
        if (mode == LP_Y_FF2 || mode == LP_S_FF2 || mode == LP_CHORD) {
            feedX = 2.0f * t.u1[k]; feedZ = 2.0f * t.u2[k];
        } else if (mode == LP_Y_FF1) {
            feedX = t.u1[k]; feedZ = t.u2[k];
        }
        const bool doneX = tick >= t.kT, doneZ = tick >= t.kT;
        if (r.doneX < 0 && doneX) r.doneX = tick;
        if (r.doneZ < 0 && doneZ) r.doneZ = tick;

        if (!hold && doneX && doneZ) {
            r.holdTick = tick;
            r.holdX = dx; r.holdZ = dz;
            hold = true;
            gsp.tick();
            float sy, sp, svy, svp;
            decodeStatus(gsp.popTx(), sy, sp, svy, svp);
            measX = sy; measZ = sp;
            Tick tt{}; tt.tick = tick; tt.hold = true;
            tt.ax = measX; tt.az = measZ;
            tt.refX = r.holdX; tt.refZ = r.holdZ;
            tt.doneX = doneX; tt.doneZ = doneZ;
            r.ticks.push_back(tt);
            continue;
        }
        if (hold && tick >= r.holdTick + kTailTicks) break;

        const float finalX = hold ? float(r.holdX) : float(dx);
        const float finalZ = hold ? float(r.holdZ) : float(dz);
        bool cX = true, cZ = true;
        const float eX = posX.profileError(finalX, vx, float(measX), cX);
        const float eZ = posZ.profileError(finalZ, vz, float(measZ), cZ);
        float ccYaw = 0.0f, ccPitch = 0.0f;
        if (p.c != 0.0f && !hold && tick < t.kT &&
            std::fabs(Dx) > 0.5 && std::fabs(Dz) > 0.5) {
            float e_c = 0.0f, nx = 0.0f, nz = 0.0f;
            if (straightPathLateralError(float(startX), float(startZ),
                                         float(dx), float(dz),
                                         float(measX), float(measZ),
                                         e_c, nx, nz) && std::fabs(e_c) > 0.05f) {
                ccYaw = p.c * e_c * nx;
                ccPitch = p.c * e_c * nz;
            }
        }
        adapter.stepWithError(-eX, -eZ, kDtMs, true, feedX, feedZ,
                              nullptr, ccYaw, ccPitch);
        const auto frame = makeControlSpeedFrame(sink.yaw(), sink.pitch());
        float cmdX = 0.0f, cmdZ = 0.0f;
        decodeControlSpeed(frame, cmdX, cmdZ);
        gsp.pushRx(frame);
        gsp.tick();
        float sy, sp, svy, svp;
        decodeStatus(gsp.popTx(), sy, sp, svy, svp);
        measX = sy; measZ = sp;
        Tick tt{}; tt.tick = tick; tt.ax = measX; tt.az = measZ;
        tt.cx = cmdX; tt.cz = cmdZ;
        tt.refX = hold ? r.holdX : vx; tt.refZ = hold ? r.holdZ : vz;
        tt.hold = hold; tt.doneX = doneX; tt.doneZ = doneZ;
        r.ticks.push_back(tt);
        ++r.commands;
    }
    (void)Dx; (void)Dz; (void)startZ;
    return r;
}

} // namespace

int main(int argc, char **argv)
{
    const char *flat = argc > 1 ? argv[1] : "/tmp/opencode/lp_profile_export.txt";
    std::vector<LPTable> tables = loadTables(flat);
    if (tables.empty()) { std::fprintf(stderr, "no LP tables\n"); return 2; }

    const Params sets[] = {{2.0f, 6.0f, 0.0f, 1.0f}, {5.0f, 0.0f, 0.0f, 1.0f},
                           {2.0f, 6.0f, 0.2f, 1.0f}};
    std::printf("LP PROFILE vs CURRENT PROFILE  (cpu_ref.cpp metrics, real production chain)\n");
    std::printf("THRESHOLDS: perp<=%.1f dZflip<=%d over<=%.1f finalErr<=%.1f cmdFlip<=%d TV<=%.0f\n",
                kStraightLim, kMaxFlips, kOverLim, kFinalLim, kMaxFlips, kTvLim);
    for (const Params &p : sets) {
        std::printf("\nParams kp=%g kd=%g c=%g ff=%g\n", p.kp, p.kd, p.c, p.ff);
        for (const LPTable &t : tables) {
            const double D = double(t.D);
            for (int mode = BASE; mode <= LP_CHORD; ++mode) {
                RunResult run = (mode == BASE) ? runCase(D, D, p)
                                               : runCaseLP(D, D, p, t, mode);
                CaseMetrics m = measure(run, D);
                std::printf("D=%3d %-15s TV=%8.3f over=%8.4f final=%8.4f perp=%7.4f "
                            "dZ=%d flip=%d cmdFlip=%d pass=%d ticks=%zu\n",
                            t.D, modeName(mode), m.tv, m.over, m.finalErr, m.perp,
                            m.dzFlips, m.cmdFlip, m.cmdFlip, m.pass ? 1 : 0,
                            run.ticks.size());
            }
        }
    }

    // ── grid scan: does ANY parameter set give a full PASS with LP or BASE? ──
    struct Agg { int passes = 0; double worst = 0, tv = 0, over = 0, final = 0, perp = 0; };
    struct Row { int mode; Params p; Agg a; };
    auto evaluate = [&](int mode, const Params &p) {
        Agg a;
        for (const LPTable &t : tables) {
            RunResult run = (mode == BASE) ? runCase(double(t.D), double(t.D), p)
                                           : runCaseLP(double(t.D), double(t.D), p, t, mode);
            CaseMetrics m = measure(run, double(t.D));
            a.passes += m.pass ? 1 : 0;
            a.worst = std::max(a.worst, m.score);
            a.tv = std::max(a.tv, m.tv);
            a.over = std::max(a.over, m.over);
            a.final = std::max(a.final, m.finalErr);
            a.perp = std::max(a.perp, m.perp);
        }
        return a;
    };
    std::vector<Row> grid;
    for (float kp : {0.5f, 1.0f, 2.0f, 3.0f, 5.0f, 8.0f})
        for (float kd : {0.0f, 2.0f, 4.0f, 6.0f})
            for (float c : {0.0f, 0.05f, 0.2f})
                for (float ff : {0.5f, 1.0f, 1.5f})
                    for (int mode : {int(BASE), int(LP_Y_FF2), int(LP_CHORD)})
                        grid.push_back({mode, {kp, kd, c, ff},
                                        evaluate(mode, {kp, kd, c, ff})});
    std::stable_sort(grid.begin(), grid.end(), [](const Row &x, const Row &y) {
        if (x.a.passes != y.a.passes) return x.a.passes > y.a.passes;
        return x.a.worst < y.a.worst;
    });
    std::printf("\nGRID SCAN %zu combos (3 diagonal moves each)\n", grid.size());
    int fullPass = 0;
    for (const Row &r : grid) if (r.a.passes == 3) ++fullPass;
    std::printf("FULL-PASS (3/3) combos: %d\n", fullPass);
    std::printf("%-15s %-20s %4s %8s %8s %8s %8s %8s\n", "mode", "kp/kd/c/ff",
                "pass", "worst", "TV", "over", "final", "perp");
    for (std::size_t i = 0; i < std::min<std::size_t>(20, grid.size()); ++i) {
        const Row &r = grid[i];
        std::printf("%-15s %5g/%g/%g/%g %4d %8.4f %8.3f %8.4f %8.4f %8.4f\n",
                    modeName(r.mode), r.p.kp, r.p.kd, r.p.c, r.p.ff,
                    r.a.passes, r.a.worst, r.a.tv, r.a.over, r.a.final, r.a.perp);
    }
    return 0;
}
"""
# G(0) measured from the Theta impulse response (LP_DIAG_CURVE_REPORT.md §5).
G0 = 2.0


def two_stage_with_u(D, pname, m, T):
    """Exactly lp_diag_curve.solve_point(), but KEEP u1/u2/T/b of stage 2."""
    kT = int(math.ceil(T / L.DT))
    N = kT + L.TAIL_TICKS
    r1, *_ = L.solve_lp((D, D), pname, m, N, kT, mono=True)
    relaxed = False
    if not r1.success:
        r1, *_ = L.solve_lp((D, D), pname, m, N, kT, mono=False)
        relaxed = True
    if not r1.success:
        return dict(D=D, T=T, kT=kT, N=N, plant=pname, ok=False,
                    status1=int(r1.status), msg1=str(r1.message))
    vstar = float(r1.fun)
    r2, u1, u2, T1, b1, T2, b2, _, _ = L.solve_lp(
        (D, D), pname, m, N, kT, fix_tau=vstar, mono=not relaxed)
    if not r2.success:
        return dict(D=D, T=T, kT=kT, N=N, plant=pname, ok=False,
                    status1=0, status2=int(r2.status), msg2=str(r2.message),
                    Vstar=vstar)
    met = L.replay(u1, u2, pname, (D, D), N, kT, T1, b1, T2, b2)
    # s = ideal gain-scaled integral of u (what an ideal G0-integrator would do)
    s1 = L.DT * G0 * np.cumsum(u1)
    s2 = L.DT * G0 * np.cumsum(u2)
    return dict(D=D, T=T, kT=kT, N=N, plant=pname, ok=True,
                relaxed=relaxed, Vstar=vstar, Vsum=float(r2.fun),
                met={k: v for k, v in met.items() if k not in ("y1", "y2")},
                u1=np.asarray(u1, float), u2=np.asarray(u2, float),
                y1=np.asarray(met["y1"], float), y2=np.asarray(met["y2"], float),
                s1=s1, s2=s2)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--m", type=float, default=0.10)
    ap.add_argument("--ds", type=float, nargs="+", default=list(DS))
    ap.add_argument("--plants", nargs="+", default=["fitted", "measured"])
    ap.add_argument("--out", default="/tmp/opencode/lp_profile_export")
    ap.add_argument("--emit-harness", action="store_true",
                    help="also write the /tmp cpu_ref-derived harness source")
    args = ap.parse_args()

    data = dict(m=args.m, G0=G0, thresholds=dict(perp=L.TH_PERP,
                final=L.TH_FINAL, over=L.TH_OVER, TV=L.TH_TV),
                model=dict(dt=L.DT, delay=L.DELAY, tau=L.PLANTS["fitted"]["tau"],
                           cmd_lim=L.CMD_LIM, tail=L.TAIL_TICKS),
                rows=[], source_current="lp_diag_curve.DIAG (DIAG_*_REPORT.md §3)")
    flat = ["# LP profile export: D kT N G0, then k u1 u2 y1 y2 s1 s2"]

    print("=" * 122)
    print("LP-OPTIMAL PROFILE EXPORT  (model imported verbatim from lp_tv_bound.py)")
    print("=" * 122)
    print(f"{'plant':9s} {'D':>5s} {'T':>7s} {'kT':>4s} {'V*':>8s} {'Vsum':>8s} "
          f"{'TV1':>7s} {'TV2':>7s} {'over':>7s} {'final':>7s} {'perp':>7s} "
          f"{'flip':>6s} {'currTV':>8s} {'currOver':>9s}")
    print("-" * 122)

    for pname in args.plants:
        for D in args.ds:
            p = two_stage_with_u(D, pname, args.m, L.profile_T(D))
            if not p["ok"]:
                print(f"[FAIL] {pname} D={D:.0f}: {p}")
                data["rows"].append({k: v for k, v in p.items()
                                     if not isinstance(v, np.ndarray)})
                continue
            cur = CURVE.DIAG.get(D, {})
            data["rows"].append({
                k: (v.tolist() if isinstance(v, np.ndarray) else v)
                for k, v in p.items()})
            met = p["met"]
            print(f"{pname:9s} {D:5.0f} {p['T']:7.3f} {p['kT']:4d} "
                  f"{p['Vstar']:8.3f} {p['Vsum']:8.3f} {met['tv1']:7.3f} "
                  f"{met['tv2']:7.3f} {met['over']:7.4f} {met['final']:7.4f} "
                  f"{met['perp']:7.4f} {met['flips1']}/{met['flips2']:<4d} "
                  f"{cur.get('TV', float('nan')):8.3f} "
                  f"{cur.get('over', float('nan')):9.4f}")
            if pname == "fitted":
                flat.append(f"{D:g} {p['kT']} {p['N']} {G0:g}")
                for k in range(p["N"]):
                    flat.append(
                        f"{k} {p['u1'][k]:.10g} {p['u2'][k]:.10g} "
                        f"{p['y1'][k]:.10g} {p['y2'][k]:.10g} "
                        f"{p['s1'][k]:.10g} {p['s2'][k]:.10g}")

    if args.emit_harness:
        hp = args.out + "_harness.cpp"
        with open(hp, "w", encoding="utf-8") as fh:
            fh.write(HARNESS_CPP)
        print("HARNESS ->", hp)

    json_path = args.out + ".json"
    txt_path = args.out + ".txt"
    with open(json_path, "w", encoding="utf-8") as fh:
        json.dump(data, fh, indent=2, ensure_ascii=False)
    with open(txt_path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(flat) + "\n")
    print()
    print("JSON ->", json_path)
    print("FLAT ->", txt_path)
    print("NOTE: u is a RAW plant command (deg/s); the production adapter divides")
    print("      profile feed by G(0)=2, applies a 0.35 FF filter, slew and PID,")
    print("      so replaying u verbatim through the closed loop is NOT possible.")
    print("No production PASS is declared. No threshold changed. No commit.")


if __name__ == "__main__":
    main()
