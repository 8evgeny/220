#!/usr/bin/env python3
"""Identify real GSP platform constants from daemon trace logs.

Pure Python 3 standard library.  No board access is needed: pass one or more
already-captured logs with --log /path/to/goen_*.log.  The output model.json
uses exactly the field names of GspPlantConfig::defaults() plus STATUS timings.

SAFETY
------
This script never talks to the board.  It only reads text logs.  Logs captured
with the OLD slew units (Slew_Limit=30 interpreted as 30 deg/FRAME) are
auto-detected from saturated +/-30 deg/s wire commands and are marked invalid
in the "validity" map: their numbers are diagnostics, not usable constants.

RAW JOURNALD LOGS
-----------------
`journalctl -u qgst-goen220.service --no-pager` prefixes each line with a
syslog stamp ("Oct 05 10:35:22 host qgst-goen220[1234]: ").  The prefix is
auto-detected and skipped ONLY for timestamp extraction; message text and all
[PATH]/[PLANT]/[METRIC] markers are left untouched.  Current UART TX lines
"[PATH] UART TX source=FAST func=0x5(STATUS)" are accepted alongside the old
"[PATH] UART TX func=0x5(STATUS)" form.  Two extra context fields,
metricCmdFlip and metricTvDegS, are read from [METRIC] lines; they do not
affect any existing field or validity flag.

Estimators (see README.md for the exact definitions):
  delayTicks    - first significant |delta actual| after a command edge,
                  median over >=6 edges; differenced cross-correlation reported
                  as a cross-check only (closed-loop feedback can mask it).
  rateTauS      - log-slope fit of the speed response after the delay, with a
                  3-sample moving-average pre-smoothing; R^2 is reported.
  resonanceWn,  - zero crossings + log decrement of a detrended speed residual
  resonanceZeta  in post-step windows; <3 crossings => invalid/null.
  biasYawDegS,  - mean wire command inside stationary Hold windows
  biasPitchDegS  (|angle rate| < 0.01 deg/s for >=10 samples).
  angleQuantDeg - histogram of |delta angle| in micro-degrees: smallest bin
                  with >=3 hits whose integer multiples explain >=80% of the
                  nonzero differences; refined with the one-quantum cluster.
  status*       - [PATH] UART TX func=0x5 timestamps and the first angle change
                  after each poll (poll gaps, median/p95 reply time).

Every field carries source="board measurement <date>", estimated=false, and
its raw samples.  Fields that cannot be measured are null (never substituted).
"""

from __future__ import annotations

import argparse
import bisect
import collections
import datetime
import json
import math
import os
import re
import statistics
import sys
from dataclasses import dataclass, field as dc_field
from typing import Dict, List, Optional, Sequence, Tuple

# ---------------------------------------------------------------------------
# Log grammar (Qt qInfo output; may contain stray binary bytes -> replace).
# ---------------------------------------------------------------------------
TS_RE = re.compile(
    r"^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d{1,6})")
RE_PLANT = re.compile(
    r"\[PLANT\] id=(\d+) t=(-?\d+) cmd=(-?[\d.eE+-]+)/(-?[\d.eE+-]+) "
    r"actual=(-?[\d.eE+-]+)/(-?[\d.eE+-]+) err=\S+/\S+ axis=(\w+)")
RE_TARGET = re.compile(
    r"\[PATH\] target=(-?[\d.eE+-]+)(?:/(-?[\d.eE+-]+))? "
    r"actual=(-?[\d.eE+-]+)(?:/(-?[\d.eE+-]+))? err=\S+ axis=(\w+)")
RE_CMD_AFTER_STEP = re.compile(
    r"\[PATH\] after stepWithError(?: DIAG)?: .*?cmdToGsp=(-?[\d.eE+-]+)/(-?[\d.eE+-]+)")
RE_CMD_HOST_SPEED = re.compile(
    r"\[PATH\] onTrackerSpeed -> host\.setControlSpeed yaw=(-?[\d.eE+-]+) "
    r"pitch=(-?[\d.eE+-]+)")
RE_BIAS_CORR = re.compile(
    r"\[PATH\] onTrackerSpeed bias=(ON|OFF) corr=(-?[\d.eE+-]+)/(-?[\d.eE+-]+)")
# Current daemon writes "[PATH] UART TX source=FAST func=0x5(STATUS) ..."
# (DeviceCommunicator::traceTx, commit 982dc30).  Accept both the historical
# short form and the current form; only the function id is significant.
RE_UART_TX_STATUS = re.compile(r"\[PATH\] UART TX .*?func=0x5\(STATUS\)")
RE_AUTOTUNE_STEP = re.compile(r"\[AUTOTUNE\] step (\d+) (\w+) target ")
# journald prepends e.g. "Oct 05 10:35:22 Khadas qgst-goen220[53672]: " before
# the Qt timestamp.  Only the timestamp prefix is skipped - the message text
# and all [PATH]/[PLANT]/[METRIC] markers stay byte-for-byte unchanged.
SYSLOG_PREFIX_RE = re.compile(
    r"^[A-Za-z]{3}\s+\d{1,2}\s+\d{2}:\d{2}:\d{2}\s+\S+\s+\S+\[\d+\]:\s*")
# Same groups as TS_RE but without ^ (for timestamps after a journald prefix).
TS_RE_ANY = re.compile(
    r"(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d{1,6})")
RE_METRIC_TV = re.compile(r"\bTV=(-?[\d.eE+-]+)\b")
RE_METRIC_FLIPS = re.compile(r"\bcmdFlip=(\d+)\b")

YAW, PITCH = 0, 1
AXIS_NAME = {YAW: "yaw", PITCH: "pitch"}
MAX_RAW_PER_FIELD = 240       # bounded raw-sample arrays inside each field
MAX_RAW_GLOBAL = 300          # bounded global raw-sample arrays


# ---------------------------------------------------------------------------
# Small helpers (stdlib only).
# ---------------------------------------------------------------------------
def ts_to_ms(match: re.Match) -> float:
    y, mo, d, h, mi, s, frac = match.groups()
    micro = int(frac.ljust(6, "0")[:6])
    return datetime.datetime(int(y), int(mo), int(d), int(h), int(mi),
                             int(s), micro).timestamp() * 1000.0


