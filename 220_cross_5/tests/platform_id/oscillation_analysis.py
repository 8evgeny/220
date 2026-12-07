#!/usr/bin/env python3
"""
Детерминированный анализ сырых логов больших ходов на автоколебания.

Только stdlib. Плата не трогается. Вход: /tmp/opencode/board_logs по умолчанию.

MAPПИНГ ОСЕЙ (см. LARGE_MOVE_BOARD_FIX.md:73 и GyroPlatformHandler.cpp):
  * [GSP] angle raw X == telemetry "pitch"; внутренний pitch контура == -X.
  * yaw (Z) совпадает по знаку с telemetry "yaw".
  * [PATH] SETPOS virtual/actual/errDeg = (yaw, pitch_internal);
    errDeg = target - actual (обе оси).
  * [PATH] SETPOS stepWithError errDeg = (-errYaw, -errPitch);
    cmdToGsp = (yaw_cmd, pitch_cmd) в тех же внутренних осях.
  * onTrackerSpeed -> host.setControlSpeed yaw=/pitch= дублирует cmdToGsp
    (в HOLDPOS bias=OFF, trapezoid не применяется).
  * ВЕРТИКАЛЬ ПОЛЬЗОВАТЕЛЯ = внутренний pitch = вторая компонента errDeg/cmdToGsp
    = -telemetry.pitch. Знак телеметрического pitch ПРОТИВОПОЛОЖЕН знаку
    внутренней ошибки/команды.

Методика: см. OSCILLATION_ANALYSIS.md рядом с этим файлом.
"""

from __future__ import annotations

import argparse
import calendar
import datetime as _dt
import json
import math
import re
import statistics
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

N = r"([-+]?\d*\.?\d+(?:[eE][-+]?\d+)?)"
TS = r"(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)"

RE_VIRTUAL = re.compile(
    r"^" + TS + r" .*\[PATH\] SETPOS virtual=" + N + r"/" + N
    + r" actual=" + N + r"/" + N + r" errDeg=" + N + r"/" + N
    + r" clamped=(\w+)/(\w+) feed=" + N + r"/" + N + r" hold=(true|false)"
)
RE_STEP = re.compile(
    r"^" + TS + r" .*\[PATH\] SETPOS stepWithError: errDeg=" + N + r"/" + N
    + r" feedDegS=" + N + r"/" + N + r" period=\d+ ch=0x[0-9a-fA-F]+"
    + r" cmdToGsp=" + N + r"/" + N
)
RE_SPEED = re.compile(
    r"^" + TS + r" .*\[PATH\] onTrackerSpeed -> host\.setControlSpeed yaw="
    + N + r" pitch=" + N
)
RE_DONE = re.compile(r"^" + TS + r" .*\[METRIC\] scenario=SETPOS done=1")
RE_HOLD_DONE = re.compile(
    r"^" + TS + r" .*\[HOLDPOS\] SETPOS completed, holding commanded target yaw "
    + N + r" pitch " + N
)
RE_HOLD = re.compile(r"^" + TS + r" .*\[HOLDPOS\] yaw " + N + r" pitch " + N + r" ")
RE_GSP = re.compile(r"^" + TS + r" .*\[GSP\] angle raw X=\s*" + N + r" Z=\s*" + N)
RE_SETPOS_START = re.compile(
    r"^" + TS + r' .*\[SETPOS\] yaw ' + N + r' -> ' + N + r' pitch ' + N + r' -> ' + N
)

AXES = ("yaw", "pitch")
AXIS_LABEL = {
    "yaw": "горизонталь / yaw (Z)",
    "pitch": "ВЕРТИКАЛЬ / pitch_internal (-X)",
}
FIELD_IDX = {"yaw": 0, "pitch": 1}

MIN_WINDOW_S = 2.0          # минимум секунд после done()/hold=true
TAIL_S = 2.0                # «хвост» окна для отделения затухания от автоколебания
MAD_K = 6.0                 # робастный порог по MAD приращений телеметрии
SIGN_REL = 0.05             # порог знаковой смены = 5% от p2p
SIGN_ABS_DEG = 0.01         # абсолютный порог для углов, deg
SIGN_ABS_CMD = 0.02         # абсолютный порог для команд, deg/s


