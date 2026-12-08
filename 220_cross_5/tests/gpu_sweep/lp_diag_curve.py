#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
lp_diag_curve.py — LP curve V*_sum(D) for 45-degree diagonal moves + bisection
on the motion duration T, with an explicit infeasibility (Farkas) certificate.

NEW FILE ONLY.  No production / integration / QML / threshold edit, no board,
no commit.  The calibrated plant model and the LP are imported VERBATIM from
lp_tv_bound.py (this script never re-implements or retunes them).

What it produces
----------------
1. V*(D), V*_sum(D) for D = 5,10,30,50,120 deg at T = profile_T(D)
   (45-degree diagonal D1 = D2 = D), both disclosed plants, m = 0.10 deg.
2. Bisection on T: the feasibility floor T_feas(D) and the TV gate
   T*_TV(D) = min T with V*_sum <= 80.  All D reachable at current T are
   reported explicitly; none is declared unreachable without a certificate.
3. A Farkas certificate of infeasibility for the failing bracket point of the
   feasibility bisection.  scipy/HiGHS does not expose duals for an infeasible
   LP (res.status = 2, .ineqlin is empty), so the certificate is obtained by an
   auxiliary LP over the EXACT A_ub/b_ub captured from lp_tv_bound.solve_lp:
       min  b^T y    s.t.  A_free^T y = 0, A_nonneg^T y <= 0, 0 <= y <= 1
   A negative optimum with the residuals verified is a rigorous certificate.
4. Error-vs-amplitude growth (over / finalErr) from the DIAG_*_REPORT.md
   fixtures, fitted by log-log exponents.
5. VERIFY: the two-stage solver is run twice at a reference point and the
   replay linearity is re-checked; results are written as JSON.

Usage
-----
  python3 Software/tests/gpu_sweep/lp_diag_curve.py
  python3 Software/tests/gpu_sweep/lp_diag_curve.py --json /tmp/opencode/lp_diag_results.json

Real TV / over / finalErr per D come ONLY from:
  Software/tests/visualization/DIAG_5_10_30_REPORT.md (section 3)
  Software/tests/visualization/DIAG_50_120_REPORT.md  (section 3)
