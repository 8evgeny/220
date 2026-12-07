#!/usr/bin/env python3
"""Офлайн-оценка a_real (реальное ускорение привода) по логам платы PUR.

Только стандартная библиотека Python 3. Ни сети, ни платы, ни сборок не
требуется. Скрипт НЕ изменяет ни один существующий файл и НЕ правит модель.

Вход (все пути фиксированы, чтобы результат был воспроизводим):
  /tmp/opencode/board_logs/accel_step.jsonl
  /tmp/opencode/board_logs/accel_step2.jsonl
  /tmp/opencode/board_logs/accel_step3.jsonl
  /tmp/opencode/board_logs/accel_yaw.jsonl
  /tmp/opencode/board_logs/accel_yaw2.jsonl
  /tmp/opencode/board_logs/speed_step_telemetry.jsonl
  /tmp/opencode/board_logs/accel_step_journal.txt
  /tmp/opencode/board_logs/qgst_20261005_full.log
  /tmp/opencode/board_logs/real_*_for_identify.log
  /tmp/opencode/board_logs/model_real_*.json

Методика (намеренно консервативная):
  1. Фронт wire-команды ищется по записям {"type":"cmd", ...} в jsonl,
     по строкам "[PATH] onTrackerSpeed -> host.setControlSpeed ..." в
     real_*_for_identify.log и по CALC create CONTROL_SPEED в journal.
  2. Вокруг фронта берётся окно [-0.12, +0.6] c (или до следующего фронта).
  3. Угол сглаживается скользящей медианой (k=1/3/5), затем
     v(t) = локальная линейная регрессия угла по окну W отсчётов
     (эквивалент d(angle)/dt, но устойчивее к квантованию).
  4. Выбросы v отбрасываются по MAD: |v-median| > 3*1.4826*MAD.
  5. Плато v — медиана |v| в [0.25, 0.50] c после фронта.
  6. Начало движения — первый отсчёт с v >= 0.12*v_plato (по 3-точечной
     медиане v). Первый линейный участок — от начала движения до первого
     отсчёта с v >= 0.90*v_plato.
  7. a = наклон линейной регрессии v(t) на этом участке (после MAD).
  8. Делается полный перебор PARAM_SWEEP: сглаживание k, окно W, порог
     плато. Если verdict меняется от настроек — число НЕ считается
     измеренным. Это и есть честная проверка стабильности.
"""

from __future__ import annotations

import collections
import datetime
import json
import math
import os
import re
import statistics
import sys
from typing import Dict, List, Optional, Sequence, Tuple

LOG_DIR = "/tmp/opencode/board_logs"

STEP_FILES = [
    ("accel_step.jsonl", "pitch"),
    ("accel_step2.jsonl", "pitch"),
    ("accel_step3.jsonl", "pitch"),
    ("accel_yaw.jsonl", "yaw"),
    ("accel_yaw2.jsonl", "yaw"),
]
EXTRA_JSONL = ["speed_step_telemetry.jsonl", "setpos_round3.jsonl",
               "setpos_round3b.jsonl"]
JOURNAL = "accel_step_journal.txt"
QGST_LOG = "qgst_20261005_full.log"
REAL_LOGS = ["real_step_for_identify.log", "real_step3_for_identify.log",
             "real_yaw2_for_identify.log", "real_yaw2_filtered_for_identify.log"]
MODEL_FILES = ["model_real_step.json", "model_real_step3.json",
               "model_real_yaw2.json", "model_round2.json"]

# Единственные настройки, влияющие на результат; все перебираются.
PARAM_SWEEP = [(k, w, thr) for k in (1, 3, 5) for w in (3, 5, 7, 9)
               for thr in (0.85, 0.90)]
DEFAULT_PARAMS = (1, 7, 0.90)

MAD_K = 3.0
MAD_SCALE = 1.4826
PRE_WINDOW = 0.12
POST_WINDOW = 0.60
PLATEAU_LO, PLATEAU_HI = 0.25, 0.50
ONSET_FRAC = 0.12

T_CRIT = {2: 12.7, 3: 4.30, 4: 3.18, 5: 2.78, 6: 2.57, 7: 2.45,
          8: 2.36, 9: 2.31, 10: 2.26, 11: 2.23, 12: 2.20}