def board_ts(text: str) -> float:
    """Наивное время платы -> epoch без зависимости от локального TZ."""
    dt = _dt.datetime.strptime(text, "%Y-%m-%d %H:%M:%S.%f")
    return calendar.timegm(dt.timetuple()) + dt.microsecond / 1e6


def fmt_clock(t: float) -> str:
    return _dt.datetime.fromtimestamp(t, _dt.timezone.utc).strftime("%H:%M:%S.%f")[:-3]


@dataclass
class Virtual:
    t: float
    virtual: Tuple[float, float]
    actual: Tuple[float, float]
    err: Tuple[float, float]
    feed: Tuple[float, float]
    hold: bool


@dataclass
class Step:
    t: float
    err: Tuple[float, float]        # -errYaw / -errPitch
    feed: Tuple[float, float]
    cmd: Tuple[float, float]        # cmdToGsp yaw / pitch


@dataclass
class Speed:
    t: float
    cmd: Tuple[float, float]        # host.setControlSpeed yaw / pitch


@dataclass
class BoardLog:
    name: str
    virtual: List[Virtual] = field(default_factory=list)
    steps: List[Step] = field(default_factory=list)
    speeds: List[Speed] = field(default_factory=list)
    done: Optional[float] = None
    hold_done: Optional[float] = None
    retargets: List[Tuple[float, float, float]] = field(default_factory=list)
    gsp: List[Tuple[float, float, float]] = field(default_factory=list)  # t, X, Z
    setpos_start: Optional[float] = None


@dataclass
class Tel:
    rows: List[Tuple[float, float, float]]   # t, yaw, pitch(=X)
    rejected: Tuple[int, int]                # по yaw / по pitch
    mad: Tuple[float, float]


def parse_board(path: Path) -> BoardLog:
    out = BoardLog(name=path.name.replace("_board.log", ""))
    with path.open("r", errors="replace") as fh:
        for line in fh:
            m = RE_VIRTUAL.match(line)
            if m:
                g = m.groups()
                out.virtual.append(Virtual(
                    t=board_ts(g[0]),
                    virtual=(float(g[1]), float(g[2])),
                    actual=(float(g[3]), float(g[4])),
                    err=(float(g[5]), float(g[6])),
                    feed=(float(g[9]), float(g[10])),
                    hold=g[11] == "true",
                ))
                continue
            m = RE_STEP.match(line)
            if m:
                g = m.groups()
                out.steps.append(Step(
                    t=board_ts(g[0]),
                    err=(float(g[1]), float(g[2])),
                    feed=(float(g[3]), float(g[4])),
                    cmd=(float(g[5]), float(g[6])),
                ))
                continue
            m = RE_SPEED.match(line)
            if m:
                g = m.groups()
                out.speeds.append(Speed(t=board_ts(g[0]), cmd=(float(g[1]), float(g[2]))))
                continue
            m = RE_DONE.match(line)
            if m and out.done is None:
                out.done = board_ts(m.group(1))
                continue
            m = RE_HOLD_DONE.match(line)
            if m and out.hold_done is None:
                out.hold_done = board_ts(m.group(1))
                continue
            m = RE_HOLD.match(line)
            if m:
                out.retargets.append((board_ts(m.group(1)), float(m.group(2)), float(m.group(3))))
                continue
            m = RE_GSP.match(line)
            if m:
                g = m.groups()
                out.gsp.append((board_ts(g[0]), float(g[1]), float(g[2])))
                continue
            m = RE_SETPOS_START.match(line)
            if m and out.setpos_start is None:
                out.setpos_start = board_ts(m.group(1))
    return out


def load_telemetry(path: Path) -> List[Tuple[float, float, float]]:
    rows: List[Tuple[float, float, float]] = []
    with path.open("r") as fh:
        for line in fh:
            if not line.strip():
                continue
            r = json.loads(line)
            rows.append((float(r["t"]), float(r["yaw"]), float(r["pitch"])))
    rows.sort(key=lambda r: r[0])
    return rows


