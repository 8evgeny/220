#!/usr/bin/env python3
"""Deterministic HOST-ONLY preflight for identify.py.

!!! SYNTHETIC INPUT ONLY — НЕ ДАННЫЕ ПЛАТЫ / NOT BOARD DATA !!!

This test NEVER opens a socket, NEVER talks to the board and NEVER reads a
captured board log.  It builds a text log in the grammar that identify.py
expects, using constants chosen in advance and deliberately DIFFERENT from the
fitted guesses in gsp_plant_sim.h.  It then runs the real identify.py pipeline
on that synthetic log and reports, per constant, whether the parser recovered
the known value.

Every printed result carries the explicit label "СИНТЕТИКА, НЕ ДАННЫЕ ПЛАТЫ".
Fields that identify.py does not parse are reported as SKIP with the exact
reason; they are NEVER counted as a pass.  A missing/bad parse is a FAIL.
"""

from __future__ import annotations

import contextlib
import datetime
import importlib.util
import io
import json
import math
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
IDENTIFY_PY = HERE / "identify.py"
TAG = "СИНТЕТИКА, НЕ ДАННЫЕ ПЛАТЫ"

# Known synthetic constants.  All of them intentionally differ from the fitted
# header values (delay 5 ticks, tau 0.06 s, wn 25 rad/s, zeta 0.30,
# bias +0.627131/-0.307684 deg/s, quant 0.0013 deg).
KNOWN = {
    "dtS": 0.020,
    "delayTicks": 3,            # header: 5
    "delayMs": 60.0,            # header: 100 ms
    "rateTauS": 0.035,          # header: 0.06 s
    "resonanceWn": 2.0 * math.pi * 6.25,  # header: 25 rad/s (~4 Hz)
    "resHz": 6.25,
    "zeta": 0.12,               # header: 0.30 (method bias ~+0.025 allowed)
    "biasYawDegS": 0.42,        # header: +0.627131
    "biasPitchDegS": -0.24,     # header: -0.307684
    "angleQuantDeg": 0.0007,    # header: 0.0013
    "dir": 1.0,
    "statusPollMs": 20.0,
    "statusReplyMs": 12.0,
    "statusReplyP95Ms": 12.0,
}
TOL = {
    "dtS": 1e-6,
    "delayTicks": 0,
    "delayMs": 1e-6,
    "rateTauS": 0.012,
    "resonanceWn": 6.0,
    "zeta": 0.06,       # log-decrement + discrete zero crossings have a method bias
    "biasYawDegS": 1e-4,
    "biasPitchDegS": 1e-4,
    "angleQuantDeg": 5e-5,
    "dir": 0.0,
    "statusPollMs": 1.0,
    "statusReplyMs": 4.0,
    "statusReplyP95Ms": 6.0,
}

CYCLES = 10
S_CYCLES = 2   # first two edges: clean first-order steps (tau estimator)
HOLD_SAMPLES = 32
STEP_SAMPLES = 44
CMD_AMPL = 12.0
RESONANCE_AMPL = 0.80
RESONANCE_START_S = 0.10   # resonance ring starts 5 samples after the edge
PITCH_SPEED_SCALE = 0.25   # keeps pitch moving during steps so Hold windows split
BASE = datetime.datetime(2026, 11, 26, 12, 0, 0)


def load_identify():
    spec = importlib.util.spec_from_file_location("identify_under_test", IDENTIFY_PY)
    if spec is None or spec.loader is None:
        raise SystemExit("cannot import " + str(IDENTIFY_PY))
    mod = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = mod  # dataclasses resolve types via sys.modules
    spec.loader.exec_module(mod)
    return mod


def wall(offset_ms: int) -> str:
    t = BASE + datetime.timedelta(milliseconds=offset_ms)
    return t.strftime("%Y-%m-%d %H:%M:%S.") + "%03d" % (offset_ms % 1000)


def qround(v: float, q: float) -> float:
    return q * math.floor(v / q + 0.5)


