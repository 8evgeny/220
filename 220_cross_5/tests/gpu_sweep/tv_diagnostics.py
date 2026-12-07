#!/usr/bin/env python3
"""TV budget attribution driver (diagnostics only; no board, no commit).

Compiles and runs tv_diagnostics.cpp, then prints a 2x2 factorial breakdown:
  feedback effect (with q, with q=0)
  quantization effect (with feedback, without feedback)
  interaction term
per plant variant (fitted / disclosed measured resonance claim) and per move.

Model and numbers come exclusively from Software/tests/gsp_plant_sim.h and the
real production sources compiled as-is (same loop as cpu_ref.cpp and
integration/test_large_move.cpp). Thresholds are printed for reference and are
NEVER changed here.

Usage:
  python3 Software/tests/gpu_sweep/tv_diagnostics.py [--json PATH] [--no-build]
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HERE = ROOT / "Software" / "tests" / "gpu_sweep"
BIN = Path("/tmp/opencode/tv_diagnostics")
DEFAULT_JSON = Path("/tmp/opencode/tv_diag.json")

# Reported, never relaxed (gsp_sweep_core.h / cpu_ref.cpp / integration).
THRESHOLDS = {
    "perp": 0.6, "dZflip": 2, "over": 1.0,
    "finalErr": 0.6, "cmdFlip": 2, "TV": 80.0,
}

SOURCES = [
    str(HERE / "tv_diagnostics.cpp"),
    "Software/tests/unit/white_box_adapter.cpp",
    "Software/tests/unit/white_box_pid.cpp",
    "Software/src/app/gpf/motion_profile.cpp",
    "Software/src/app/gpf/position_controller.cpp",
]


def build() -> None:
    cmd = [
        "g++", "-std=c++17", "-O2", "-Wall", "-o", str(BIN),
        "-ISoftware/src/app/gpf/tracker_adapter",
        "-ISoftware/src/app/gpf",
        "-ISoftware/tests/unit",
        *SOURCES,
    ]
    subprocess.run(cmd, cwd=ROOT, check=True)


def run(json_path: Path) -> dict:
    subprocess.run([str(BIN), f"--json={json_path}"], cwd=ROOT, check=True)
    return json.loads(json_path.read_text())


def cell(runs: dict, plant: str, feedback: int, quant: int, case: str) -> dict:
    for r in runs:
        if (r["plant"] == plant and r["feedback"] == feedback
                and r["quant"] == quant):
            for c in r["cases"]:
                if c["name"] == case:
                    return c
    raise KeyError((plant, feedback, quant, case))


def fmt(v: float) -> str:
    return f"{v:+8.2f}"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", type=Path, default=DEFAULT_JSON)
    ap.add_argument("--no-build", action="store_true")
    args = ap.parse_args()

    if not args.no_build:
        build()
    data = run(args.json)

    q = data["quantumDeg"]
    p = data["params"]
    t = data["thresholds"]
    print("TV BUDGET ATTRIBUTION — real production loop + gsp_plant_sim.h")
    print(f"params: Kp={p['kp']:g} Kd={p['kd']:g} C={p['c']:g} ff={p['ff']:g}; "
          f"q={q:g} deg; TV threshold={t['TV']:g} (not changed)")
    print("plant      case        TV_full  TV_noFB   TV_q0  TV_noFB_q0 |"
          "    FB(q)    FB(q0)    Q(fb)  Q(noFB)  interact")
    print("-" * 111)

    for plant in ("fitted", "measured"):
        for name in (c["name"] for c in data["runs"][0]["cases"]):
            fq = cell(data["runs"], plant, 1, 1, name)["tv"]
            nq = cell(data["runs"], plant, 0, 1, name)["tv"]
            f0 = cell(data["runs"], plant, 1, 0, name)["tv"]
            n0 = cell(data["runs"], plant, 0, 0, name)["tv"]
            fb_q = fq - nq
            fb_q0 = f0 - n0
            quant_fb = fq - f0
            quant_nofb = nq - n0
            interaction = fb_q - fb_q0
            print(f"{plant:<10} {name:<10} {fq:8.2f} {nq:8.2f} {f0:8.2f} {n0:11.2f} |"
                  f" {fmt(fb_q)} {fmt(fb_q0)} {fmt(quant_fb)} {fmt(quant_nofb)}"
                  f" {fmt(interaction)}")

    print("\nWORST-OVER-CASES SUMMARY (TV, command flips, perp, finalErr):")
    print("plant      fb   q  |    TV   cmdFlip   perp   finalErr  (fails/3)")
    for r in data["runs"]:
        tv = max(c["tv"] for c in r["cases"])
        flip = max(c["cmdFlip"] for c in r["cases"])
        perp = max(c["perp"] for c in r["cases"])
        final = max(c["finalErr"] for c in r["cases"])
        fails = sum(0 if c["pass"] else 1 for c in r["cases"])
        print(f"{r['plant']:<10} {r['feedback'] and 'on' or 'off':<3} "
              f"{r['quant'] and 'on' or 'off':<3} | {tv:7.2f} {flip:8d} "
              f"{perp:7.4f} {final:9.4f}  {fails}/3")

    print("\nPHASE DOMINANCE (worst TV axis; sum of buckets == TV):")
    print("plant      case        axis  accel  cruise  brake  one_done   hold")
    for plant in ("fitted", "measured"):
        base = next(r for r in data["runs"]
                    if r["plant"] == plant and r["feedback"] == 1
                    and r["quant"] == 1)
        for c in base["cases"]:
            ph = c["phaseWorst"]
            print(f"{plant:<10} {c['name']:<10} {c['worstAxis']:>4} "
                  f"{ph[0]:6.2f} {ph[1]:7.2f} {ph[2]:6.2f} {ph[3]:9.2f} {ph[4]:6.2f}")

    print("\n|du| HISTOGRAM (edges in q units; q=%.6g deg, Kp*q=%.6g deg/s):"
          % (q, q * p["kp"]))
    print("bins: " + ", ".join(data["histNames"]))
    print("plant      case        total  <=Kp*q   <=0.05   >150q   hold_steps(<=0.05)")
    for plant in ("fitted", "measured"):
        base = next(r for r in data["runs"]
                    if r["plant"] == plant and r["feedback"] == 1
                    and r["quant"] == 1)
        for c in base["cases"]:
            st = c["histStat"]
            hst = c["histHoldStat"]
            print(f"{plant:<10} {c['name']:<10} {st['total']:6d} "
                  f"{st['leKpQ']:8d} {st['leFlipDb']:8d} {c['hist'][-1]:7d} "
                  f"  {hst['total']:5d} ({hst['leFlipDb']:d})")

    print("\nINTERPRETATION (computed, no threshold change):")
    for plant in ("fitted", "measured"):
        base = next(r for r in data["runs"]
                    if r["plant"] == plant and r["feedback"] == 1
                    and r["quant"] == 1)
        worst_case = max(base["cases"], key=lambda c: c["tv"])
        name = worst_case["name"]
        fq = worst_case["tv"]
        nq = cell(data["runs"], plant, 0, 1, name)["tv"]
        f0 = cell(data["runs"], plant, 1, 0, name)["tv"]
        fb = fq - nq
        quant = fq - f0
        print(f"  {plant} ({name}): TV_full={fq:.2f}; feedback adds {fb:.2f} "
              f"({100*fb/fq:.1f}%); q=0 changes it by {-quant:+.2f} "
              f"({100*quant/fq:+.1f}%).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