def clock_offset(board: BoardLog, tel: Sequence[Tuple[float, float, float]]) -> Optional[float]:
    """Синхронизация часов платы и хоста по совпадению [GSP] angle raw <-> JSONL."""
    if not board.gsp or not tel:
        return None
    rough = tel[0][0] - board.gsp[0][0]
    offsets: List[float] = []
    for bt, x, z in board.gsp:
        lo, hi = bt + rough - 3.0, bt + rough + 3.0
        cand = [(j, r) for j, r in enumerate(tel) if lo <= r[0] <= hi]
        if not cand:
            continue
        j, row = min(cand, key=lambda jr: abs(jr[1][1] - z) + abs(jr[1][2] - x))
        if abs(row[1] - z) + abs(row[2] - x) <= 0.05:
            offsets.append(row[0] - bt)
    if len(offsets) < 3:
        return None
    return statistics.median(offsets)


def robust_telemetry(rows: Sequence[Tuple[float, float, float]],
                     t0: float, t1: float,
                     offset: Optional[float]) -> Optional[Tel]:
    """Окно в epochs платы -> epochs хоста; отбраковка пакетных выбросов.

    Медианный фильтр (±3 отсчёта) отделяет медленное движение от одиночных
    «пиков» пакета. Масштаб шума — MAD остатков v[i]-median7(i), посчитанный
    только по НЕНУЛЕВЫМ остаткам: в телеметрии >50% квантованных остатков
    равны нулю, обычный MAD вырождается и даёт ложные отбросы при движении.
    """
    if offset is None:
        return None
    b0, b1 = t0 + offset, t1 + offset
    sel = [r for r in rows if b0 <= r[0] <= b1]
    if len(sel) < 10:
        return None
    ts = [r[0] for r in sel]
    filt: List[List[float]] = []
    rejected: List[int] = []
    mads: List[float] = []
    for ax in (1, 2):
        raw = [r[ax] for r in sel]
        smooth = [statistics.median(raw[max(0, i - 3): min(len(raw), i + 4)])
                  for i in range(len(raw))]
        resid = [abs(raw[i] - smooth[i]) for i in range(len(raw))]
        nonzero = [x for x in resid if x > 0.0]
        mad = statistics.median(nonzero) if nonzero else 0.0
        thr = max(MAD_K * 1.4826 * mad, 0.02)
        bad = [x > thr for x in resid]
        good = [i for i, b in enumerate(bad) if not b]
        clean = list(raw)
        for i, b in enumerate(bad):
            if not b:
                continue
            prev = max((j for j in good if j < i), default=None)
            nxt = min((j for j in good if j > i), default=None)
            if prev is None and nxt is None:
                clean[i] = smooth[i]
            elif prev is None:
                clean[i] = clean[nxt]
            elif nxt is None:
                clean[i] = clean[prev]
            else:
                f = (ts[i] - ts[prev]) / (ts[nxt] - ts[prev])
                clean[i] = clean[prev] + f * (clean[nxt] - clean[prev])
        filt.append(clean)
        rejected.append(sum(bad))
        mads.append(mad)
    out = [(ts[i], filt[0][i], filt[1][i]) for i in range(len(ts))]
    return Tel(rows=out, rejected=(rejected[0], rejected[1]), mad=(mads[0], mads[1]))


def series(times: Sequence[float], values: Sequence[float], t0: float
           ) -> Tuple[List[float], List[float]]:
    keep = [(t, v) for t, v in zip(times, values) if math.isfinite(v)]
    return [t - t0 for t, _ in keep], [v for _, v in keep]


def crossings(times: Sequence[float], values: Sequence[float], deadband: float) -> List[float]:
    """Моменты знаковых смен с гистерезисом (мёртвой зоной)."""
    last = 0
    out: List[float] = []
    for t, v in zip(times, values):
        s = 1 if v > deadband else (-1 if v < -deadband else 0)
        if s and s != last:
            out.append(t)
            last = s
    return out