def median(values: Sequence[float]) -> Optional[float]:
    return statistics.median(values) if values else None


def quantile(values: Sequence[float], p: float) -> Optional[float]:
    """Linear-interpolated quantile of an UNSORTED sequence."""
    if not values:
        return None
    v = sorted(values)
    if len(v) == 1:
        return v[0]
    pos = (len(v) - 1) * p
    lo = int(math.floor(pos))
    hi = int(math.ceil(pos))
    return v[lo] + (v[hi] - v[lo]) * (pos - lo)


def mean(values: Sequence[float]) -> Optional[float]:
    return statistics.fmean(values) if values else None


def stdev(values: Sequence[float]) -> Optional[float]:
    return statistics.stdev(values) if len(values) >= 2 else None


def moving_average(values: Sequence[float], half: int) -> List[float]:
    out: List[float] = []
    for i in range(len(values)):
        chunk = values[max(0, i - half):min(len(values), i + half + 1)]
        out.append(statistics.fmean(chunk))
    return out


def linreg(points: Sequence[Tuple[float, float]]) -> Tuple[Optional[float],
                                                           Optional[float],
                                                           float]:
    """Least-squares y = a*x + b.  Returns (slope, intercept, R^2)."""
    n = len(points)
    if n < 3:
        return None, None, 0.0
    sx = sum(x for x, _ in points)
    sy = sum(y for _, y in points)
    sxx = sum(x * x for x, _ in points)
    sxy = sum(x * y for x, y in points)
    den = n * sxx - sx * sx
    if den == 0:
        return None, None, 0.0
    a = (n * sxy - sx * sy) / den
    b = (sy - a * sx) / n
    sst = sum((y - sy / n) ** 2 for _, y in points)
    sse = sum((y - (a * x + b)) ** 2 for x, y in points)
    r2 = 1.0 - sse / sst if sst > 0 else 0.0
    return a, b, r2


def finite(v: float) -> float:
    return round(float(v), 6) if math.isfinite(v) else None


# ---------------------------------------------------------------------------
# Parsed data.
# ---------------------------------------------------------------------------
@dataclass
class Sample:
    t_ms: float
    wall: str
    yaw: Optional[float] = None
    pitch: Optional[float] = None
    cmd_yaw: Optional[float] = None
    cmd_pitch: Optional[float] = None
    axis: str = ""
    origin: str = ""          # "path" or "plant"


@dataclass
class Parsed:
    path_samples: List[Sample] = dc_field(default_factory=list)
    plant_samples: List[Sample] = dc_field(default_factory=list)
    polls_ms: List[float] = dc_field(default_factory=list)
    metrics: List[str] = dc_field(default_factory=list)
    autotune: List[str] = dc_field(default_factory=list)
    bias_corr: List[Tuple[float, float, float]] = dc_field(default_factory=list)
    dates: List[str] = dc_field(default_factory=list)
    files: List[str] = dc_field(default_factory=list)
    counts: Dict[str, int] = dc_field(default_factory=dict)

    def all_samples(self) -> List[Sample]:
        """[PATH] samples are primary (3+ decimal places); [PLANT] is a
        cross-check with only 3 decimals and a separate t= clock."""
        return self.path_samples if self.path_samples else self.plant_samples


def parse_log(path: str) -> Parsed:
    out = Parsed()
    out.files.append(os.path.basename(path))
    try:
        with open(path, "rb") as fh:
            raw = fh.read()
    except OSError as exc:
        raise SystemExit("cannot read log %s: %s" % (path, exc))
    text = raw.decode("utf-8", "replace").replace("\x00", "")
    counts = collections.Counter()

    for line in text.splitlines():
        # Raw `journalctl -u ...` adds a syslog prefix in front of the Qt
        # timestamp.  Skip it for timestamp parsing only; never alter the log
        # line that the marker regexes below operate on.
        ts = TS_RE.match(line)
        if ts is None:
            prefix = SYSLOG_PREFIX_RE.match(line)
            if prefix is not None:
                found = TS_RE_ANY.search(line, prefix.end())
                # Only accept the stamp that directly follows the syslog
                # prefix; never pick up a date embedded in the message text.
                if found is not None and found.start() == prefix.end():
                    ts = found
        t_ms = ts_to_ms(ts) if ts else None
        wall = line[ts.start():ts.start() + 23] if ts else ""

        m = RE_PLANT.search(line)
        if m:
            counts["plant"] += 1
            out.plant_samples.append(Sample(
                t_ms=float(m.group(2)), wall=wall,
                yaw=float(m.group(5)), pitch=float(m.group(6)),
                cmd_yaw=float(m.group(3)), cmd_pitch=float(m.group(4)),
                axis=m.group(7), origin="plant"))
            if ts:
                out.dates.append("%04d-%02d-%02d" % tuple(
                    int(g) for g in ts.groups()[:3]))
            continue

        m = RE_TARGET.search(line)
        if m:
            counts["target"] += 1
            y = float(m.group(1))
            p = float(m.group(2)) if m.group(2) is not None else None
            a = float(m.group(3))
            b = float(m.group(4)) if m.group(4) is not None else None
            axis = m.group(5)
            if axis == "DIAG":
                yaw, pitch = a, b
            elif axis == "YAW":
                yaw, pitch = a, None
            elif axis == "PITCH":
                yaw, pitch = None, a
            else:
                yaw, pitch = a, b
            out.path_samples.append(Sample(t_ms=t_ms, wall=wall, yaw=yaw,
                                           pitch=pitch, axis=axis,
                                           origin="path"))
            if ts:
                out.dates.append("%04d-%02d-%02d" % tuple(
                    int(g) for g in ts.groups()[:3]))
            continue

        m = RE_CMD_HOST_SPEED.search(line)
        if m:
            counts["cmd_host"] += 1
            # host.setControlSpeed(yaw, pitch) is the WIRE value (bias applied).
            out.path_samples.append(Sample(
                t_ms=t_ms, wall=wall, cmd_yaw=float(m.group(1)),
                cmd_pitch=float(m.group(2)), origin="path_cmd"))
            continue

        m = RE_CMD_AFTER_STEP.search(line)
        if m and counts["cmd_host"] == 0:
            counts["cmd_step"] += 1
            out.path_samples.append(Sample(
                t_ms=t_ms, wall=wall, cmd_yaw=float(m.group(1)),
                cmd_pitch=float(m.group(2)), origin="path_cmd"))
            continue

        if RE_UART_TX_STATUS.search(line):
            counts["status_poll"] += 1
            if t_ms is not None:
                out.polls_ms.append(t_ms)
            continue

        m = RE_BIAS_CORR.search(line)
        if m:
            out.bias_corr.append((t_ms, float(m.group(2)), float(m.group(3))))
            continue

        if "[METRIC]" in line:
            counts["metric"] += 1
            out.metrics.append(line)
        if "[AUTOTUNE]" in line:
            counts["autotune"] += 1
            out.autotune.append(line)
        if RE_AUTOTUNE_STEP.search(line):
            counts["autotune_steps"] += 1
    out.counts = dict(counts)
    return out