Those numbers are the PC-model `computeMetrics()` output (max over axes),
NOT board measurements.  No candidate is declared PASS production.
"""

import argparse
import json
import math
import os
import sys

import numpy as np
from scipy.optimize import linprog
from scipy.sparse import csr_matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lp_tv_bound as L  # verbatim: model, profile_T, thresholds, solver

DS = (5.0, 10.0, 30.0, 50.0, 120.0)

# Real PC-model metrics from DIAG_*_REPORT.md, section 3 of each report.
# TV is defined there as max over axes of sum|cmd[i]-cmd[i-1]|; for a 45-degree
# diagonal both axes are symmetric, so the summed TV is ~2 x TV_diag.
DIAG = {
    5.0:   dict(TV=24.99088, perp=0.093360, finalErr=0.000460, over=0.006240,
                cmdFlip=1, verdict="PASS (PC-model)",
                src="DIAG_5_10_30_REPORT.md"),
    10.0:  dict(TV=35.93554, perp=0.093345, finalErr=0.000420, over=0.187350,
                cmdFlip=1, verdict="PASS (PC-model)",
                src="DIAG_5_10_30_REPORT.md"),
    30.0:  dict(TV=81.72478, perp=0.093336, finalErr=0.000590, over=6.288540,
                cmdFlip=2, verdict="FAIL (PC-model)",
                src="DIAG_5_10_30_REPORT.md"),
    50.0:  dict(TV=81.44286, perp=0.093334, finalErr=0.003440, over=6.247170,
                cmdFlip=2, verdict="FAIL (PC-model)",
                src="DIAG_50_120_REPORT.md"),
    120.0: dict(TV=77.77226, perp=0.093332, finalErr=2.180530, over=6.288300,
                cmdFlip=1, verdict="FAIL (PC-model)",
                src="DIAG_50_120_REPORT.md"),
}
# Profile done-times of the diag fixtures (their own trapezoid vmax=30):
DIAG_DONE_S = {5.0: 0.31667, 10.0: 0.48333, 30.0: 1.150,
               50.0: 1.81667, 120.0: 4.150}


def solve_point(D, T, pname="fitted", m=0.10, need_sum=True,
                mono=True, allow_relax=True):
    """Two-stage LP exactly as in lp_tv_bound.main(); one 45-degree point."""
    kT = int(math.ceil(T / L.DT))
    N = kT + L.TAIL_TICKS
    r1, *_ = L.solve_lp((D, D), pname, m, N, kT, mono=mono)
    relaxed = False
    mono_eff = mono
    if allow_relax and mono and not r1.success:
        r1, *_ = L.solve_lp((D, D), pname, m, N, kT, mono=False)
        mono_eff, relaxed = False, True
    out = dict(D=D, T=T, kT=kT, N=N, plant=pname, relaxed=relaxed,
               status1=int(r1.status), msg1=str(r1.message),
               status2=None, Vstar=None, Vsum=None, met=None, ok=False)
    if not r1.success:
        return out
    vstar = float(r1.fun)
    out["Vstar"] = vstar
    if not need_sum:
        out["ok"] = True
        return out
    r2, u1, u2, T1, b1, T2, b2, _, _ = L.solve_lp(
        (D, D), pname, m, N, kT, fix_tau=vstar, mono=mono_eff)
    out["status2"] = int(r2.status)
    if not r2.success:
        out["msg2"] = str(r2.message)
        return out
    out["Vsum"] = float(r2.fun)
    met = L.replay(u1, u2, pname, (D, D), N, kT, T1, b1, T2, b2)
    # drop the full trajectories; keep scalar metrics (JSON stays small)
    out["met"] = {k: v for k, v in met.items() if k not in ("y1", "y2")}
    out["ok"] = True
    return out


def bisect(D, pname, m, kind, hi=None, tol=0.01, maxit=22):
    """Minimal T satisfying `kind`.  kind='feas' -> LP feasible;
    kind='tv' -> feasible and V*_sum <= 80.  Returns (lo_fail, hi_pass, hist)."""
    if hi is None:
        hi = L.profile_T(D)
    need_sum = (kind == "tv")

    def ok(T):
        p = solve_point(D, T, pname, m, need_sum=need_sum)
        if kind == "feas":
            return p["ok"]
        return p["ok"] and p["Vsum"] <= L.TH_TV + 1e-9

    if not ok(hi):
        raise RuntimeError(f"bracket hi={hi} does not pass ({kind}, D={D}, {pname})")
    lo = hi * 0.05
    tries = 0
    while ok(lo) and tries < 8:
        lo *= 0.5
        tries += 1
    if ok(lo):
        raise RuntimeError(f"cannot bracket lo for D={D} {kind}")
    hist = []
    for it in range(maxit):
        if hi - lo <= tol:
            break
        mid = 0.5 * (lo + hi)
        passing = ok(mid)
        hist.append(dict(iter=it + 1, T=round(mid, 6), pass_=bool(passing)))
        if passing:
            hi = mid
        else:
            lo = mid
    return lo, hi, hist


def farkas(D, T, pname="fitted", m=0.10):
    """Rigorous certificate that solve_lp at (D,T) is infeasible.

    Captures A_ub/b_ub/bounds from the unmodified lp_tv_bound.solve_lp and
    solves min b^T y over 0<=y<=1 with A_free^T y = 0 and A_nonneg^T y <= 0.
    Farkas: a negative optimum proves {A x <= b, bounds} is empty.
    """
    cap = {}
    original = L.linprog

    def spy(c, A_ub=None, b_ub=None, bounds=None, **kw):
        cap.update(A=A_ub, b=b_ub, bounds=bounds)
        return original(c, A_ub=A_ub, b_ub=b_ub, bounds=bounds, **kw)

    L.linprog = spy
    try:
        res, *_ = L.solve_lp((D, D), pname, m,
                             int(math.ceil(T / L.DT)) + L.TAIL_TICKS,
                             int(math.ceil(T / L.DT)), mono=True)
    finally:
        L.linprog = original
    if res.success:
        return dict(certificate=False, status=int(res.status), T=T,
                    note="LP is feasible at this point; no certificate needed")
    A = cap["A"].tocsr()
    b = np.asarray(cap["b"], dtype=float)
    bounds = cap["bounds"]
    free = [j for j in range(A.shape[1]) if bounds[j] == (None, None)]
    nonneg = [j for j in range(A.shape[1]) if bounds[j] != (None, None)]
    Aeq = A[:, free].T.tocsr()
    Aub = A[:, nonneg].T.tocsr()
    dual = linprog(b, A_ub=Aub, b_ub=np.zeros(Aub.shape[0]),
                   A_eq=Aeq, b_eq=np.zeros(Aeq.shape[0]),
                   bounds=(0, 1), method="highs")
    cert = dict(plant=pname, D=D, certificate=False, T=T,
                status=int(res.status), msg=str(res.message),
                aux_status=int(dual.status),
                nrows=int(A.shape[0]), ncols=int(A.shape[1]),
                n_free=len(free), n_nonneg=len(nonneg))
    if dual.x is not None:
        y = dual.x
        eq_res = float(np.max(np.abs(Aeq @ y))) if Aeq.shape[0] else 0.0
        ub_res = float(np.max(Aub @ y)) if Aub.shape[0] else 0.0
        ytb = float(y @ b)
        idx = np.argsort(-y)[:8]
        cert.update(certificate=bool(ytb < -1e-7 and eq_res < 1e-6
                                     and ub_res < 1e-6),
                    yTb=ytb, nnz=int(np.count_nonzero(y > 1e-9)),
                    eq_residual=eq_res, ub_residual=ub_res,
                    top_duals=[[int(i), float(y[i])] for i in idx],
                    y_max=float(np.max(y)))
    return cert


def loglog_exponents(values):
    """Piecewise and overall log-log growth exponents vs D."""
    x = np.log(np.array(DS))
    y = np.log(np.array(values))
    def fit(lo, hi):
        sel = [i for i, d in enumerate(DS) if lo <= d <= hi]
        if len(sel) < 2:
            return None
        return float(np.polyfit(x[sel], y[sel], 1)[0])
    return dict(overall_5_120=fit(5, 120), small_5_10=fit(5, 10),
                large_30_120=fit(30, 120))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--m", type=float, default=0.10)
    ap.add_argument("--tol", type=float, default=0.01)
    ap.add_argument("--plants", nargs="+", default=["fitted", "measured"])
    ap.add_argument("--json", default=None)
    args = ap.parse_args()

    result = dict(m=args.m, tol=args.tol, plants=args.plants,
                  thresholds=dict(perp=L.TH_PERP, final=L.TH_FINAL,
                                  over=L.TH_OVER, TV=L.TH_TV),
                  curve=[], bisect=[], certs=[], verify={})

    print("=" * 118)
    print("LP DIAGONAL CURVE + T BISECTION  (model imported verbatim from lp_tv_bound.py)")
    print("=" * 118)

    # ---- 1. curve at current T -------------------------------------------------
    print(f"{'plant':9s} {'D':>5s} {'T[s]':>7s} {'V*':>8s} {'V*_sum':>8s} "
          f"{'TVreplay':>9s} {'TVdiag(ax)':>10s} {'gap/ax':>8s} "
          f"{'perp':>7s} {'over':>7s} {'final':>7s} {'mode':>8s}")
    print("-" * 118)
    for pname in args.plants:
        for D in DS:
            T = L.profile_T(D)
            p = solve_point(D, T, pname, args.m)
            if not p["ok"]:
                print(f"[FAIL] {pname} D={D:.0f} status={p['status1']}/{p['status2']}")
                result["curve"].append(p)
                continue
            d = DIAG[D]
            gap_ax = d["TV"] - p["Vstar"]
            result["curve"].append(p)
            print(f"{pname:9s} {D:5.0f} {T:7.3f} {p['Vstar']:8.3f} "
                  f"{p['Vsum']:8.3f} {p['met']['tv']:9.3f} {d['TV']:10.5f} "
                  f"{gap_ax:8.3f} {p['met']['perp']:7.4f} "
                  f"{p['met']['over']:7.4f} {p['met']['final']:7.4f} "
                  f"{'RELAXED' if p['relaxed'] else 'strict':>8s}")
    print()

    # ---- 2. bisection on T -----------------------------------------------------
    print("BISECTION on T: feasibility floor and TV<=80 gate")
    print(f"{'plant':9s} {'D':>5s} {'T_now':>7s} {'T_feas':>8s} "
          f"{'T*_TV':>8s} {'Vsum(T*)':>9s} {'margin':>8s}")
    print("-" * 70)
    for pname in args.plants:
        for D in DS:
            flo, fhi, fhist = bisect(D, pname, args.m, "feas", tol=args.tol)
            tlo, thi, thist = bisect(D, pname, args.m, "tv", tol=args.tol)
            at = solve_point(D, thi, pname, args.m)
            vsum_at = at["Vsum"] if at["ok"] else None
            rec = dict(plant=pname, D=D, T_now=L.profile_T(D),
                       T_feas_lo=flo, T_feas=fhi, T_TV_lo=tlo, T_TV=thi,
                       Vsum_at_Tstar=vsum_at, feas_iters=fhist, tv_iters=thist)
            result["bisect"].append(rec)
            print(f"{pname:9s} {D:5.0f} {L.profile_T(D):7.3f} {fhi:8.4f} "
                  f"{thi:8.4f} {vsum_at if vsum_at is not None else float('nan'):9.3f} "
                  f"{L.profile_T(D)-thi:8.4f}")
        sys.stdout.flush()

    # ---- 3. Farkas certificate at the failing bracket point --------------------
    print()
    print("FARKAS CERTIFICATES at the infeasible bracket points (one per plant/D)")
    for pname in args.plants:
        for D in DS:
            rec = next(r for r in result["bisect"]
                       if r["plant"] == pname and r["D"] == D)
            c = farkas(D, rec["T_feas_lo"], pname, args.m)
            result["certs"].append(c)
            print(f"  {pname:8s} D={D:5.0f} T={c['T']:.5f} status={c['status']} "
                  f"certificate={c['certificate']} yTb={c.get('yTb')} "
                  f"eq_res={c.get('eq_residual')} nnz={c.get('nnz')}")
        sys.stdout.flush()

    # ---- 4. error(D) growth ----------------------------------------------------
    result["error_growth"] = dict(
        over=loglog_exponents([DIAG[d]["over"] for d in DS]),
        finalErr=loglog_exponents([DIAG[d]["finalErr"] for d in DS]),
        TV=loglog_exponents([DIAG[d]["TV"] for d in DS]),
        perp=loglog_exponents([DIAG[d]["perp"] for d in DS]))
    print()
    print("GROWTH EXPONENTS (log-log vs D):")
    for k, v in result["error_growth"].items():
        print(f"  {k:9s}: overall {v['overall_5_120']:.3f} | "
              f"5-10 {v['small_5_10']:.3f} | 30-120 {v['large_30_120']:.3f}")

    # ---- 5. plant parameters / reproducibility ---------------------------------
    p = L.PLANTS["fitted"]
    N0 = 400
    ones = np.ones(N0)
    y_const = L.plant_rollout(p, 0.0, ones, N0)  # u == 1 deg/s every tick
    g0 = float(np.mean(np.diff(y_const[-50:])) / L.DT)  # steady deg/s per deg/s
    result["model_params"] = dict(
        dt_s=L.DT, delay_ticks=L.DELAY, delay_s=L.DELAY * L.DT,
        tau_s=p["tau"], total_input_lag_s=L.DELAY * L.DT + p["tau"],
        wn_fitted=p["wn"], zeta_fitted=p["zeta"],
        wn_disclosed=L.PLANTS["measured"]["wn"],
        zeta_disclosed=L.PLANTS["measured"]["zeta"],
        G0_from_theta=g0, quant_deg=L.QUANT,
        bias=[L.BIAS_YAW, L.BIAS_PITCH], cmd_lim=L.CMD_LIM,
        profile=dict(vmax=L.VMAX, amax=L.AMAX, jmax=L.JMAX),
        tail_ticks=L.TAIL_TICKS,
        T_profile={str(int(d)): L.profile_T(d) for d in DS},
        T_fixture_done={str(int(d)): DIAG_DONE_S[d] for d in DS})

    ref = solve_point(30.0, L.profile_T(30.0), "fitted", args.m)
    ref2 = solve_point(30.0, L.profile_T(30.0), "fitted", args.m)
    result["verify"] = dict(
        reference_D=30.0, Vstar_run1=ref["Vstar"], Vstar_run2=ref2["Vstar"],
        Vsum_run1=ref["Vsum"], Vsum_run2=ref2["Vsum"],
        Vstar_delta=abs(ref["Vstar"] - ref2["Vstar"]),
        Vsum_delta=abs(ref["Vsum"] - ref2["Vsum"]),
        replay_tv=ref["met"]["tv"], replay_lin_err=ref["met"]["lin_err"],
        replay_tv_equals_Vsum=bool(abs(ref["met"]["tv"] - ref["Vsum"]) < 1e-8),
        two_stage_ok=bool(ref["ok"] and ref2["ok"]),
        cls_fitted=L.classify(max(c["Vsum"] for c in result["curve"]
                                  if c["plant"] == "fitted" and c["ok"]),
                              max(d["TV"] for d in DIAG.values())))
    print()
    print("VERIFY:", json.dumps(result["verify"], indent=2))
    print("G(0) from Theta sum:", result["model_params"]["G0_from_theta"])
    print("NO production PASS is declared. No threshold changed. No commit.")

    if args.json:
        def _jsonable(o):
            if isinstance(o, np.ndarray):
                return o.tolist()
            if isinstance(o, np.generic):
                return o.item()
            raise TypeError(type(o).__name__)

        with open(args.json, "w", encoding="utf-8") as fh:
            json.dump(result, fh, indent=2, ensure_ascii=False,
                      default=_jsonable)
        print("JSON ->", args.json)


if __name__ == "__main__":
    main()