def describe(times: Sequence[float], values: Sequence[float], t0: float, unit: str) -> Dict:
    tt, vv = series(times, values, t0)
    if not vv:
        return {"n": 0}
    p2p = max(vv) - min(vv)
    db = max(SIGN_ABS_CMD if unit == "cmd" else SIGN_ABS_DEG, SIGN_REL * p2p)
    cr = crossings(tt, vv, 0.0)
    cs = crossings(tt, vv, db)
    n = len(tt)
    mx = sum(tt) / n
    my = sum(vv) / n
    den = sum((x - mx) ** 2 for x in tt)
    slope = sum((x - mx) * (y - my) for x, y in zip(tt, vv)) / den if den > 0 else 0.0
    period = (2.0 * (cs[-1] - cs[0]) / (len(cs) - 1)) if len(cs) >= 2 else None
    return {
        "n": n, "min": min(vv), "max": max(vv), "p2p": p2p,
        "final": vv[-1], "trend": slope, "deadband": db,
        "cross_raw": len(cr), "cross_sig": len(cs), "cross_times": cs,
        "last_cross": cs[-1] if cs else None,
        "period": period,
    }


def settle_time(times: Sequence[float], values: Sequence[float], t0: float,
                band: float, need_s: float = MIN_WINDOW_S) -> Optional[float]:
    """Первый момент, после которого сигнал ≥need_s секунд остаётся в полосе ±band."""
    pairs = [(t - t0, v) for t, v in zip(times, values)]
    if not pairs or pairs[-1][0] - pairs[0][0] < need_s:
        return None
    for start, _ in pairs:
        rest = [(t, v) for t, v in pairs if t >= start]
        if rest[-1][0] - rest[0][0] < need_s:
            break
        if all(abs(v) <= band for _, v in rest):
            return start
    return None


@dataclass
class AxisResult:
    err: Dict
    cmd: Dict
    tel: Optional[Dict]
    verdict: str
    note: str = ""
    settle_err: Optional[float] = None   # время входа в ±0.1° на ≥2 c
    settle_cmd: Optional[float] = None   # время входа в ±0.25 °/с на ≥2 c


def verdict_for(err: Dict, cmd: Dict, tel: Optional[Dict], duration: float,
                tail_err: Dict, tail_cmd: Dict, tail_tel: Optional[Dict],
                settle_err: Optional[float]) -> Tuple[str, str]:
    """Вердикт по углу (телеметрия при наличии), подкреплённый ошибкой/командой."""
    if not err.get("n") or duration < MIN_WINDOW_S:
        return "НЕТ ДАННЫХ", "короткое/отсутствующее окно после done"
    angle = tel if tel and tel.get("n") else err
    tail_angle = tail_tel if tail_tel and tail_tel.get("n") else tail_err
    sustained = (angle["cross_sig"] >= 3 and tail_angle["cross_sig"] >= 2
                 and tail_angle["p2p"] >= 0.25 * max(angle["p2p"], 1e-9)
                 and settle_err is None)   # автоколебание ≠ затухание к концу окна
    if sustained:
        return "АВТОКОЛЕБАНИЕ", ("незатухающие смены; T~%.2f c" % (angle["period"] or 0.0))
    if angle["cross_sig"] >= 2 and tail_angle["p2p"] < 0.25 * max(angle["p2p"], 1e-9):
        return "ПОКОЙ", ("%d знаковых смен, затухло к %.1f c, остаток %+.3f°"
                         % (angle["cross_sig"], settle_err or duration, angle["final"]))
    # тренд оцениваем по ОШИБКЕ, а не по абсолютному углу: угол закономерно
    # меняется при подходе к цели, это не дрейф установившегося контура.
    drift = abs(err["trend"]) * duration > 0.35 * max(err["p2p"], 1e-9)
    if drift:
        return "ДРЕЙФ", "тренд ошибки %+.4f °/с, остаток %+.3f°" % (err["trend"], err["final"])
    return "ПОКОЙ", "остаток %+.3f°, cmd %+.3f °/с" % (err["final"], cmd.get("final", 0.0))