def merge_samples(parsed: Parsed) -> List[Sample]:
    """Merge angle samples with the most recent wire command (<=200 ms old),
    drop duplicate timestamps and sort by time."""
    samples = parsed.all_samples()
    if not samples:
        return []
    if samples[0].cmd_yaw is not None and any(
            s.yaw is not None or s.pitch is not None for s in samples):
        # [PLANT] lines already carry aligned cmd/actual.
        merged = [s for s in samples if s.yaw is not None or s.pitch is not None]
        merged.sort(key=lambda s: s.t_ms)
        return merged
    angles = sorted([s for s in samples if s.yaw is not None or s.pitch is not None],
                    key=lambda s: s.t_ms)
    cmds = sorted([s for s in samples if s.cmd_yaw is not None],
                  key=lambda s: s.t_ms)
    ct = [c.t_ms for c in cmds]
    merged: List[Sample] = []
    for s in angles:
        i = bisect.bisect_right(ct, s.t_ms) - 1
        if i >= 0 and 0 <= s.t_ms - ct[i] <= 200.0:
            s.cmd_yaw = cmds[i].cmd_yaw
            s.cmd_pitch = cmds[i].cmd_pitch
        else:
            continue
        merged.append(s)
    return merged


def speeds(samples: Sequence[Sample]) -> List[Tuple[Optional[float],
                                                    Optional[float]]]:
    out: List[Tuple[Optional[float], Optional[float]]] = [(None, None)]
    for i in range(1, len(samples)):
        dt = (samples[i].t_ms - samples[i - 1].t_ms) / 1000.0
        if dt <= 0:
            out.append((None, None))
            continue
        vy = ((samples[i].yaw - samples[i - 1].yaw) / dt
              if samples[i].yaw is not None and samples[i - 1].yaw is not None
              else None)
        vp = ((samples[i].pitch - samples[i - 1].pitch) / dt
              if samples[i].pitch is not None and samples[i - 1].pitch is not None
              else None)
        out.append((vy, vp))
    return out


# ---------------------------------------------------------------------------
# Excitation edges: |delta cmd| > 5 deg/s, from a near-stationary baseline,
# with a sustained command in the direction of the change.  These filters
# reject the high-frequency PID flips that otherwise look like command edges.
# ---------------------------------------------------------------------------
def find_edges(samples: Sequence[Sample], sig_thr: float,
               pre_window: int = 3, min_cmd: float = 8.0) -> List[dict]:
    edges: List[dict] = []
    n = len(samples)
    for i in range(pre_window + 1, n):
        cy = samples[i].cmd_yaw
        cp = samples[i].cmd_pitch
        py = samples[i - 1].cmd_yaw
        pp = samples[i - 1].cmd_pitch
        if None in (cy, cp, py, pp):
            continue
        dyc, dpc = cy - py, cp - pp
        axis = YAW if abs(dyc) >= abs(dpc) else PITCH
        dc = abs(dyc) if axis == YAW else abs(dpc)
        if dc <= 5.0:
            continue
        cmd = cy if axis == YAW else cp
        if abs(cmd) < min_cmd:
            continue
        attr = "yaw" if axis == YAW else "pitch"
        prev = []
        for k in range(i - pre_window, i):
            a, b = getattr(samples[k], attr), getattr(samples[k - 1], attr)
            prev.append(abs(a - b) if None not in (a, b) else sig_thr)
        if prev and max(prev) > sig_thr:
            continue
        sign = 1.0 if cmd > 0 else -1.0
        edges.append({"i": i, "t_ms": samples[i].t_ms, "axis": axis,
                      "axis_name": AXIS_NAME[axis], "dcmd": dc, "cmd": cmd,
                      "sign": sign})
    return edges


# ---------------------------------------------------------------------------
# Estimators.  Each returns (value, validity_dict, raw_samples_dict).
# ---------------------------------------------------------------------------
def estimate_dt(samples: Sequence[Sample]) -> Tuple[Optional[float], dict, dict]:
    diffs = [b.t_ms - a.t_ms for a, b in zip(samples, samples[1:])
             if 0 < b.t_ms - a.t_ms < 500]
    dt = median(diffs)
    valid = bool(diffs) and dt is not None and 1.0 <= dt <= 100.0
    raw = {"samplePeriodsMs": [round(d, 3) for d in diffs[:MAX_RAW_PER_FIELD]],
           "n": len(diffs)}
    info = {"valid": valid,
            "reason": ("median [PATH] sample period" if valid else
                       "no regular 1..100 ms sample cadence in log"),
            "n": len(diffs)}
    return (dt if valid else None), info, raw