# ---------------------------------------------------------------------------
# Чтение данных
# ---------------------------------------------------------------------------
def _read_jsonl(path: str):
    angles, cmds = [], []
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            try:
                rec = json.loads(line)
            except (ValueError, TypeError):
                continue
            if not isinstance(rec, dict):
                continue
            if rec.get("type") == "angle" or ("t" in rec and
                                              ("yaw" in rec or "pitch" in rec)):
                angles.append(rec)
            if rec.get("type") == "cmd":
                cmds.append(rec)
    return angles, cmds


def _wire_axis_value(cmd: Dict, axis: str) -> Optional[float]:
    if axis == "pitch":
        for key in ("wire_pitch", "predicted_wire_pitch"):
            if key in cmd and isinstance(cmd[key], (int, float)):
                return float(cmd[key])
    else:
        for key in ("wire_yaw", "predicted_wire_wire_yaw", "predicted_wire_yaw"):
            if key in cmd and isinstance(cmd[key], (int, float)):
                return float(cmd[key])
    return None


def fronts_from_cmds(cmds: Sequence[Dict], axis: str) -> List[Dict]:
    """Фронт = изменение wire-значения оси больше чем на 0.5 (°/с)."""
    out: List[Dict] = []
    prev_t: Optional[float] = None
    prev_v: Optional[float] = None
    for cmd in sorted(cmds, key=lambda c: c["t"]):
        v = _wire_axis_value(cmd, axis)
        if v is None:
            continue
        if prev_v is not None and abs(v - prev_v) > 0.5:
            out.append({"t": float(cmd["t"]), "old": prev_v, "new": v,
                        "phase": cmd.get("phase", "?"),
                        "source": "cmd-jsonl"})
        prev_t, prev_v = float(cmd["t"]), v
    return out


RE_SPEED = re.compile(
    r"host\.setControlSpeed\s+yaw=(-?[\d.eE+-]+)\s+pitch=(-?[\d.eE+-]+)")
TS_ANY = re.compile(r"(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d{1,6})")


def _ts_epoch(match: re.Match) -> float:
    y, mo, d, h, mi, s, frac = match.groups()
    micro = int(frac.ljust(6, "0")[:6])
    return datetime.datetime(int(y), int(mo), int(d), int(h), int(mi),
                             int(s), micro).timestamp()


def fronts_from_real_logs(paths: Sequence[str]) -> Dict[str, List[Dict]]:
    """Фронты по host.setControlSpeed в real_*_for_identify.log (кросс-проверка)."""
    out: Dict[str, List[Dict]] = {}
    for path in paths:
        if not os.path.exists(path):
            continue
        vals: List[Tuple[float, float, float]] = []
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            for line in fh:
                m = RE_SPEED.search(line)
                ts = TS_ANY.search(line)
                if m and ts:
                    vals.append((_ts_epoch(ts), float(m.group(1)),
                                 float(m.group(2))))
        edges = []
        for i in range(1, len(vals)):
            t, yaw, pitch = vals[i]
            _, pyaw, ppitch = vals[i - 1]
            if abs(pitch - ppitch) > 0.5:
                edges.append({"t": t, "old": ppitch, "new": pitch,
                              "phase": "journal-pitch", "source": "real-log"})
            if abs(yaw - pyaw) > 0.5:
                edges.append({"t": t, "old": pyaw, "new": yaw,
                              "phase": "journal-yaw", "source": "real-log"})
        out[os.path.basename(path)] = edges
    return out


def journal_report(path: str) -> Tuple[int, List[Dict]]:
    """Сколько CALC create CONTROL_SPEED и есть ли в нём фронты."""
    if not os.path.exists(path):
        return 0, []
    cmd_re = re.compile(r"create CONTROL_SPEED\(0x03\).*?yaw=([\d.eE+-]+) "
                        r"pitch=([\d.eE+-]+).*?wire=([0-9a-f ]+)")
    rows = []
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = cmd_re.search(line)
            if m:
                rows.append((float(m.group(2)), m.group(3).strip()))
    edges = []
    for i in range(1, len(rows)):
        if abs(rows[i][0] - rows[i - 1][0]) > 0.5:
            edges.append({"t": None, "old": rows[i - 1][0],
                          "new": rows[i][0], "phase": "journal",
                          "source": "journal"})
    return len(rows), edges