def build_log(path: Path, uart_style: str = "parser") -> None:
    """Write a deterministic synthetic log in identify.py's expected grammar.

    uart_style="parser"     -> "[PATH] UART TX func=0x5(STATUS) ..." (what
                               identify.py's RE_UART_TX_STATUS expects)
    uart_style="production" -> "[PATH] UART TX source=FAST func=0x5(STATUS) ..."
                               (what the current binary writes at commit 982dc30)
    """
    q = KNOWN["angleQuantDeg"]
    dt_ms = int(KNOWN["dtS"] * 1000)
    tau = KNOWN["rateTauS"]
    wn = KNOWN["resonanceWn"]
    zeta = KNOWN["zeta"]
    wd = wn * math.sqrt(max(0.0, 1.0 - zeta * zeta))
    onset_ms = (KNOWN["delayTicks"] - 1) * dt_ms
    # Pitch stays constant: it only supplies Hold windows for the bias estimate.
    pitch_angle = qround(1.2345, q)
    yaw_angle = 0.0
    lines: list[str] = []
    t = 0
    sample_index = 0

    # Quantization primer: exactly one quantum every other tick.  This gives
    # dozens of identical |delta angle| = 700 udeg bins for estimate_quant().
    for _ in range(60):
        new_yaw = qround(yaw_angle + q, q) if sample_index % 2 == 0 else yaw_angle
        changed = new_yaw != yaw_angle
        yaw_angle = new_yaw
        emit_sample(lines, t, sample_index, yaw_angle, pitch_angle,
                    KNOWN["biasYawDegS"], KNOWN["biasPitchDegS"],
                    0.0, 0.0, uart_style, changed)
        t += dt_ms
        sample_index += 1

    for cycle in range(CYCLES):
        sign = 1.0   # all steps positive: dir estimator expects one consistent sign

        for _ in range(HOLD_SAMPLES):
            cmd_y = KNOWN["biasYawDegS"]
            cmd_p = KNOWN["biasPitchDegS"]
            speed_y = 0.0
            emit_sample(lines, t, sample_index, yaw_angle, pitch_angle,
                        cmd_y, cmd_p, speed_y, 0.0, uart_style, False)
            t += dt_ms
            sample_index += 1

        # Six one-quantum micro-steps break identify.py's Hold-window grouping
        # before the wire command jumps (delta 0.0007 deg < 0.02 deg, but
        # rate 0.035 deg/s >> hold-rate 0.01), so Hold windows stay clean and
        # the micro-steps do not pollute the resonance residual.
        for _ in range(6):
            yaw_angle = qround(yaw_angle + q, q)
            pitch_angle = qround(pitch_angle + q, q)
            emit_sample(lines, t, sample_index, yaw_angle, pitch_angle,
                        KNOWN["biasYawDegS"], KNOWN["biasPitchDegS"],
                        0.0, 0.0, uart_style, False)
            t += dt_ms
            sample_index += 1

        step_t0 = t
        for k in range(STEP_SAMPLES):
            # Return the wire command to the bias before the rate has fully
            # decayed: Hold-window means then carry the true drift bias, not
            # a mix with the 12 deg/s step command.
            cmd_y = (KNOWN["biasYawDegS"] if k >= STEP_SAMPLES - 6
                     else sign * CMD_AMPL)
            cmd_p = KNOWN["biasPitchDegS"]
            edge_ms = onset_ms if cycle < S_CYCLES else onset_ms + dt_ms
            age = (t - step_t0 - edge_ms) / 1000.0
            if age < 0.0:
                speed_y = 0.0
            elif cycle < S_CYCLES:
                # Clean first-order edge: delay/tau/dir estimator input.
                speed_y = sign * CMD_AMPL * (1.0 - math.exp(-age / tau))
            else:
                # Resonance edge: rate settles immediately, then rings.
                # tau estimator skips it (v_inf-v0 < 2 deg/s); the resonance
                # estimator sees >=3 clean zero crossings in its 24-sample
                # post-step window.
                if age < RESONANCE_START_S:
                    speed_y = sign * CMD_AMPL
                else:
                    ring_t = age - RESONANCE_START_S
                    speed_y = (sign * CMD_AMPL + sign * RESONANCE_AMPL
                               * math.exp(-zeta * wn * ring_t)
                               * math.sin(wd * ring_t))
            new_yaw = qround(yaw_angle + speed_y * KNOWN["dtS"], q)
            speed_p = speed_y * PITCH_SPEED_SCALE
            new_pitch = qround(pitch_angle + speed_p * KNOWN["dtS"], q)
            changed = new_yaw != yaw_angle
            yaw_angle, pitch_angle = new_yaw, new_pitch
            emit_sample(lines, t, sample_index, yaw_angle, pitch_angle,
                        cmd_y, cmd_p, speed_y, speed_p, uart_style, changed)
            t += dt_ms
            sample_index += 1

    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def emit_sample(lines, t, i, yaw, pitch, cmd_y, cmd_p, v_y, v_p, uart_style,
                changed=False):
    # Angle line MUST come first: identify.merge_samples() treats a log whose
    # first sample carries a wire command as an already-aligned [PLANT] trace
    # and discards all command-only samples.
    lines.append("%s [PATH] target=0.000000/0.000000 actual=%s/%s "
                 "err=0.000000/0.000000 axis=DIAG gspSpeed(X/Z)=%s/%s" %
                 (wall(t), fmt(yaw), fmt(pitch), fmt(v_p), fmt(v_y)))
    lines.append("%s [PATH] onTrackerSpeed -> host.setControlSpeed yaw=%s pitch=%s" %
                 (wall(t), fmt(cmd_y), fmt(cmd_p)))
    lines.append("%s [PATH] onTrackerSpeed bias=ON corr=%s/%s" %
                 (wall(t), fmt(cmd_y), fmt(cmd_p)))
    if changed and t - 12 >= 0:
        # STATUS request 12 ms before the next angle update: reply = 12 ms.
        if uart_style == "production":
            lines.append("%s [PATH] UART TX source=FAST func=0x5(STATUS) "
                         "57 bytes: aa 00 00 00 00 05 01 39 00 00" % wall(t - 12))
        else:
            lines.append("%s [PATH] UART TX func=0x5(STATUS) "
                         "57 bytes: aa 00 00 00 00 05 01 39 00 00" % wall(t - 12))
    if i % 50 == 0:
        lines.append("%s [METRIC] axis=YAW n=1 settle=0ms cross=0/0 "
                     "IAE=0.000/0.000 over=0.00 TV=0.00 peak=0.00 cmdFlip=0" % wall(t))
        lines.append("%s [AUTOTUNE] step %d DIAG target 0/0 Kp 1 Kd 0" % (wall(t), i // 50))


def fmt(v: float) -> str:
    return "%.6f" % v


def run_identify(identify, log: Path, out: Path) -> dict:
    # identify.main() prints its own report; keep our output clean and labelled.
    with contextlib.redirect_stdout(io.StringIO()):
        identify.main(["--log", str(log), "--out", str(out)])
    return json.loads(out.read_text(encoding="utf-8"))


def result(status: str, name: str, detail: str) -> bool:
    print("[%s] %-18s %s | %s" % (status, name, TAG, detail))
    return status == "FAIL"


def check(model: dict, name: str, expected: float, tol: float,
          unit: str = "") -> bool:
    field = model.get(name)
    valid = model.get("validity", {}).get(name, {}).get("valid", False)
    reason = model.get("validity", {}).get(name, {}).get("reason", "")
    if field is None:
        return result("FAIL", name, "поле отсутствует в model.json; " + reason)
    value = field.get("value")
    if value is None or not valid:
        return result("FAIL", name, "значение=null или valid=false; " + reason)
    if not isinstance(value, (int, float)):
        return result("FAIL", name, "нечисловое значение %r" % value)
    delta = abs(float(value) - expected)
    ok = delta <= tol
    detail = ("получено=%s %s, ожидалось(синтетика)=%s %s, |Δ|=%.6g, допуск=%.6g"
              % (value, unit, expected, unit, delta, tol))
    return result("PASS" if ok else "FAIL", name, detail)


def skip(name: str, reason: str) -> bool:
    return result("SKIP", name, reason)


def main() -> int:
    identify = load_identify()
    fails = 0
    with tempfile.TemporaryDirectory(prefix="gsp_preflight_") as tmp:
        tmp = Path(tmp)
        log = tmp / "synthetic_parser_format.log"
        build_log(log, "parser")
        model = run_identify(identify, log, tmp / "model.json")

        print("=== HOST PREFLIGHT (SYNTHETIC LOG, NO BOARD) ===")
        print("=== " + TAG + " ===")
        print("meta: historical=%s primaryTrace=%s" %
              (model["_meta"]["historical"], model["_meta"]["primaryTrace"]))
        print("NOTE: identify.py пишет source='board measurement ...' даже для "
              "синтетики; метка выше — единственный достоверный источник "
              "происхождения этих чисел.")

        dt = model.get("dtS", {}).get("value")
        ticks = model.get("delayTicks", {}).get("value")
        if isinstance(dt, (int, float)) and dt and isinstance(ticks, (int, float)):
            delay_ms = dt * 1000.0 * ticks
        else:
            delay_ms = None
        checks = [
            ("dtS", KNOWN["dtS"], TOL["dtS"], "s", model, None),
            ("delayTicks", KNOWN["delayTicks"], TOL["delayTicks"], "ticks", model, None),
            ("rateTauS", KNOWN["rateTauS"], TOL["rateTauS"], "s", model, None),
            ("resonanceWn", KNOWN["resonanceWn"], TOL["resonanceWn"], "rad/s", model, None),
            ("resonanceZeta", KNOWN["zeta"], TOL["zeta"], "", model, None),
            ("biasYawDegS", KNOWN["biasYawDegS"], TOL["biasYawDegS"], "deg/s", model, None),
            ("biasPitchDegS", KNOWN["biasPitchDegS"], TOL["biasPitchDegS"], "deg/s", model, None),
            ("angleQuantDeg", KNOWN["angleQuantDeg"], TOL["angleQuantDeg"], "deg", model, None),
            ("dir", KNOWN["dir"], TOL["dir"], "", model, None),
            ("statusPollMs", KNOWN["statusPollMs"], TOL["statusPollMs"], "ms", model, None),
            ("statusReplyMs", KNOWN["statusReplyMs"], TOL["statusReplyMs"], "ms", model, None),
            ("statusReplyP95Ms", KNOWN["statusReplyP95Ms"], TOL["statusReplyP95Ms"], "ms", model, None),
        ]
        for name, expected, tol, unit, m, _ in checks:
            fails += check(m, name, expected, tol, unit)

        if delay_ms is None:
            skip("delayMs", "не может быть вычислено: dtS/delayTicks null "
                 "(не выдаём синтетическое значение за измеренное)")
        else:
            fails += check({"delayMs": {"value": delay_ms},
                            "validity": {"delayMs": {"valid": True, "reason": "derived from dtS*delayTicks"}}},
                           "delayMs", KNOWN["delayMs"], TOL["delayMs"], "ms")
        wn = model.get("resonanceWn", {}).get("value")
        if isinstance(wn, (int, float)) and wn > 0:
            res_hz = wn / (2.0 * math.pi)
            fails += check({"resHz": {"value": res_hz},
                            "validity": {"resHz": {"valid": True, "reason": "derived from resonanceWn/2pi"}}},
                           "resHz", KNOWN["resHz"], 0.2, "Hz")
        else:
            skip("resHz", "не может быть вычислено: resonanceWn null")
        tau = model.get("rateTauS", {}).get("value")
        if isinstance(tau, (int, float)):
            fails += check({"tauMs": {"value": tau * 1000.0},
                            "validity": {"tauMs": {"valid": True, "reason": "derived from rateTauS*1000"}}},
                           "tauMs", KNOWN["rateTauS"] * 1000.0, 12.0, "ms")
        else:
            skip("tauMs", "не может быть вычислено: rateTauS null")

        # Honest gaps: these constants have no parser field at all.
        skip("cmdLim", "identify.py:834-841 задаёт cmdLimitDegS=null всегда "
             "(нет безопасного возбуждения насыщения); поле НЕ парсится")
        skip("slewDegS", "в model.json/net field нет поля slewDegS; "
             "identify.py не различает рамп привода и предел скорости")
        skip("accelDegS2", "в model.json нет поля accelDegS2; "
             "реальное ускорение привода НЕ измеряется этим парсером")
        skip("vmaxDegS", "в model.json нет поля vmaxDegS; "
             "парсер не восстанавливает предел скорости привода")
        skip("crossCoupling", "identify.py:834-841 задаёт null (нужны "
             "одноосные эксперименты)")

        # Format compatibility check (round 2): identify.py now accepts both
        # the old short UART TX form and the current "source=..." form.
        prod_log = tmp / "synthetic_production_uart_format.log"
        build_log(prod_log, "production")
        prod_model = run_identify(identify, prod_log, tmp / "model_prod.json")
        missing = []
        for n, expected, tol in (("statusPollMs", KNOWN["statusPollMs"], 1.0),
                                 ("statusReplyMs", KNOWN["statusReplyMs"], 4.0),
                                 ("statusReplyP95Ms", KNOWN["statusReplyP95Ms"], 6.0)):
            f = prod_model.get(n, {})
            v = prod_model.get("validity", {}).get(n, {}).get("valid", False)
            val = f.get("value")
            if not v or val is None or abs(float(val) - expected) > tol:
                missing.append("%s=%r valid=%s" % (n, val, v))
        if missing:
            fails += result("FAIL", "format-compat(UART TX)",
                            "текущий формат '[PATH] UART TX source=... func=0x5(STATUS)' "
                            "должен парситься, но: %s" % missing)
        else:
            result("PASS", "format-compat(UART TX)",
                   "identify.py принимает и старый '[PATH] UART TX func=0x5(STATUS)', "
                   "и текущий '[PATH] UART TX source=... func=0x5(STATUS)' — "
                   "status* восстановлены (показано на СИНТЕТИКЕ)")

    print("=== ИТОГ: FAIL=%d (SKIP — честно непарсируемые поля, не PASS) ===" % fails)
    print("=== " + TAG + " ===")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