def estimate_delay(samples: Sequence[Sample], edges: Sequence[dict],
                   dt_ms: Optional[float], sig_thr: float,
                   speed: Sequence[Tuple[Optional[float], Optional[float]]]
                   ) -> Tuple[Optional[int], dict, dict]:
    delays: List[float] = []
    raw_edges: List[dict] = []
    for e in edges:
        i = e["i"]
        attr = e["axis_name"]
        prev_angle = getattr(samples[i - 1], attr)
        if prev_angle is None:
            continue
        for j in range(i, min(i + 21, len(samples))):
            now = getattr(samples[j], attr)
            if now is None:
                continue
            d = now - prev_angle
            if abs(d) > sig_thr and d * e["sign"] > 0:
                delay_ms = samples[j].t_ms - samples[i].t_ms
                delays.append(delay_ms)
                raw_edges.append({"t_ms": round(e["t_ms"], 3),
                                  "axis": attr,
                                  "dcmdDegS": round(e["dcmd"], 3),
                                  "cmdDegS": round(e["cmd"], 3),
                                  "deltaAngleDeg": round(d, 5),
                                  "delayMs": round(delay_ms, 3),
                                  "delayTicks": (round(delay_ms / dt_ms)
                                                 if dt_ms else None)})
                break
    valid = len(delays) >= 6 and dt_ms is not None
    med = median(delays)
    ticks = round(med / dt_ms) if valid and med is not None else None

    # Cross-check: normalised cross-correlation of differenced cmd & speed.
    # Closed-loop feedback can invert the signed correlation; report both.
    corr_lag = {"signedLagTicks": None, "absLagTicks": None,
                "signedR": None, "absR": None, "n": 0}
    if len(samples) > 60:
        for mode in ("signed", "abs"):
            dx, dy = [], []
            for k in range(1, len(samples)):
                a = (samples[k].cmd_yaw or 0.0) - (samples[k - 1].cmd_yaw or 0.0)
                v = speed[k][YAW]
                if v is None:
                    continue
                dx.append(abs(a) if mode == "abs" else a)
                dy.append(abs(v) if mode == "abs" else v)
            if len(dx) < 60:
                continue
            mx, my = statistics.fmean(dx), statistics.fmean(dy)
            a = [v - mx for v in dx]
            b = [v - my for v in dy]
            norm = math.sqrt(sum(v * v for v in a) * sum(v * v for v in b))
            if norm <= 0:
                continue
            best_lag, best_r = 0, -2.0
            for lag in range(0, min(26, len(a) // 3)):
                c = sum(a[k] * b[k + lag] for k in range(len(a) - lag)) / norm
                if c > best_r:
                    best_r, best_lag = c, lag
            corr_lag["signedLagTicks" if mode == "signed" else "absLagTicks"] = best_lag
            corr_lag["signedR" if mode == "signed" else "absR"] = round(best_r, 4)
            corr_lag["n"] = len(dx)
    info = {"valid": valid,
            "reason": ("median of %d isolated step edges; cross-correlation is "
                       "a diagnostic only under closed loop" % len(delays)
                       if valid else "fewer than 6 usable command edges"),
            "n": len(delays),
            "delayMsMedian": round(med, 3) if med is not None else None,
            "delayMsP10": round(quantile(delays, 0.10), 3) if delays else None,
            "delayMsP90": round(quantile(delays, 0.90), 3) if delays else None,
            "crossCheck": corr_lag}
    raw = {"edges": raw_edges[:MAX_RAW_PER_FIELD], "delayMs": [round(d, 3) for d in delays]}
    return ticks, info, raw


def estimate_tau(samples: Sequence[Sample], edges: Sequence[dict],
                 delay_ticks: Optional[int], dt_ms: Optional[float],
                 speed: Sequence[Tuple[Optional[float], Optional[float]]],
                 opt) -> Tuple[Optional[float], dict, dict]:
    if dt_ms is None:
        return None, {"valid": False, "reason": "no valid sample period", "n": 0}, {}
    fits: List[dict] = []
    start_ticks = delay_ticks if delay_ticks is not None else 3
    for e in edges:
        s = e["i"] + max(1, start_ticks)
        end = min(s + opt.tau_window, len(samples) - 1)
        if end - s < 8:
            continue
        ax = e["axis"]
        v = [speed[k][ax] for k in range(s, end)]
        if any(x is None for x in v):
            continue
        smoothed = moving_average(v, 1)          # resonance pre-smoothing
        v_inf = statistics.median(smoothed[-4:])
        v0 = smoothed[0]
        if v_inf * e["sign"] <= 0 or abs(v_inf - v0) < 2.0:
            continue
        resid = [v_inf - x for x in smoothed]
        pts = []
        for k, r in enumerate(resid):
            if r * (v_inf - v0) > 0 and abs(r) > 0.05 * abs(v_inf - v0):
                pts.append((k * dt_ms / 1000.0, math.log(abs(r))))
        slope, _, r2 = linreg(pts)
        if slope is None or slope >= 0:
            continue
        fits.append({"t_ms": round(e["t_ms"], 3), "axis": e["axis_name"],
                     "vStartDegS": round(v0, 3), "vInfDegS": round(v_inf, 3),
                     "tauS": round(-1.0 / slope, 5), "r2": round(r2, 4),
                     "nPoints": len(pts)})
    good = [f for f in fits if f["r2"] >= opt.min_r2]
    tau = median([f["tauS"] for f in good]) if good else None
    info = {"valid": bool(good),
            "reason": ("median of %d log-slope fits with R^2>=%.2f" %
                       (len(good), opt.min_r2) if good else
                       "no speed response fit reached R^2>=%.2f" % opt.min_r2),
            "n": len(good), "r2Median": median([f["r2"] for f in good]) if good else None,
            "allFits": len(fits)}
    raw = {"fits": fits[:MAX_RAW_PER_FIELD]}
    return tau, info, raw


def estimate_resonance(samples: Sequence[Sample], edges: Sequence[dict],
                       dt_ms: Optional[float], speed: Sequence[Tuple[Optional[float],
                                                                   Optional[float]]],
                       opt) -> Tuple[Optional[float], Optional[float], dict, dict]:
    if dt_ms is None:
        return None, None, {"valid": False, "reason": "no valid sample period", "n": 0}, {}
    windows: List[dict] = []
    for e in edges:
        s = max(1, e["i"] - 2)
        end = min(e["i"] + opt.resonance_window, len(samples) - 1)
        ax = e["axis"]
        v = [speed[k][ax] for k in range(s, end)]
        if len(v) < 2 * opt.res_half + 3 or any(x is None for x in v):
            continue
        trend = moving_average(v, opt.res_half)     # detrend the step response
        resid = [v[k] - trend[k] for k in range(len(v))]
        crossings = []
        for k in range(1, len(resid)):
            if resid[k - 1] == 0 or resid[k - 1] * resid[k] < 0:
                crossings.append(s + k)
        if len(crossings) < 3:
            continue
        intervals = [(crossings[k] - crossings[k - 1]) * dt_ms
                     for k in range(1, len(crossings))]
        half_period_ms = statistics.median(intervals)
        period_ms = 2.0 * half_period_ms
        peaks = []
        for a, b in zip(crossings, crossings[1:]):
            seg = [abs(resid[k - s]) for k in range(a, b)]
            if seg:
                peaks.append(max(seg))
        pts = [(k, math.log(p)) for k, p in enumerate(peaks) if p > 0]
        slope, _, _ = linreg(pts)
        delta = -2.0 * slope if slope is not None else None
        zeta = (delta / math.sqrt(4.0 * math.pi ** 2 + delta ** 2)
                if delta is not None and delta > 0 else None)
        wn = 2.0 * math.pi / (period_ms / 1000.0) if period_ms > 0 else None
        windows.append({"t_ms": round(e["t_ms"], 3), "axis": e["axis_name"],
                        "crossings": len(crossings),
                        "periodMs": round(period_ms, 3) if wn else None,
                        "wnRadS": round(wn, 3) if wn else None,
                        "zeta": round(zeta, 4) if zeta is not None else None,
                        "peaks": [round(p, 3) for p in peaks[:12]]})
    good = [w for w in windows if w["wnRadS"] and w["zeta"] is not None]
    wn = median([w["wnRadS"] for w in good]) if good else None
    zeta = median([w["zeta"] for w in good]) if good else None
    info = {"valid": bool(good),
            "reason": ("%d windows with >=3 zero crossings and >=2 peaks" %
                       len(good) if good else
                       "no post-step window had >=3 zero crossings + log decrement"),
            "n": len(good), "windowsSeen": len(windows)}
    raw = {"windows": windows[:MAX_RAW_PER_FIELD]}
    return wn, zeta, info, raw


def _stationary_groups(samples: Sequence[Sample], dt_ms: float,
                       rate_thr: float, window: int = 11) -> List[dict]:
    groups: List[dict] = []
    active: List[int] = []
    for i in range(window - 1, len(samples)):
        ok = False
        for attr in ("yaw", "pitch"):
            vals = [getattr(samples[k], attr) for k in range(i - window + 1, i + 1)]
            if any(v is None for v in vals):
                continue
            rate = (max(vals) - min(vals)) / ((window - 1) * dt_ms / 1000.0)
            ok |= rate < rate_thr
        if ok:
            active.append(i)
        elif active:
            if len(active) >= 10:
                groups.append({"start": active[0], "end": active[-1],
                               "samples": list(active)})
            active = []
    if len(active) >= 10:
        groups.append({"start": active[0], "end": active[-1], "samples": list(active)})
    return groups


def estimate_bias(samples: Sequence[Sample], dt_ms: Optional[float],
                  opt) -> Tuple[Optional[float], Optional[float], dict, dict]:
    if dt_ms is None:
        return None, None, {"valid": False, "reason": "no sample period", "n": 0}, {}
    groups = _stationary_groups(samples, dt_ms, opt.hold_rate)
    per_group: List[dict] = []
    for g in groups:
        rec: dict = {"startIdx": g["start"], "endIdx": g["end"],
                     "nSamples": len(g["samples"])}
        for ax, attr in ((YAW, "cmd_yaw"), (PITCH, "cmd_pitch")):
            vals = [getattr(samples[k], attr) for k in g["samples"]]
            vals = [v for v in vals if v is not None]
            rec[AXIS_NAME[ax] + "CmdMean"] = round(statistics.fmean(vals), 6) if vals else None
        per_group.append(rec)
    # Exclude stalled high commands: a true Hold carries only the drift bias.
    quiet = [g for g in per_group
             if g["yawCmdMean"] is not None and g["pitchCmdMean"] is not None
             and abs(g["yawCmdMean"]) <= 3.0 and abs(g["pitchCmdMean"]) <= 3.0]
    by = median([g["yawCmdMean"] for g in quiet]) if quiet else None
    bp = median([g["pitchCmdMean"] for g in quiet]) if quiet else None
    valid = len(quiet) >= 3
    # Diagnostic only: a relaxed rate threshold often finds the bias on logs
    # recorded with the old slew units.  It is NOT used as the field value.
    relaxed_groups = _stationary_groups(samples, dt_ms, 0.30)
    relaxed = []
    for g in relaxed_groups:
        vy = [samples[k].cmd_yaw for k in g["samples"]
              if samples[k].cmd_yaw is not None and abs(samples[k].cmd_yaw) <= 3.0]
        vp = [samples[k].cmd_pitch for k in g["samples"]
              if samples[k].cmd_pitch is not None and abs(samples[k].cmd_pitch) <= 3.0]
        if len(vy) >= 10 and len(vp) >= 10:
            relaxed.append({"nSamples": len(g["samples"]),
                            "yawCmdMean": round(statistics.fmean(vy), 6),
                            "pitchCmdMean": round(statistics.fmean(vp), 6)})
    info = {"valid": valid,
            "reason": ("%d stationary Hold windows (rate<%.3f deg/s, >=10 samples)"
                       % (len(quiet), opt.hold_rate) if valid else
                       "fewer than 3 stationary Hold windows at rate<%.3f deg/s"
                       % opt.hold_rate),
            "n": len(quiet), "groupsSeen": len(groups),
            "spreadYawDegS": stdev([g["yawCmdMean"] for g in quiet]) if quiet else None,
            "spreadPitchDegS": stdev([g["pitchCmdMean"] for g in quiet]) if quiet else None,
            "relaxedDiagnostic": {
                "thresholdDegS": 0.30, "n": len(relaxed),
                "yawMean": median([g["yawCmdMean"] for g in relaxed]),
                "pitchMean": median([g["pitchCmdMean"] for g in relaxed]),
                "note": "diagnostic only; not used as the model value"}}
    raw = {"holdWindowCmds": per_group[:MAX_RAW_PER_FIELD],
           "relaxedWindows": relaxed[:MAX_RAW_PER_FIELD],
           "spreadYawDegS": info["spreadYawDegS"],
           "spreadPitchDegS": info["spreadPitchDegS"]}
    return by, bp, info, raw


def estimate_quant(samples: Sequence[Sample], opt) -> Tuple[Optional[float], dict, dict]:
    diffs: List[int] = []
    for a, b in zip(samples, samples[1:]):
        for attr in ("yaw", "pitch"):
            x, y = getattr(a, attr), getattr(b, attr)
            if x is not None and y is not None and y != x:
                diffs.append(int(round(abs(y - x) * 1e6)))
    if not diffs:
        return None, {"valid": False, "reason": "no nonzero angle differences", "n": 0}, {}
    hist = collections.Counter(diffs)
    bins = sorted(hist)
    candidates = []
    for b in bins:
        if hist[b] < 3:
            continue
        explained = 0
        for d in diffs:
            k = round(d / b)
            if k >= 1 and abs(d - k * b) <= 0.5 * k * opt.print_resolution + 0.5 * b:
                explained += 1
        candidates.append((b, explained / len(diffs)))
    chosen = next((b for b, frac in candidates if frac >= 0.80), None)
    value = None
    if chosen is not None:
        singles = [d for d in diffs if d <= 1.5 * chosen]
        value = (statistics.median(singles) if len(singles) >= 3 else float(chosen)) / 1e6
    valid = value is not None
    info = {"valid": valid,
            "reason": ("smallest histogram bin with >=3 hits whose multiples "
                       "explain >=80%% of %d nonzero diffs" % len(diffs)
                       if valid else "no histogram bin explained >=80% of diffs"),
            "n": len(diffs), "candidateBinUdeg": chosen,
            "explainedFrac": (dict((str(b), round(f, 4)) for b, f in candidates[:12])),
            "printResolutionUdeg": opt.print_resolution}
    raw = {"topBinsUdeg": [[b, hist[b]] for b, _ in
                           sorted(hist.items(), key=lambda kv: -kv[1])[:20]],
           "nonzeroDiffsUdeg": diffs[:MAX_RAW_PER_FIELD]}
    return value, info, raw


def estimate_metrics(metrics: Sequence[str]) -> Tuple[dict, dict]:
    """Read cmdFlip/TV from [METRIC] context lines (GyroPlatformHandler.cpp:144).

    These are closed-loop quality observations, NOT plant constants.  They are
    added as separate fields so existing keys/validity flags stay untouched.
    """
    flips: List[int] = []
    tvs: List[float] = []
    raw: List[dict] = []
    for line in metrics:
        fm = RE_METRIC_FLIPS.search(line)
        vm = RE_METRIC_TV.search(line)
        if fm is None and vm is None:
            continue
        rec: dict = {"line": line}
        if fm is not None:
            val = int(fm.group(1))
            flips.append(val)
            rec["cmdFlip"] = val
        if vm is not None:
            try:
                val = float(vm.group(1))
            except ValueError:
                val = None
            if val is not None and math.isfinite(val):
                tvs.append(val)
                rec["tvDegS"] = val
        raw.append(rec)
    values = {
        "metricCmdFlip": median(flips),
        "metricTvDegS": median(tvs),
    }
    info = {
        "metricCmdFlip": {"valid": len(flips) >= 1, "n": len(flips),
                          "reason": "median cmdFlip= from [METRIC] lines"},
        "metricTvDegS": {"valid": len(tvs) >= 1, "n": len(tvs),
                         "reason": "median TV= from [METRIC] lines (deg/s)"},
    }
    return values, {"validity": info, "raw": {"metrics": raw[:MAX_RAW_PER_FIELD]}}


def estimate_status(parsed: Parsed, opt) -> Tuple[dict, dict]:
    polls = sorted(parsed.polls_ms)
    gaps = [b - a for a, b in zip(polls, polls[1:]) if 0 < b - a < 2000]
    poll_ms = median(gaps) if gaps else None

    samples = parsed.all_samples()
    angles = sorted([s for s in samples if s.yaw is not None or s.pitch is not None],
                    key=lambda s: s.t_ms)
    ats = [s.t_ms for s in angles]
    replies: List[float] = []
    reply_raw: List[dict] = []
    for t in polls:
        i = bisect.bisect_right(ats, t)
        if i >= len(angles):
            break
        prev = (angles[i - 1].yaw, angles[i - 1].pitch) if i > 0 else (
            angles[i].yaw, angles[i].pitch)
        j = i
        while j < len(angles):
            cur = (angles[j].yaw, angles[j].pitch)
            if cur != prev:
                delta_ms = angles[j].t_ms - t
                if 0 <= delta_ms <= opt.reply_max_ms:
                    replies.append(delta_ms)
                    reply_raw.append({"pollTms": round(t, 3),
                                      "firstChangeTms": round(angles[j].t_ms, 3),
                                      "replyMs": round(delta_ms, 3)})
                break
            j += 1
    reply = median(replies) if replies else None
    info = {
        "statusPollMs": {"valid": bool(gaps),
                         "reason": "median gap between [PATH] UART TX func=0x5 requests"
                         if gaps else "no STATUS poll requests in log",
                         "n": len(gaps)},
        "statusReplyMs": {"valid": len(replies) >= 10,
                          "reason": "median first angle change after each STATUS request"
                          if len(replies) >= 10 else
                          "fewer than 10 polls followed by an angle change",
                          "n": len(replies),
                          "note": "resolution limited by the 50 Hz angle trace"},
        "statusReplyP95Ms": {"valid": len(replies) >= 10,
                             "reason": "p95 of first angle change after STATUS",
                             "n": len(replies)},
        "statusGapP95Ms": {"valid": bool(gaps), "reason": "p95 STATUS request gap",
                           "n": len(gaps)},
        "statusGapMaxMs": {"valid": bool(gaps), "reason": "max STATUS request gap",
                           "n": len(gaps)},
        "statusReplyCount": {"valid": bool(replies),
                             "reason": "usable poll/reply pairs",
                             "n": len(replies)},
    }
    raw = {
        "statusPollMs": {"gapsMs": [round(g, 3) for g in gaps[:MAX_RAW_PER_FIELD]]},
        "statusReplyMs": {"replies": reply_raw[:MAX_RAW_PER_FIELD]},
        "statusReplyP95Ms": {"replyMs": [round(r, 3) for r in replies[:MAX_RAW_PER_FIELD]]},
        "statusGapP95Ms": {"gapsMs": [round(g, 3) for g in gaps[:MAX_RAW_PER_FIELD]]},
        "statusGapMaxMs": {"gapsMs": [round(g, 3) for g in gaps[:MAX_RAW_PER_FIELD]]},
        "statusReplyCount": {"n": len(replies)},
    }
    values = {
        "statusPollMs": poll_ms,
        "statusReplyMs": reply,
        "statusReplyP95Ms": quantile(replies, 0.95),
        "statusGapP95Ms": quantile(gaps, 0.95),
        "statusGapMaxMs": max(gaps) if gaps else None,
        "statusReplyCount": len(replies),
    }
    return values, {"validity": info, "raw": raw}


def estimate_dir(samples: Sequence[Sample], edges: Sequence[dict],
                 sig_thr: float) -> Tuple[Optional[float], dict, dict]:
    signs: List[float] = []
    raw: List[dict] = []
    for e in edges:
        i = e["i"]
        attr = e["axis_name"]
        for j in range(i, min(i + 12, len(samples))):
            a = getattr(samples[j - 1], attr)
            b = getattr(samples[j], attr)
            if None in (a, b):
                continue
            d = b - a
            if abs(d) > sig_thr and d * e["sign"] > 0:
                signs.append(1.0 if d * e["sign"] > 0 else -1.0)
                raw.append({"t_ms": round(e["t_ms"], 3), "cmdSign": e["sign"],
                            "angleDeltaDeg": round(d, 5)})
                break
    valid = len(signs) >= 6 and all(s > 0 for s in signs)
    info = {"valid": valid,
            "reason": "angle response sign matches wire command in %d/%d edges"
            % (int(sum(signs)), len(signs)) if signs else "no response sign samples",
            "n": len(signs)}
    return (1.0 if valid else None), info, {"edges": raw[:MAX_RAW_PER_FIELD]}


# ---------------------------------------------------------------------------
# Output assembly.
# ---------------------------------------------------------------------------
def make_field(value: Optional[float], unit: str, source: str,
               raw: dict) -> dict:
    obj = {"value": round(value, 6) if isinstance(value, float) and
           math.isfinite(value) else value,
           "unit": unit,
           "source": source,
           "estimated": False,
           "rawSamples": raw}
    return obj


def build_model(parsed_list: List[Parsed], opt) -> dict:
    samples: List[Sample] = []
    for p in parsed_list:
        samples.extend(merge_samples(p))
    samples.sort(key=lambda s: s.t_ms)
    if not samples:
        raise SystemExit("no [PATH] target=/actual= or [PLANT] samples found in the logs")

    dates = sorted({d for p in parsed_list for d in p.dates})
    date = opt.source_date or (dates[0] if dates else
                               datetime.date.today().isoformat())
    source = "board measurement %s" % date

    # Detect the old, unsafe slew-unit interpretation: rates far above the
    # +/-30 deg/s wire limit are the fingerprint of 30 deg/FRAME firmware.
    cmds = [abs(s.cmd_yaw) for s in samples if s.cmd_yaw is not None]
    cmds += [abs(s.cmd_pitch) for s in samples if s.cmd_pitch is not None]
    peak = max(cmds) if cmds else 0.0
    spd = speeds(samples)
    rates = [abs(v) for pair in spd for v in pair if v is not None]
    peak_rate = max(rates) if rates else 0.0
    historical = opt.historical or peak_rate > 80.0 or peak > 60.0

    dt_ms, v_dt, r_dt = estimate_dt(samples)
    sig_thr = max(opt.sig_min_deg, 2.0 * (opt.quant_bin / 1e6))
    edges = find_edges(samples, sig_thr)
    ticks, v_delay, r_delay = estimate_delay(samples, edges, dt_ms, sig_thr, spd)
    tau, v_tau, r_tau = estimate_tau(samples, edges, ticks, dt_ms, spd, opt)
    wn, zeta, v_res, r_res = estimate_resonance(samples, edges, dt_ms, spd, opt)
    by, bp, v_bias, r_bias = estimate_bias(samples, dt_ms, opt)
    quant, v_quant, r_quant = estimate_quant(samples, opt)
    dir_sign, v_dir, r_dir = estimate_dir(samples, edges, sig_thr)
    status_vals, status_extra = estimate_status(
        Parsed(path_samples=[s for s in samples if s.origin != "plant"],
               polls_ms=[t for p in parsed_list for t in p.polls_ms]), opt)

    model: Dict[str, object] = {}
    validity: Dict[str, object] = {}
    model["dtS"] = make_field(dt_ms / 1000.0 if dt_ms else None, "s", source, r_dt)
    validity["dtS"] = v_dt
    model["delayTicks"] = make_field(ticks, "control ticks", source, r_delay)
    validity["delayTicks"] = v_delay
    model["rateTauS"] = make_field(tau, "s", source, r_tau)
    validity["rateTauS"] = v_tau
    model["resonanceWn"] = make_field(wn, "rad/s", source, r_res)
    validity["resonanceWn"] = dict(v_res)
    model["resonanceZeta"] = make_field(zeta, "dimensionless", source, r_res)
    validity["resonanceZeta"] = dict(v_res)
    model["biasYawDegS"] = make_field(by, "deg/s", source, r_bias)
    validity["biasYawDegS"] = dict(v_bias)
    model["biasPitchDegS"] = make_field(bp, "deg/s", source, r_bias)
    validity["biasPitchDegS"] = dict(v_bias)
    model["angleQuantDeg"] = make_field(quant, "deg", source, r_quant)
    validity["angleQuantDeg"] = v_quant
    # Cannot be measured from closed-loop traces without direct motion commands.
    for name, unit, reason in (
            ("cmdLimitDegS", "deg/s",
             "hardware saturation not excited safely; no direct speed command sent"),
            ("crossCoupling", "dimensionless",
             "requires independent single-axis step experiments")):
        model[name] = make_field(None, unit, source, {"reason": reason})
        validity[name] = {"valid": False, "reason": reason, "n": 0}
    model["dir"] = make_field(dir_sign, "+1/-1", source, r_dir)
    validity["dir"] = v_dir

    for name, value in status_vals.items():
        model[name] = make_field(value, "count" if name == "statusReplyCount" else "ms",
                                 source, status_extra["raw"][name])
        validity[name] = status_extra["validity"][name]

    metric_vals, metric_extra = estimate_metrics(
        [m for p in parsed_list for m in p.metrics])
    for name, value in metric_vals.items():
        model[name] = make_field(value, "count" if name == "metricCmdFlip" else "deg/s",
                                 source, metric_extra["raw"])
        validity[name] = metric_extra["validity"][name]

    if historical:
        note = ("historical log: peak rate %.1f deg/s at |cmd|=%.1f deg/s; "
                "old slew-unit bug suspected (30 deg/FRAME)"
                % (peak_rate, peak))
        if opt.historical:
            note = "user-marked historical log; values are diagnostics only"
        for key, info in validity.items():
            info["valid"] = False
            info["historicalInvalid"] = True
            info["reason"] = (info.get("reason", "") + "; " + note).strip("; ")

    global_raw = {
        "logFiles": [f for p in parsed_list for f in p.files],
        "lineCounts": {k: sum(p.counts.get(k, 0) for p in parsed_list)
                       for k in sorted({k for p in parsed_list for k in p.counts})},
        "wallSpan": [samples[0].wall, samples[-1].wall],
        "angleSamples": [{"t_ms": round(s.t_ms, 3), "yaw": s.yaw, "pitch": s.pitch,
                          "cmd_yaw": s.cmd_yaw, "cmd_pitch": s.cmd_pitch,
                          "axis": s.axis} for s in samples[:MAX_RAW_GLOBAL]],
        "rawTruncated": len(samples) > MAX_RAW_GLOBAL,
        "totalSamples": len(samples),
        "metrics": [m for p in parsed_list for m in p.metrics][:40],
        "autotune": [m for p in parsed_list for m in p.autotune][:40],
    }
    return {
        "_meta": {
            "harness": "Software/tests/platform_id/identify.py",
            "generatedUtc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
            "source": source,
            "historical": historical,
            "historicalNote": (
                "Numbers are computed from the supplied log but MUST NOT be "
                "copied into gsp_plant_sim.h while the old slew units are deployed."
                if historical else ""),
            "primaryTrace": (("[PATH] target=/actual= + onTrackerSpeed (50 Hz); "
                              "[PLANT] t/cmd/actual parsed as aligned cross-check")
                             if samples[0].origin != "plant" else
                             "[PLANT] t/cmd/actual only ([PATH] trace absent)"),
            "copyStep": "MANUAL: no code in this harness writes gsp_plant_sim.h",
        },
        **model,
        "validity": validity,
        "rawSamples": global_raw,
    }


def print_report(model: dict) -> None:
    print("=== GSP platform identification ===")
    print("source: %s  historical=%s" % (model["_meta"]["source"],
                                          model["_meta"]["historical"]))
    for name in ("dtS", "delayTicks", "rateTauS", "resonanceWn",
                 "resonanceZeta", "biasYawDegS", "biasPitchDegS",
                 "angleQuantDeg", "dir", "cmdLimitDegS", "crossCoupling",
                 "statusPollMs", "statusReplyMs", "statusReplyP95Ms",
                 "statusGapP95Ms", "statusGapMaxMs", "statusReplyCount",
                  "metricCmdFlip", "metricTvDegS"):
        f = model[name]
        v = model["validity"][name]
        print("  %-18s %-12s valid=%-5s n=%-4s %s" % (
            name, "null" if f["value"] is None else f["value"],
            v["valid"], v["n"], v["reason"]))
    if model["_meta"]["historicalNote"]:
        print("NOTE: " + model["_meta"]["historicalNote"])


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", action="append", required=True,
                    help="captured goen_*.log (repeatable); no board access")
    ap.add_argument("--out", default="model.json", help="output JSON (default: model.json)")
    ap.add_argument("--source-date", default=None,
                    help="override the board measurement date (YYYY-MM-DD)")
    ap.add_argument("--historical", action="store_true",
                    help="force validity=false even if saturation is not visible")
    ap.add_argument("--hold-rate", type=float, default=0.01,
                    help="stationary Hold threshold, deg/s (default: 0.01)")
    ap.add_argument("--sig-min-deg", type=float, default=0.02,
                    help="minimum significant angle change, deg (default: 0.02)")
    ap.add_argument("--quant-bin", type=float, default=10.0,
                    help="quantization histogram bin, micro-deg (default: 10)")
    ap.add_argument("--print-resolution", type=float, default=100.0,
                    help="Qt << float print resolution, micro-deg (default: 100)")
    ap.add_argument("--tau-window", type=int, default=12,
                    help="samples in the tau fit window (default: 12)")
    ap.add_argument("--resonance-window", type=int, default=24,
                    help="samples in the resonance window (default: 24)")
    ap.add_argument("--res-half", type=int, default=4,
                    help="detrending moving-average half-width (default: 4)")
    ap.add_argument("--min-r2", type=float, default=0.60,
                    help="minimum R^2 for a tau fit (default: 0.60)")
    ap.add_argument("--reply-max-ms", type=float, default=100.0,
                    help="max poll->angle-change time, ms (default: 100)")
    opt = ap.parse_args(argv)

    parsed = [parse_log(p) for p in opt.log]
    model = build_model(parsed, opt)
    out_path = os.path.abspath(opt.out)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as fh:
        json.dump(model, fh, ensure_ascii=False, indent=2, allow_nan=False)
        fh.write("\n")
    print_report(model)
    print("wrote %s" % out_path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