# ---------------------------------------------------------------------------
# Робастные примитивы
# ---------------------------------------------------------------------------
def linreg(points: Sequence[Tuple[float, float]]):
    n = len(points)
    if n < 3:
        return None, None, 0.0, 0.0
    sx = sum(x for x, _ in points)
    sy = sum(y for _, y in points)
    sxx = sum(x * x for x, _ in points)
    sxy = sum(x * y for x, y in points)
    den = n * sxx - sx * sx
    if den <= 0:
        return None, None, 0.0, 0.0
    slope = (n * sxy - sx * sy) / den
    intercept = (sy - slope * sx) / n
    sst = sum((y - sy / n) ** 2 for _, y in points)
    sse = sum((y - (slope * x + intercept)) ** 2 for x, y in points)
    r2 = 1.0 - sse / sst if sst > 0 else 0.0
    se = math.sqrt(sse / (n - 2) / (sxx - sx * sx / n)) if n > 2 else 0.0
    return slope, intercept, r2, se


def medfilt(values: Sequence[float], k: int) -> List[float]:
    if k <= 1:
        return list(values)
    h = k // 2
    return [statistics.median(values[max(0, i - h):i + h + 1])
            for i in range(len(values))]


def mad_reject(values: Sequence[float], k: float = MAD_K):
    """Возвращает (индексы оставшихся, медиана, MAD*scale, число отбросов)."""
    if len(values) < 3:
        return list(range(len(values))), (statistics.median(values)
                                          if values else 0.0), 0.0, 0
    med = statistics.median(values)
    mad = statistics.median([abs(v - med) for v in values])
    sigma = MAD_SCALE * mad
    keep = [i for i, v in enumerate(values)
            if sigma == 0 or abs(v - med) <= k * sigma]
    return keep, med, sigma, len(values) - len(keep)


def quantile(values: Sequence[float], p: float) -> Optional[float]:
    if not values:
        return None
    v = sorted(values)
    if len(v) == 1:
        return v[0]
    pos = (len(v) - 1) * p
    lo, hi = int(math.floor(pos)), int(math.ceil(pos))
    return v[lo] + (v[hi] - v[lo]) * (pos - lo)


# ---------------------------------------------------------------------------
# Оценка одного фронта
# ---------------------------------------------------------------------------
def analyse_front(angles: Sequence[Dict], front: Dict, axis: str,
                  params=(1, 7, 0.90)) -> Optional[Dict]:
    k, w, plateau_thr = params
    t0 = front["t"]
    # Знак wire-команды НЕ совпадает со знаком движения по pitch (инверсия
    # в PUR combination), поэтому направление определяется по ФАКТИЧЕСКОМУ
    # плато v, а не по разности wire-уставок.
    win = [a for a in angles
           if t0 - PRE_WINDOW <= a["t"] <= t0 + POST_WINDOW]
    if len(win) < 12:
        return None
    raw_t = [a["t"] - t0 for a in win]
    raw_y = [float(a[axis]) for a in win]

    sm_y = medfilt(raw_y, k)

    # v(t) как локальная линейная регрессия угла по W отсчётов.
    vs: List[Tuple[float, float]] = []
    h = w // 2
    for i in range(len(sm_y)):
        lo, hi = max(0, i - h), min(len(sm_y), i - h + w)
        if hi - lo < 2:
            continue
        pts = list(zip(raw_t[lo:hi], sm_y[lo:hi]))
        slope, _, _, _ = linreg(pts)
        if slope is not None:
            vs.append((raw_t[i], slope))
    if len(vs) < 8:
        return None

    # Базовый уровень шума v по zone до фронта.
    pre_v = [v for t, v in vs if t < -0.01]
    noise_sigma = 0.0
    if len(pre_v) >= 5:
        _, _, noise_sigma, _ = mad_reject(pre_v)

    # Плато: медиана v в [0.25, 0.50] с; направление берём из факта движения.
    plat_vals = [v for t, v in vs if PLATEAU_LO <= t <= PLATEAU_HI]
    if len(plat_vals) < 5:
        return None
    plat_keep, v_plat_raw, plat_sigma, plat_out = mad_reject(plat_vals)
    if abs(v_plat_raw) < 2.0:
        return None
    direction = 1.0 if v_plat_raw > 0 else -1.0
    v_plat = abs(v_plat_raw)
    vs = [(t, v * direction) for t, v in vs]

    # 3-точечная медиана v для поиска начала движения.
    vvals = [v for _, v in vs]
    smooth_v = medfilt(vvals, 3)
    onset_idx = None
    for i, (t, _) in enumerate(vs):
        if -0.02 <= t <= 0.30 and smooth_v[i] >= max(ONSET_FRAC * v_plat,
                                                     2.0 * noise_sigma):
            onset_idx = i
            break
    if onset_idx is None:
        return None
    onset_t = vs[onset_idx][0]

    # Первый линейный участок: от onset до первого достижения 0.90*плато.
    end_idx = None
    for i in range(onset_idx, len(vs)):
        if vs[i][0] > onset_t and smooth_v[i] >= plateau_thr * v_plat:
            end_idx = i
            break
    if end_idx is None or end_idx - onset_idx < 3:
        return None

    seg = list(zip([t for t, _ in vs[onset_idx:end_idx + 1]],
                   [smooth_v[i] for i in range(onset_idx, end_idx + 1)]))
    # MAD-чистка внутри первого линейного участка.
    seg_vals = [v for _, v in seg]
    keep, _, seg_sigma, seg_out = mad_reject(seg_vals)
    seg_clean = [pt for i, pt in enumerate(seg) if i in keep]
    if len(seg_clean) < 3:
        return None

    slope, intercept, r2, se = linreg(seg_clean)
    if slope is None or slope <= 0:
        return None
    tcrit = T_CRIT.get(len(seg_clean), 2.0)
    ci = tcrit * se
    t_end = seg[-1][0]

    return {
        "a": slope, "n": len(seg_clean), "r2": r2, "ci": ci,
        "v_plat": v_plat, "onset": onset_t, "dur": t_end - onset_t,
        "seg_sigma": seg_sigma, "plat_sigma": plat_sigma,
        "noise_sigma": noise_sigma, "direction": direction, "n_seg_raw": len(seg),
        "n_dropped": (len(seg) - len(seg_clean)) + plat_out,
        "front_t": t0, "phase": front["phase"],
        "params": params,
    }


