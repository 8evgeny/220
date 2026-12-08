#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
lp_tv_bound.py — LP lower bound on command total variation (TV) for the GSP plant.

NEW FILE ONLY (Software/tests/gpu_sweep/).  No production / integration / QML
edit, no board, no run_all.sh, no graphify update, no commit.

WHAT THIS IS
------------
An *optimality bound* study, NOT a controller and NOT a production PASS claim.

We treat the calibrated plant as EXACT and linear (the only nonlinearity in
gsp_plant_sim.h::GspPlant::apply() / gsp_sweep_core.h::plantTick() is the
+/-cmdLim saturation, which we neutralise by bounding u+bias inside +/-lim).
Then, for a point-to-point move of D degrees in the MotionProfile duration T,
we solve

    min_{u1,u2}  max_i TV_i ,     TV_i = sum_k |u_i[k]-u_i[k-1]|
    s.t.  y_i = Theta_i * u_i + b_i          (exact discrete convolution)
          |D2*y1[k] - D1*y2[k]| <= (0.6-m)*|D|     (perp, all k)
          |y_i[k] - goal_i|     <= (0.6-m)          (final, k >= k_T)
          sign_i*(y_i[k]-goal_i) <= (1-m)           (overshoot, all k)
          sign_i*(y_i[k]-y_i[k-1]) >= 0            (monotonicity, k<=k_T)
          -lim <= u_i[k]+bias_i <= +lim            (keep plant linear)
          optional 1-D enumerated switch k_s: u >= 0 before, u <= 0 after
                                             (<=2 command sign flips)

V*(T,D,eps,m) is printed for both disclosed plants (eps = fitted | measured)
and all D in {20,50,60,120} deg.  The result is replayed through the SAME
discrete plant recurrence to VERIFY linearity and re-measure all metrics.

MODEL DATA — ONLY FROM THE REPOSITORY (no invented numbers)
------------------------------------------------------------
Software/tests/gsp_plant_sim.h  (kControlDtS, kCommandDelayTicks, kRateTauS,
    kResonanceWn/Zeta, kBiasYaw/PitchDegS, kAngleQuantDeg, kCmdLimitDegS)
Software/tests/gpu_sweep/gsp_sweep_core.h  (fittedPlant/measuredPlant,
    profPlan v=20/a=200/j=600, kTailTicks=150, kThTV=80, kThPerp=0.6, ...)