def analyse_axis(board: BoardLog, tel: Optional[Tel], axis: str,
                 t0: float, t1: float) -> AxisResult:
    i = FIELD_IDX[axis]
    vt = [r.t for r in board.virtual if t0 <= r.t <= t1]
    ve = [r.err[i] for r in board.virtual if t0 <= r.t <= t1]
    ct = [s.t for s in board.steps if t0 <= s.t <= t1]
    cc = [s.cmd[i] for s in board.steps if t0 <= s.t <= t1]
    err = describe(vt, ve, t0, "deg")
    cmd = describe(ct, cc, t0, "cmd") if cc else {"n": 0}
    # stepWithError.errDeg = -errDeg из virtual; обе компоненты инвертированы.
    tel_d = None
    if tel and tel.rows:
        sel = [r for r in tel.rows if t0 <= r[0] <= t1]
        tel_d = describe([r[0] for r in sel],
                         [r[1] if axis == "yaw" else r[2] for r in sel], t0, "deg")
    tt0 = max(t0, t1 - TAIL_S)
    tail_err = describe([r.t for r in board.virtual if tt0 <= r.t <= t1],
                        [r.err[i] for r in board.virtual if tt0 <= r.t <= t1], tt0, "deg")
    tail_cmd = describe([s.t for s in board.steps if tt0 <= s.t <= t1],
                        [s.cmd[i] for s in board.steps if tt0 <= s.t <= t1], tt0, "cmd")
    tail_tel = None
    if tel and tel.rows:
        sel = [r for r in tel.rows if tt0 <= r[0] <= t1]
        tail_tel = describe([r[0] for r in sel],
                            [r[1] if axis == "yaw" else r[2] for r in sel], tt0, "deg")
    settle_err = settle_time(vt, ve, t0, 0.1) if ve else None
    settle_cmd = settle_time(ct, cc, t0, 0.25) if cc else None
    verdict, note = verdict_for(err, cmd, tel_d, t1 - t0, tail_err, tail_cmd,
                                tail_tel, settle_err)
    return AxisResult(err=err, cmd=cmd, tel=tel_d, verdict=verdict, note=note,
                      settle_err=settle_err, settle_cmd=settle_cmd)


def cell(d: Dict, key: str, fmt: str = "%.3f") -> str:
    if not d or d.get("n", 0) == 0 or key not in d or d[key] is None:
        return "—"
    return fmt % d[key]


def table(rows: List[List[str]], headers: List[str]) -> List[str]:
    widths = [max(len(str(h)), *(len(str(r[i])) for r in rows)) for i, h in enumerate(headers)]
    line = " | ".join(h.ljust(widths[i]) for i, h in enumerate(headers))
    sep = "-+-".join("-" * w for w in widths)
    out = [line, sep]
    out += [" | ".join(str(c).ljust(widths[i]) for i, c in enumerate(r)) for r in rows]
    return out