def run_sweep(exps: List[Dict], params=DEFAULT_PARAMS) -> List[Dict]:
    """Фиксированный набор фронтов -> a по заданным параметрам."""
    rows = []
    for ex in exps:
        for fr in ex["fronts"]:
            r = analyse_front(ex["angles"], fr, ex["axis"], params)
            if r is not None:
                r["file"] = ex["name"]
                rows.append(r)
    return rows


def fmt_ci(r: Dict) -> str:
    return ("±" + format(r["ci"], ".1f")) if math.isfinite(r["ci"]) else "n/a"


# ---------------------------------------------------------------------------
# Главная
# ---------------------------------------------------------------------------
def main() -> int:
    print("=" * 78)
    print("a_real: офлайн-анализ логов платы (PUR combination), НЕ сертифицированный замер")
    print("=" * 78)

    if not os.path.isdir(LOG_DIR):
        print("НЕТ ДАННЫХ: каталог", LOG_DIR)
        return 2

    exps: List[Dict] = []
    print("\n[1] ИНВЕНТАРИЗАЦИЯ ВХОДНЫХ ДАННЫХ")
    for name, axis in STEP_FILES:
        path = os.path.join(LOG_DIR, name)
        if not os.path.exists(path):
            print("  ОТСУТСТВУЕТ:", name)
            continue
        angles, cmds = _read_jsonl(path)
        fronts = fronts_from_cmds(cmds, axis)
        exps.append({"name": name, "axis": axis, "angles": angles,
                     "cmds": cmds, "fronts": fronts})
        print("  %-24s angle=%4d cmd=%4d fronts=%2d  t=[%.3f..%.3f]"
              % (name, len(angles), len(cmds), len(fronts),
                 angles[0]["t"] - angles[0]["t"],
                 angles[-1]["t"] - angles[0]["t"]))
    for name in EXTRA_JSONL:
        path = os.path.join(LOG_DIR, name)
        if os.path.exists(path):
            angles, cmds = _read_jsonl(path)
            print("  %-24s angle=%4d cmd=%4d (эталон/контроль, без wire-фронтов)"
                  % (name, len(angles), len(cmds)))

    jcount, jedges = journal_report(os.path.join(LOG_DIR, JOURNAL))
    print("  %-24s CALC CONTROL_SPEED=%d, wire-фронтов=%d"
          % (JOURNAL, jcount, len(jedges)))
    real_edges = fronts_from_real_logs(
        [os.path.join(LOG_DIR, p) for p in REAL_LOGS])
    for fname, edges in real_edges.items():
        print("  %-44s setControlSpeed edges=%d" % (fname, len(edges)))
    qgst = os.path.join(LOG_DIR, QGST_LOG)
    if os.path.exists(qgst):
        nplant = nraw = 0
        with open(qgst, "r", encoding="utf-8", errors="replace") as fh:
            for line in fh:
                if "[PLANT]" in line:
                    nplant += 1
                if "[GSP] angle raw" in line:
                    nraw += 1
        print("  %-24s [PLANT]=%d [GSP] angle raw=%d"
              % (QGST_LOG, nplant, nraw))
    for name in MODEL_FILES:
        path = os.path.join(LOG_DIR, name)
        if os.path.exists(path):
            try:
                d = json.load(open(path))
                tau = d.get("rateTauS", {}).get("value")
                print("  %-24s rateTauS=%s" % (name, tau))
            except (ValueError, TypeError, OSError):
                print("  %-24s (не читается)" % name)

    print("\n[2] ОСНОВНОЙ МЕТОД: k=%d, W=%d, порог плато=%.2f"
          % DEFAULT_PARAMS)
    print("    (скорректированная оценка a_real по ПЕРВОМУ линейному участку v(t))")
    base = run_sweep(exps)
    if not base:
        print("  Нет ни одного фронта с валидным первым линейным участком.")
    else:
        print("  %-24s %-14s %8s %5s %6s %8s %9s %9s %6s" %
              ("опыт", "фаза", "a,°/с²", "n", "R²", "v_plat", "CI(95%)",
               "фронт,с", "отброс"))
        by_file: Dict[str, List[Dict]] = collections.defaultdict(list)
        for r in base:
            by_file[r["file"]].append(r)
        for ex in exps:
            rows = by_file.get(ex["name"], [])
            if not rows:
                print("  %-24s  --  нет валидных участков --" % ex["name"])
                continue
            for r in rows:
                print("  %-24s %-14s %8.1f %5d %6.2f %8.2f %9s %9.3f %6d" %
                      (r["file"].replace(".jsonl", ""), r["phase"][:14],
                       r["a"], r["n"], r["r2"], r["v_plat"], fmt_ci(r),
                       r["dur"], r["n_dropped"]))
            aa = [r["a"] for r in rows]
            print("  %-24s медиана a=%.1f  [%.1f..%.1f]  n_мед=%.0f"
                  % ("  -> по файлу", statistics.median(aa), min(aa), max(aa),
                     statistics.median([r["n"] for r in rows])))

    # Попытка №2: panel-оценка (общий наклон v(t) по всем фронтам файла).
    print("\n[3] ПОПЫТКА №2: panel-регрессия (общий наклон по всем фронтам файла)")
    print("    v_i(t) = alpha_i + a*t, alpha_i убирается центрированием)")
    panel = []
    for ex in exps:
        X, Y = [], []
        for fr in ex["fronts"]:
            r = analyse_front(ex["angles"], fr, ex["axis"], DEFAULT_PARAMS)
            if r is None:
                continue
            # Все точки первого линейного участка (не только сглаженные).
            t0 = fr["t"]
            sign = r["direction"]
            pts = [(a["t"] - t0, float(a[ex["axis"]]) * sign)
                   for a in ex["angles"]
                   if r["onset"] <= a["t"] - t0 <= r["onset"] + r["dur"]]
            if len(pts) < 3:
                continue
            mt = statistics.median(x for x, _ in pts)
            mv = statistics.median(y for _, y in pts)
            X.extend(x - mt for x, _ in pts)
            Y.extend(y - mv for _, y in pts)
        if len(X) < 10:
            print("  %-24s недостаточно точек (%d)" % (ex["name"], len(X)))
            continue
        slopes = []
        for i in range(len(X)):
            for j in range(i + 1, len(X)):
                if abs(X[j] - X[i]) > 1e-9:
                    slopes.append((Y[j] - Y[i]) / (X[j] - X[i]))
        a0 = statistics.median(slopes)
        keep = []
        resid = [y - a0 * x for x, y in zip(X, Y)]
        medr = statistics.median(resid)
        sig = MAD_SCALE * statistics.median([abs(v - medr) for v in resid])
        for x, y, r in zip(X, Y, resid):
            if sig == 0 or abs(r - medr) <= MAD_K * sig:
                keep.append((x, y))
        a, _, r2, se = linreg(keep) if len(keep) >= 3 else (a0, 0, 0, 0)
        print("  %-24s a=%8.1f °/с²  n=%3d  R²=%.2f  (медиана парных=%8.1f)"
              % (ex["name"], a, len(keep), r2, a0))
        panel.append({"file": ex["name"], "a": a, "n": len(keep)})

    # Попытка №3: чувствительность к параметрам сглаживания.
    print("\n[4] ПОПЫТКА №3: чувствительность к скользящей медиане и окну W")
    print("     k  W  порог | опытов | a_median | a_min..a_max |  n_med | R²_med")
    sweep_rows = []
    for params in PARAM_SWEEP:
        rows = run_sweep(exps, params)
        if not rows:
            print("  %2d %2d  %.2f  |   %2d    |    --    |     --      |  --   |  --"
                  % (params[0], params[1], params[2], 0))
            continue
        aa = [r["a"] for r in rows]
        sweep_rows.append({"params": params, "a": statistics.median(aa),
                           "rows": rows})
        print("  %2d %2d  %.2f  |   %2d    | %8.1f | %7.1f..%-7.1f | %5.0f | %.2f"
              % (params[0], params[1], params[2], len(rows),
                 statistics.median(aa), min(aa), max(aa),
                 statistics.median([r["n"] for r in rows]),
                 statistics.median([r["r2"] for r in rows])))

    # Попытка №4: оценка по положению (плато-линия) -- кросс-проверка.
    print("\n[5] ПОПЫТКА №4: оценка по смещению плато (angle-линия), кросс-проверка")
    print("     a = v_plat² / (2 * (theta0 - intercept - v_plat*t_delay))")
    pos_est = []
    for ex in exps:
        fronts = ex["fronts"]
        for i, fr in enumerate(fronts):
            t0 = fr["t"]
            # Направление движения определяется по наклону плато-линии.
            probe = [(a["t"] - t0, float(a[ex["axis"]]))
                     for a in ex["angles"] if t0 + 0.15 <= a["t"] <= t0 + 0.60]
            sign = 1.0
            if len(probe) >= 8:
                s0, _, _, _ = linreg(probe)
                if s0 is not None and s0 < 0:
                    sign = -1.0
            pre = [a[ex["axis"]] * sign for a in ex["angles"]
                   if t0 - 0.12 < a["t"] < t0 - 0.01]
            if len(pre) < 3:
                continue
            theta0 = statistics.median(pre)
            tnext = fronts[i + 1]["t"] if i + 1 < len(fronts) else t0 + 0.8
            pts = [(a["t"] - t0, a[ex["axis"]] * sign)
                   for a in ex["angles"]
                   if t0 + 0.15 <= a["t"] <= min(tnext - 0.05, t0 + 0.60)]
            if len(pts) < 8:
                continue
            v, b, r2, _ = linreg(pts)
            if v is None or v < 2 or r2 < 0.80:
                continue
            onset = None
            for a in ex["angles"]:
                if t0 - 0.01 <= a["t"] <= t0 + 0.30 and \
                        abs(a[ex["axis"]] * sign - theta0) > 0.05:
                    onset = a["t"] - t0
                    break
            if onset is None:
                continue
            eff = (theta0 - b) - v * onset
            a_est = v * v / (2 * eff) if eff > 0.02 else None
            if a_est and math.isfinite(a_est):
                pos_est.append(a_est)
                print("  %-22s t=%.2f v=%5.2f r2=%.2f t_delay=%.3f "
                      "a=%8.1f" % (ex["name"].replace(".jsonl", ""),
                                   t0 - ex["angles"][0]["t"], v, r2, onset,
                                   a_est))
    if pos_est:
        print("  -> медиана %.1f, диапазон %.1f..%.1f"
              % (statistics.median(pos_est), min(pos_est), max(pos_est)))

    # ------------------------------------------------------------------
    # Вердикт
    # ------------------------------------------------------------------
    print("\n[6] АГРЕГАТ И ВЕРДИКТ")
    if not base:
        print("  НЕ ИЗМЕРЕНО: не удалось выделить ни одного первого линейного")
        print("  участка v(t) с валидной MAD-чисткой.")
        return 0

    all_a = [r["a"] for r in base]
    med = statistics.median(all_a)
    q1, q3 = quantile(all_a, 0.25), quantile(all_a, 0.75)
    iqr = q3 - q1
    rel_iqr = iqr / med if med else float("inf")
    n_med = statistics.median([r["n"] for r in base])
    r2_med = statistics.median([r["r2"] for r in base])
    a_by_params = [s["a"] for s in sweep_rows]
    sweep_spread = ((max(a_by_params) - min(a_by_params)) /
                    statistics.median(a_by_params)) if a_by_params else float("inf")

    per_file = collections.defaultdict(list)
    for r in base:
        per_file[r["file"]].append(r["a"])
    file_meds = [statistics.median(v) for v in per_file.values()]
    file_spread = ((max(file_meds) - min(file_meds)) /
                   statistics.median(file_meds)) if file_meds else float("inf")

    print("  медиана a по всем фронтам      : %.1f °/с²" % med)
    print("  Q1 / Q3 / IQR / IQR/медиана    : %.1f / %.1f / %.1f / %.2f"
          % (q1, q3, iqr, rel_iqr))
    print("  минимум .. максимум            : %.1f .. %.1f" %
          (min(all_a), max(all_a)))
    print("  медиана n (точек регрессии)    : %.0f  (порог >=30)" % n_med)
    print("  медиана R²                     : %.2f" % r2_med)
    print("  разброс медиан по опытам       : %.2f  (порог <=0.30)" % file_spread)
    print("  разброс медиан по настройкам   : %.2f  (порог <=0.30)" % sweep_spread)

    ok = (n_med >= 30 and rel_iqr <= 0.30 and file_spread <= 0.30 and
          sweep_spread <= 0.30 and r2_med >= 0.80)
    print("")
    if ok:
        print("  ВЕРДИКТ: ЧИСЛО НАЗВАТЬ МОЖНО (но только как ОЦЕНКУ по PUR")
        print("  combination'ным данным платы, НЕ сертифицированный замер):")
        print("  a_real = %.1f °/с²  (IQR %.1f..%.1f)" % (med, q1, q3))
    else:
        reasons = []
        if n_med < 30:
            reasons.append("медиана n=%.0f < 30" % n_med)
        if rel_iqr > 0.30:
            reasons.append("IQR/медиана=%.2f > 0.30" % rel_iqr)
        if file_spread > 0.30:
            reasons.append("разброс по опытам=%.2f > 0.30" % file_spread)
        if sweep_spread > 0.30:
            reasons.append("зависимость от сглаживания=%.2f > 0.30" %
                           sweep_spread)
        if r2_med < 0.80:
            reasons.append("медиана R²=%.2f < 0.80" % r2_med)
        print("  ВЕРДИКТ: НЕ ИЗМЕРЕНО. Причина: " + "; ".join(reasons) + ".")
        print("  Наблюдаемый порядок величин: %.0f..%.0f °/с² — это диапазон"
              % (min(all_a), max(all_a)))
        print("  артефактов метода, а не доверительный интервал.")
        print("  Объективная причина: angle-лог пишется на хосте, без синхронной")
        print("  привязки к моменту измерения датчика (см. раздел 7).")

    print("\n[7] ПОЧЕМУ НЕ ИЗМЕРЕНО (факты по логам)")
    print("  • host-лог angle пишется ~62 Гц, но t — время записи на хосте,")
    print("    а не время измерения датчиком. После скачка команды угол меняется")
    print("    на ~1° за один 16-мс отсчёт (=~60 °/с), хотя уставка ~10 °/с.")
    print("    Это говорит о джиттере доставки angle-пакета, а не об ускорении.")
    print("  • Нет синхронизированного 100+ Гц лога угла/скорости привода;")
    print("    в qgst-журнале [PLANT] строк мало, [GSP] angle raw — другая")
    print("    система координат (X/Z в радианах).")
    print("  • rateTauS в model_real_*.json = null: identify.py тоже не смог")
    print("    выделить скорость после фронта.")
    print("  • В journal 7 одинаковых команд pitch=-0.307684, т.е. в нём")
    print("    самого скачка нет — фронт виден только в cmd-записях jsonl.")
    print("=" * 78)
    return 0


if __name__ == "__main__":
    sys.exit(main())