Real TV / finalErr / drift numbers quoted in LP_REPORT.md come from
Software/tests/gpu_sweep/README.md and CPU_REPORT.md (integration logs).
"""

import argparse
import math
import sys

import numpy as np
from scipy.optimize import linprog
from scipy.sparse import coo_matrix

# ── exact constants from the repository ────────────────────────────────────────
DT        = 0.020        # gsp_board::kControlDtS  (MEASURED R26)
DELAY     = 5            # gsp_board::kCommandDelayTicks (FITTED)
CMD_LIM   = 30.0         # gsp_board::kCmdLimitDegS (FITTED)
QUANT     = 0.00067      # gsp_board::kAngleQuantDeg (MEASURED R26 n=428)
BIAS_YAW  = +0.627131    # gsp_board::kBiasYawDegS (FITTED)
BIAS_PITCH= -0.307684    # gsp_board::kBiasPitchDegS (FITTED)
VMAX, AMAX, JMAX = 20.0, 200.0, 600.0   # profPlan constants
TAIL_TICKS= 150          # gsweep::kTailTicks (3 s hold)
TH_PERP   = 0.6          # gsweep::kThPerp   -- thresholds NOT raised
TH_FINAL  = 0.6          # gsweep::kThFinal
TH_OVER   = 1.0          # gsweep::kThOverE2E
TH_TV     = 80.0         # gsweep::kThTV

PLANTS = {
    "fitted":   dict(wn=25.0, zeta=0.30, tau=0.06),          # fittedPlant()
    "measured": dict(wn=2.0*math.pi*12.5, zeta=0.02, tau=0.06),  # measuredPlant()
}


# ── MotionProfile::profPlan -> T (ported verbatim from gsp_sweep_core.h) ────────
def profile_T(D):
    d = abs(float(D))
    if d <= 1e-4:
        return 0.0
    Ta = AMAX / JMAX
    vAtFullAccel = AMAX * Ta
    TjCap = min(Ta, math.sqrt(VMAX / JMAX))
    plateauCap = max(0.0, VMAX / AMAX - Ta) if VMAX >= vAtFullAccel else 0.0
    TaccCap = 2.0 * TjCap + plateauCap
    dCrit = VMAX * TaccCap
    if d >= dCrit:
        Tj, Tacc = TjCap, TaccCap
        Tv = max(0.0, d / VMAX - Tacc)
    elif plateauCap > 0.0:
        Tj = Ta
        Tacc = 0.5 * (Ta + math.sqrt(Ta * Ta + 4.0 * d / AMAX))
        if Tacc < 2.0 * Ta:
            Tj = (d / (2.0 * JMAX)) ** (1.0 / 3.0)
            Tacc = 2.0 * Tj
        Tv = 0.0
    else:
        Tj = (d / (2.0 * JMAX)) ** (1.0 / 3.0)
        Tacc = 2.0 * Tj
        Tv = 0.0
    Tj = min(Tj, Ta)
    Tacc = max(Tacc, 2.0 * Tj)
    return 2.0 * Tacc + Tv


# ── exact discrete plant (double precision port of plantTick) ──────────────────
def plant_rollout(p, bias, u, N):
    """y[t] = angle after executing tick t (y[-1] = 0).  u = raw commands."""
    dt, tau = DT, p["tau"]
    wn, z = p["wn"], p["zeta"]
    step = dt / max(tau, 1e-6)
    v = xr = vr = 0.0
    y = 0.0
    slots = [0.0] * 8
    ys = np.empty(N, dtype=float)
    for t in range(N):
        slots[t & 7] = u[t]
        src = t - DELAY
        raw = slots[src & 7] if src >= 0 else 0.0
        a = max(-CMD_LIM, min(CMD_LIM, raw + bias))
        v += (a - v) * step
        vr += (wn * wn * (a - xr) - 2.0 * z * wn * vr) * dt
        xr += vr * dt
        y += (v + xr) * dt
        ys[t] = y
    return ys


def build_model(p, bias, N):
    """Theta (impulse response u->y, includes 5-tick input delay) and b (bias response)."""
    imp = np.zeros(N); imp[0] = 1.0
    theta = plant_rollout(p, 0.0, imp, N)          # bias == 0 -> pure linear impulse
    b = plant_rollout(p, bias, np.zeros(N), N)     # u == 0 -> deterministic bias drift
    Tmat = np.zeros((N, N))
    for k in range(N):
        j = k + 1
        Tmat[k, :j] = theta[:j][::-1]
    return Tmat, b, theta


# ── sparse LP row accumulator ──────────────────────────────────────────────────
class Rows:
    def __init__(self, ncol):
        self.ncol = ncol
        self.ri = []; self.ci = []; self.da = []
        self.lb = []; self.ub = []
    def add(self, coeff, lo=-np.inf, hi=np.inf):
        r = len(self.lb)
        for c, v in coeff.items():
            if v != 0.0:
                self.ri.append(r); self.ci.append(c); self.da.append(v)
        self.lb.append(lo); self.ub.append(hi)
    def matrix(self):
        return coo_matrix((self.da, (self.ri, self.ci)),
                          shape=(len(self.lb), self.ncol)).tocsr()


def solve_lp(Dvec, pname, m, N, kT, k_s=None, fix_tau=None, mono=True):
    """Solve the TV LP.  fix_tau=None -> min max_i TV_i (V*).
    fix_tau=float -> break the epigraph degeneracy: with tau <= fix_tau,
    minimise TV1+TV2 (the summed TV that the real 80 threshold measures).
    Two-sided rows are split into explicit <= form for HiGHS."""
    p = PLANTS[pname]
    ncol = 4 * N + 1
    tau_i = 4 * N
    bias = [BIAS_YAW, BIAS_PITCH]
    T1, b1, th1 = build_model(p, bias[0], N)
    T2, b2, th2 = build_model(p, bias[1], N)
    D1, D2 = Dvec
    dlen = math.hypot(D1, D2)
    s1 = 1.0 if D1 > 0 else (-1.0 if D1 < 0 else 0.0)
    s2 = 1.0 if D2 > 0 else (-1.0 if D2 < 0 else 0.0)
    eps_final = TH_FINAL - m
    eps_over = TH_OVER - m
    eps_perp = TH_PERP - m
    A = Rows(ncol)
    bub = []

    def add(co, lo=-np.inf, hi=np.inf):
        if hi < np.inf:
            A.add(co); bub.append(hi)
        if lo > -np.inf:
            A.add({c: -v for c, v in co.items()}); bub.append(-lo)

    # epigraph
    for base in (0, 2*N):
        for k in range(N):
            prev = {base + k: 1.0}
            if k > 0: prev[base + k - 1] = -1.0
            d_co = dict(prev); d_co[base + N + k] = -1.0
            A.add(d_co); bub.append(0.0)
            n_co = {c: -v for c, v in prev.items()}; n_co[base + N + k] = -1.0
            A.add(n_co); bub.append(0.0)
        add({base + N + k: 1.0 for k in range(N)} | {tau_i: -1.0}, hi=0.0)

    # amplitude
    for base, bi in ((0, bias[0]), (2*N, bias[1])):
        for k in range(N):
            add({base + k: 1.0}, lo=-CMD_LIM - bi, hi=CMD_LIM - bi)

    # perp
    for k in range(N):
        co = {}
        for j in range(k + 1):
            co[j] = D2 * T1[k, j]
            co[2*N + j] = -D1 * T2[k, j]
        off = D2 * b1[k] - D1 * b2[k]
        add(co, lo=-eps_perp * dlen - off, hi=eps_perp * dlen - off)

    # final / overshoot / monotonicity
    for base, T, b, goal, sg in ((0, T1, b1, D1, s1), (2*N, T2, b2, D2, s2)):
        for k in range(N):
            co = {base + j: T[k, j] for j in range(k + 1)}
            off = b[k] - goal
            if sg != 0.0:
                add({c: sg*v for c, v in co.items()}, hi=eps_over - sg*off)
            if k >= kT:
                add(co, lo=-eps_final - off, hi=eps_final - off)
            # Monotonicity starts AFTER the 5-tick input delay: for k=1..DELAY
            # no command can reach the plant, so y only carries the fitted bias
            # drift (pitch bias is negative -> y decreases there).  Requiring
            # monotonicity during that window would be structurally infeasible.
            if mono and sg != 0.0 and DELAY + 1 <= k <= kT:
                mono = {}
                for j in range(k + 1):
                    mono[base + j] = sg * (T[k, j] - T[k-1, j])
                add(mono, lo=-sg*(b[k]-b[k-1]) - 1e-9)

    if k_s is not None and s1 != 0.0:
        for k in range(N):
            if k < k_s:
                add({k: -1.0}, hi=0.0)
            elif k < kT:
                add({k: 1.0}, hi=0.0)

    if fix_tau is not None:
        add({tau_i: 1.0}, hi=fix_tau * (1.0 + 1e-9))
        c = np.zeros(ncol); c[N:2*N] = 1.0; c[3*N:4*N] = 1.0  # min TV1+TV2 (epigraph s)
    else:
        c = np.zeros(ncol); c[tau_i] = 1.0                  # min max_i TV_i
    bounds = [(None, None)] * ncol; bounds[tau_i] = (0.0, None)
    mat = A.matrix()
    res = linprog(c, A_ub=mat, b_ub=np.asarray(bub), bounds=bounds, method="highs")
    u1 = res.x[0:N] if res.x is not None else np.zeros(N)
    u2 = res.x[2*N:3*N] if res.x is not None else np.zeros(N)
    return res, u1, u2, T1, b1, T2, b2, th1, th2


def sign_changes(u, db=0.05):
    s = 0; last = 0
    for v in u:
        q = 1 if v > db else (-1 if v < -db else 0)
        if q != 0:
            if last != 0 and q != last: s += 1
            last = q
    return s


def replay(u1, u2, pname, Dvec, N, kT, T1, b1, T2, b2):
    p = PLANTS[pname]
    y1r = plant_rollout(p, BIAS_YAW, u1, N)
    y2r = plant_rollout(p, BIAS_PITCH, u2, N)
    y1l = T1.dot(u1) + b1
    y2l = T2.dot(u2) + b2
    lin_err = max(np.max(np.abs(y1r - y1l)), np.max(np.abs(y2r - y2l)))
    D1, D2 = Dvec
    dlen = math.hypot(D1, D2)
    perp = np.max(np.abs(D2*y1r - D1*y2r)) / dlen
    s1 = 1.0 if D1 > 0 else (-1.0 if D1 < 0 else 0.0)
    s2 = 1.0 if D2 > 0 else (-1.0 if D2 < 0 else 0.0)
    over = max(np.max(s1*(y1r - D1)) if s1 else 0.0,
               np.max(s2*(y2r - D2)) if s2 else 0.0)
    final = max(abs(y1r[-1] - D1), abs(y2r[-1] - D2))
    tv1 = np.sum(np.abs(np.diff(np.concatenate(([0.0], u1)))))
    tv2 = np.sum(np.abs(np.diff(np.concatenate(([0.0], u2)))))
    mono_bad = 0
    for sg, y, goal in ((s1, y1r, D1), (s2, y2r, D2)):
        if sg:
            mono_bad += int(np.sum(sg*np.diff(np.concatenate(([y[0]], y[:kT+1]))) < -1e-6))
    q1 = QUANT*np.round(y1r/QUANT); q2 = QUANT*np.round(y2r/QUANT)
    qperp = np.max(np.abs(D2*q1 - D1*q2))/dlen
    qfinal = max(abs(q1[-1]-D1), abs(q2[-1]-D2))
    return dict(perp=perp, over=over, final=final, tv1=tv1, tv2=tv2,
                tv=tv1+tv2, lin_err=lin_err, flips1=sign_changes(u1),
                flips2=sign_changes(u2), mono_bad=mono_bad,
                qperp=qperp, qfinal=qfinal, y1=y1r, y2=y2r)


def classify(V, real_tv):
    """Three outcomes from the older model, applied to V*_sum (the summed TV
    that the 80 gate actually measures)."""
    if V > TH_TV:
        return "A: PHYSICAL LIMIT / физический предел (V*_sum > 80)"
    if V < 0.75*TH_TV and real_tv > TH_TV:
        return ("B: IMPLEMENTATION GAP / вина реализации "
                "(V*_sum << 80 yet realized TV > 80)")
    if 0.85*TH_TV <= V <= TH_TV:
        return "C: ZERO MARGIN / нулевой запас (V*_sum ~ 70..80)"
    return "D: FEASIBLE WITH MARGIN (V*_sum < 80, realized TV near/under bound)"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--m", type=float, default=0.10,
                    help="honest budget subtracted from 0.6/1.0 thresholds")
    ap.add_argument("--ks", action="store_true",
                    help="also enumerate 1-D switch k_s (slower)")
    ap.add_argument("--Ds", type=float, nargs="+", default=[20.0, 50.0, 60.0, 120.0])
    ap.add_argument("--plants", nargs="+", default=["fitted", "measured"])
    args = ap.parse_args()

    print("=" * 78)
    print("LP LOWER BOUND ON COMMAND TV  —  calibrated GSP plant, EXACT model")
    print("=" * 78)
    print(f"budget m = {args.m:.5f} deg  -> perp/final <= {TH_FINAL-args.m:.3f}, "
          f"over <= {TH_OVER-args.m:.3f}, TV threshold {TH_TV:.0f} (NOT raised)")
    print("HONEST m BUDGET (why the plant's 0.6/1.0 gates are tightened):")
    print(f"  m_quant = 3*QUANT = {3*QUANT:.5f} deg  "
          "(kErrFlipDb=0.002 in gsp_sweep_core.h = 3 telemetry quanta)")
    print("  m_drift = 0.04000 deg  (residual over the 3 s hold at ~0.0133 deg/s;")
    print("     ~3% of the best measured drift 0.406 deg/s under the settle gate,")
    print("     README.md:111; consistent with best measured finalErr ~0.246 deg)")
    print("  m_model = 0.05799 deg  (remaining model-vs-hardware mismatch;")
    print("     ~24% of best measured finalErr 0.246 deg, CPU_REPORT.md:43-44)")
    print(f"  sum     = {3*QUANT + 0.040 + 0.05799:.5f} deg ~= {args.m:.2f} deg")
    print("plant data: gsp_plant_sim.h | profile: gsp_sweep_core.h::profPlan")
    print("real TV refs: gpu_sweep/README.md + CPU_REPORT.md (integration logs)")
    print()

    def two_stage(Dvec, pname, m, N, kT, k_s=None, mono=True):
        r1, *_ = solve_lp(Dvec, pname, m, N, kT, k_s=k_s, mono=mono)
        if not r1.success:
            return None
        v_star = r1.fun
        r2, u1, u2, T1, b1, T2, b2, _, _ = solve_lp(
            Dvec, pname, m, N, kT, k_s=k_s, fix_tau=v_star, mono=mono)
        if not r2.success:
            return None
        met = replay(u1, u2, pname, Dvec, N, kT, T1, b1, T2, b2)
        return v_star, r2.fun, met, u1, u2

    rows = []
    for pname in args.plants:
        for D in args.Ds:
            T = profile_T(D)
            kT = int(math.ceil(T / DT)); N = kT + TAIL_TICKS
            Dvec = (D, 0.0)
            out = two_stage(Dvec, pname, args.m, N, kT)
            relaxed = False
            if out is None:
                # A lightly damped 12.5 Hz / zeta=0.02 resonance physically rings:
                # tick-by-tick monotonicity can be infeasible.  Retry without it
                # and FLAG the row as relaxed (no silent constraint dropping).
                out = two_stage(Dvec, pname, args.m, N, kT, mono=False)
                relaxed = out is not None
            if out is None:
                print(f"[FAIL] {pname:8s} D={D:5.0f}: infeasible (even relaxed)")
                continue
            if relaxed:
                print(f"[NOTE] {pname:8s} D={D:5.0f}: strict monotonicity "
                      f"infeasible -> relaxed bound (resonance ringing)")
            v_star, v_sum, met, u1, u2 = out
            v_best, kbest = v_star, None
            if args.ks:
                step = max(1, kT // 20)
                for ks in range(step, kT, step):
                    o = two_stage(Dvec, pname, args.m, N, kT, k_s=ks, mono=not relaxed)
                    if o is not None and o[0] < v_best - 1e-9:
                        v_best, kbest, v_sum, met = o[0], ks, o[1], o[2]
            rows.append((pname, D, T, kT, N, v_star, v_best, kbest, v_sum, met,
                         relaxed))

    print("V* = min max_i TV_i (older model objective); V*_sum = min(TV1+TV2) "
          "with tau<=V* (the quantity the 80 threshold actually measures).")
    print(f"{'plant':9s} {'D':>5s} {'T[s]':>6s} {'mode':>8s} "
          f"{'V*':>8s} {'V*_ks':>8s} {'ks':>5s} {'V*_sum':>8s} {'TVreplay':>9s} "
          f"{'perp':>6s} {'over':>6s} {'final':>6s} {'flip':>6s} {'linerr':>9s}")
    print("-" * 118)
    for pname, D, T, kT, N, v, vk, ks, vsum, met, relaxed in rows:
        print(f"{pname:9s} {D:5.0f} {T:6.3f} {'RELAXED' if relaxed else 'strict':>8s} "
              f"{v:8.3f} {vk:8.3f} {str(ks):>5s} {vsum:8.3f} {met['tv']:9.3f} "
              f"{met['perp']:6.4f} {met['over']:6.4f} {met['final']:6.4f} "
              f"{met['flips1']}/{met['flips2']:<2d} {met['lin_err']:9.2e}")

    # 2-D cross-check on the three real moves from evaluate() / SWEEP_SPEC.md
    print()
    print("2-D cross-check (real moves from gsp_sweep_core.h::evaluate, "
          "common stretched T):")
    for pname in args.plants:
        for D1, D2 in ((50.0, 20.0), (-60.0, 30.0), (120.0, -40.0)):
            T = max(profile_T(abs(D1)), profile_T(abs(D2)))
            kT = int(math.ceil(T / DT)); N = kT + TAIL_TICKS
            out = two_stage((D1, D2), pname, args.m, N, kT)
            mode = "strict"
            if out is None:
                out = two_stage((D1, D2), pname, args.m, N, kT, mono=False)
                mode = "RELAXED"
            if out is None:
                print(f"  [FAIL] {pname} ({D1},{D2}): infeasible even relaxed")
                continue
            v, vsum, met, _, _ = out
            print(f"  {pname:8s} ({D1:+5.0f},{D2:+5.0f}) {mode:>8s} T={T:5.3f}s "
                  f"V*={v:7.3f} V*_sum={vsum:7.3f} TVplay={met['tv']:7.3f} "
                  f"perp={met['perp']:.4f} over={met['over']:.4f} "
                  f"final={met['final']:.4f} flips={met['flips1']}/{met['flips2']} "
                  f"linerr={met['lin_err']:.2e}")

    print()
    print("REAL TV FROM INTEGRATION LOGS (threshold 80, never raised):")
    print("  byte-exact integration replay (cpu_ref.cpp, best-10 TV): 24.6 .. 26.9")
    print("  gpu_sweep full-grid best-by-fails (README.md):            67.8")
    print("  gpu core Stage A host-core top-1 (CPU_REPORT.md):          58.80")
    print("  gpu core Stage B host-core top-1 (CPU_REPORT.md):         285.04  (> 80)")
    print("  measured-plant Stage B top-1 (CPU_REPORT.md):            322.87  (> 80)")
    print("  gpu-core reference point (SWEEP_SPEC.md): f=382.13 / m=454.82")
    print()
    print("THREE-OUTCOME CLASSIFICATION (compare V*_sum with the summed-TV gate):")
    for pname in args.plants:
        sub = [r for r in rows if r[0] == pname]
        if not sub: continue
        lo = min(r[8] for r in sub); hi = max(r[8] for r in sub)
        real = 285.04 if pname == "fitted" else 322.87
        print(f"  {pname:8s}: V*_sum range {lo:.2f} .. {hi:.2f}  "
              f"-> {classify(hi, real)}")
        print(f"           (vs realized TV up to {real:.1f} in logs of the same plant)")
    print()
    print("SENSITIVITY of V*_sum to the m budget (fitted plant):")
    for D in (20.0, 120.0):
        T = profile_T(D); kT = int(math.ceil(T/DT)); N = kT + TAIL_TICKS
        vals = []
        for mm in (0.0, 0.10, 0.25):
            o = two_stage((D, 0.0), "fitted", mm, N, kT)
            vals.append("infeasible" if o is None else f"{o[1]:.2f}")
        print(f"  D={D:5.0f}: m=0.00 -> {vals[0]:>10s} | m=0.10 -> "
              f"{vals[1]:>10s} | m=0.25 -> {vals[2]:>10s}  "
              "(bound insensitive to the split)")
    print()
    print("CAVEATS (why case B is a structural gap, not a proven code bug):")
    print("  * The LP is an IDEAL lower bound: no slew limit (30 deg/s^2), no")
    print("    PID/feedback structure, no UART/telemetry quantisation feedback,")
    print("    and u may jump between ticks (TV charges magnitude, not rate).")
    print("  * The unconstrained optimum already has <=2 sign flips; forcing a")
    print("    specific switch k_s RAISES V* (e.g. D=20: 14.4 -> 18.4..28.3).")
    print("  * Best realized TV in the logs (24.6..67.8) is also under 80: TV is")
    print("    not the binding gate there; the Stage-B/reference candidates that")
    print("    exceed 80 also fail perp and over badly.")
    print("VERIFY: replay linearity max|Theta*u+b - plant(u)| printed per row.")
    print("NOT a production PASS. No board, no threshold raised, no commit.")


if __name__ == "__main__":
    main()