def analyse_log(board: BoardLog, tel_raw: Optional[List[Tuple[float, float, float]]]
                ) -> Tuple[List[str], Dict]:
    out: List[str] = []
    offset = clock_offset(board, tel_raw) if tel_raw else None
    t0 = board.done if board.done is not None else (
        next((r.t for r in board.virtual if r.hold), None))
    lines: List[str] = []
    if t0 is None:
        out.append("%s: НЕТ ни done(), ни hold=true — анализ окна невозможен" % board.name)
        return out, {}
    hold_end = max((r.t for r in board.virtual if r.hold), default=t0)
    last_data = max([hold_end] + [s.t for s in board.steps] + [t0])
    retargets = [r for r in board.retargets if r[0] > t0 + 1e-6]
    clean_end = min([r[0] for r in retargets] + [last_data])
    if clean_end - t0 < MIN_WINDOW_S:
        clean_end = min(t0 + MIN_WINDOW_S, last_data)
    full_end = last_data
    mode = "done()" if board.done is not None else "первый hold=true"
    out.append("== %s: t0=%s (%s), окно ЧИСТОЕ %.2f c [%s..%s], полное %.2f c"
               % (board.name, fmt_clock(t0), mode, clean_end - t0, fmt_clock(t0),
                  fmt_clock(clean_end), full_end - t0))
    if board.hold_done is not None:
        out.append("   [HOLDPOS] SETPOS completed: %s" % fmt_clock(board.hold_done))
    for rt in retargets:
        out.append("   ВНЕШНЯЯ ПЕРЕУСТАНОВКА ЦЕЛИ: %s yaw=%.5f pitch=%.5f"
                   % (fmt_clock(rt[0]), rt[1], rt[2]))
    if offset is not None:
        out.append("   синхронизация часов: K = %.4f c; телеметрия %d отсчётов"
                   % (offset, len(tel_raw or [])))
    else:
        out.append("   телеметрия отсутствует или не синхронизируется")
    # перекрёстная проверка cmdToGsp vs host.setControlSpeed
    mismatch = 0.0
    for s, p in zip(board.steps, board.speeds):
        if abs(s.t - p.t) <= 0.02:
            mismatch = max(mismatch, abs(s.cmd[0] - p.cmd[0]), abs(s.cmd[1] - p.cmd[1]))
    out.append("   cmdToGsp vs onTrackerSpeed: max|Δ|=%.6f °/с, step=%d, speed=%d"
               % (mismatch, len(board.steps), len(board.speeds)))
    tel_f = robust_telemetry(tel_raw, t0, full_end, offset) if tel_raw else None
    tel_c = robust_telemetry(tel_raw, t0, clean_end, offset) if tel_raw else None
    # все ряды телеметрии переводим в epochs ПЛАТЫ, чтобы фильтровать их вместе с логом
    to_board = lambda t: (Tel(rows=[(r[0] - offset, r[1], r[2]) for r in t.rows],
                              rejected=t.rejected, mad=t.mad)
                          if t else None)
    tel_full, tel_clean = to_board(tel_f), to_board(tel_c)
    if tel_f:
        out.append("   MAD-отбраковка (полное окно): yaw %d, pitch %d; MAD(ненулевых)=%.5f/%.5f°"
                   % (tel_f.rejected[0], tel_f.rejected[1], tel_f.mad[0], tel_f.mad[1]))
    main_rows: List[List[str]] = []
    clean_rows: List[List[str]] = []
    tail_rows: List[List[str]] = []
    results: Dict[str, AxisResult] = {}
    detail: List[str] = []
    for axis in AXES:
        label = AXIS_LABEL[axis]
        r = analyse_axis(board, tel_full, axis, t0, full_end)     # основной вердикт
        results[axis] = r
        detail.append("   %-30s смены err=%d (sig %d), последняя на +%s c, "
                      "p2p err=%.3f°, вход в ±0.1°=%s c, final=%+.3f°"
                      % (label, r.err["cross_raw"], r.err["cross_sig"],
                         cell(r.err, "last_cross", "%.2f"), r.err["p2p"],
                         ("%.1f" % r.settle_err) if r.settle_err is not None else "—",
                         r.err["final"]))
        c = analyse_axis(board, tel_clean, axis, t0, clean_end)
        tail_start = max(t0, full_end - TAIL_S)
        tail = analyse_axis(board, tel_full, axis, tail_start, full_end)
        main_rows.append([
            board.name, label,
            "%d/%d" % (r.err["cross_raw"], r.err["cross_sig"]),
            cell(r.err, "p2p"),
            "%d" % r.cmd.get("cross_sig", 0) if r.cmd.get("n") else "—",
            cell(r.cmd, "p2p"),
            cell(r.tel, "p2p"),
            cell(r.err, "final"),
            r.verdict + " (" + r.note + ")",
        ])
        clean_rows.append([
            board.name, label,
            "%d/%d" % (c.err["cross_raw"], c.err["cross_sig"]),
            cell(c.err, "p2p"),
            "%d" % c.cmd.get("cross_sig", 0) if c.cmd.get("n") else "—",
            cell(c.cmd, "p2p"),
            cell(c.tel, "p2p"),
            cell(c.err, "final"),
            "T~%s c" % cell(c.err, "period", "%.2f"),
        ])
        tail_rows.append([
            board.name, label,
            "%d" % tail.err.get("cross_sig", 0) if tail.err.get("n") else "—",
            cell(tail.err, "p2p"),
            "%d" % tail.cmd.get("cross_sig", 0) if tail.cmd.get("n") else "—",
            cell(tail.cmd, "p2p"),
            cell(tail.tel, "p2p"),
            cell(tail.err, "final"),
            ("уход из ±0.1°: %.1f c" % r.settle_err) if r.settle_err is not None
            else "не входил в ±0.1°",
        ])
    out += [""] + detail
    out += ["", "  [A] ОСНОВНОЕ: ВСЁ окно после done()/hold=true (включая внешние переустановки):"]
    out += table(main_rows, ["лог", "ось", "смены err raw/sig", "p2p err °",
                             "смены cmd", "p2p cmd °/с", "p2p угла °",
                             "final err °", "вердикт"])
    out += ["", "  [B] ЧИСТОЕ окно до внешней переустановки цели:"]
    out += table(clean_rows, ["лог", "ось", "смены err raw/sig", "p2p err °",
                              "смены cmd", "p2p cmd °/с", "p2p угла °",
                              "final err °", "период"])
    out += ["", "  [C] ХВОСТ %g c полного окна (устойчивость vs затухание):" % TAIL_S]
    out += table(tail_rows, ["лог", "ось", "смены err", "p2p err °", "смены cmd",
                             "p2p cmd °/с", "p2p угла °", "final err °", "стабилизация"])
    return out, {"t0": t0, "clean_end": clean_end, "full_end": full_end,
                 "offset": offset, "results": results, "retargets": retargets}


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--logs-dir", default="/tmp/opencode/board_logs")
    args = ap.parse_args()
    root = Path(args.logs_dir)
    out: List[str] = []
    out.append("А НА Л И З  А В Т О К О Л Е Б А Н И Й  — сырые логи large_move1..5")
    out.append("mapping: errDeg/cmdToGsp = (yaw, pitch_internal); vertical = 2-я ось = -telemetry.pitch")
    out.append("пороги: знак = max(0.01° / 0.02 °/с, 5%% p2p); MAD-фильтр телеметрии k=%.1f; окно ≥ %.1f c"
               % (MAD_K, MIN_WINDOW_S))
    summary: List[List[str]] = []
    for i in range(1, 6):
        bp = root / ("large_move%d_board.log" % i)
        tp = root / ("large_move%d_telemetry.jsonl" % i)
        if not bp.exists():
            out.append("== large_move%d: файл лога отсутствует" % i)
            continue
        board = parse_board(bp)
        tel = load_telemetry(tp) if tp.exists() else None
        text, info = analyse_log(board, tel)
        out.append("")
        out += text
        if info:
            p = info["results"]["pitch"]
            y = info["results"]["yaw"]
            pe, pc, pt = p.err, p.cmd, p.tel
            ye, yc, yt = y.err, y.cmd, y.tel
            summary.append([
                "large_move%d" % i,
                "%d / %d" % (pe["cross_sig"], pc.get("cross_sig", 0)),
                cell(pe, "p2p"), cell(pc, "p2p"),
                cell(pt, "p2p"), cell(pe, "final"),
                p.verdict,
                "%d / %d" % (ye["cross_sig"], yc.get("cross_sig", 0)),
                cell(ye, "p2p"), y.verdict,
            ])
    out.append("")
    out.append("СВОДКА (полное окно после done/hold; ВЕРТИКАЛЬ = внутренний pitch = 2-я ось; затем горизонталь):")
    out += table(summary, ["лог", "vertical смены err/cmd", "vert p2p err °",
                           "vert p2p cmd °/с", "vert p2p угла °", "vert final err °",
                           "VERT ВЕРДИКТ", "yaw смены err/cmd", "yaw p2p err °",
                           "yaw ВЕРДИКТ"])
    print("\n".join(out))


if __name__ == "__main__":
    main()
