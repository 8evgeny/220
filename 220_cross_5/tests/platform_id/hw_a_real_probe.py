#!/usr/bin/env python3
"""Honest hardware probe for a_real (angular acceleration) on the gyro platform.

NEW FILE ONLY.  It never edits production sources, tests, QML, thresholds or the
binary on the board, and it never starts/stops/kills any process.  It only opens
the UART, reads STATUS (0x05) replies and -- only with the explicit
``--allow-write`` flag -- sends two small write commands:

    CONTROL_SPEED (0x03): yaw = small step (<= 5 deg/s), pitch = 0
    CONTROL_SPEED (0x03): yaw = 0, pitch = 0          [always, in finally]
    MODE          (0x01): 0xC1 Stabilization          [always, in finally]

Writes are intermittently dropped by this board, so each restore write is
retried until STATUS confirms mode=0xC1 AND |mems.speedYaw/Pitch| < 0.5 deg/s.

STATUS is read with a byte-exact read (first byte 0xAA, then the header, then
byteCount+CRC) instead of ``read(256)``, so the receive timestamp is the moment
the last byte of the reply actually arrived (~6.5 ms after TX on this board).
A kernel TIOCGSTAMP is attempted when available; when it is not, the report
says so and only host monotonic/wall timestamps are claimed.

Every frame (TX and RX) is logged as raw hex.  a_real is computed only from the
recorded samples, by two independent methods:

    (1) slope of STATUS angular velocity during the ramp (primary);
    (2) slope of central-difference velocity from STATUS motor angle (cross-check).

``MotorStatus.speed`` is all-zero on this board, so ``auto`` selects
``mems.speedYaw/speedPitch`` as the velocity source; this is stated explicitly
in the output and is NOT presented as motor encoder speed.

No result is labelled MEASURED unless a step response was actually detected in
the data.  Certification is a separate, explicitly evaluated decision: n>=30
on the ramp, 95 % CI <= 30 % of the estimate, repeat spread <= 30 %, and the
two methods agreeing within 30 %.  These are probe-local analysis criteria
taken from A_REAL_ANALYSIS.md; they do not modify any production threshold.
If any criterion fails the verdict is "NOT CERTIFIED / R22 REMAINS OPEN".
"""

import argparse
import datetime
import fcntl
import json
import math
import statistics
import struct
import sys
import time

BAUDRATE = 115200
DELIMITER = 0xAA
CMD_READ_REQUEST = 0x01
CMD_WRITE_REQUEST = 0x00
REQ_WITH_RESPONSE = 0x80
REQ_WITHOUT_RESPONSE = 0x00
FUNC_HOST = 0x00
DEV_PLATFORM = 0x01

CMD_MODE = 0x01
CMD_CONTROL_SPEED = 0x03
CMD_STATUS = 0x05
MODE_STABILIZATION = 0xC1

HEADER_SIZE = 8
STATUS_PAYLOAD_LEN = 47

# t critical, 95 % two-sided, df = n-2 (small table, 1.96 for df>30)
T_CRIT = {
    1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571,
    6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262, 10: 2.228,
    11: 2.201, 12: 2.179, 13: 2.160, 14: 2.145, 15: 2.131,
    16: 2.120, 17: 2.110, 18: 2.101, 19: 2.093, 20: 2.086,
    25: 2.060, 30: 2.042,
}


def t_crit(df):
    if df < 1:
        return float("inf")
    if df in T_CRIT:
        return T_CRIT[df]
    keys = sorted(T_CRIT)
    for lo, hi in zip(keys, keys[1:]):
        if lo < df < hi:
            return T_CRIT[lo] + (T_CRIT[hi] - T_CRIT[lo]) * (df - lo) / (hi - lo)
    return 1.96


def crc8(data):
    """poly 0x31, init 0xFF, xor 0x00, non-reflected (Goen220Crc.cpp)."""
    crc = 0xFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ 0x31) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def hexstr(data):
    return " ".join("%02x" % b for b in data)


def build_frame(cmd, func, payload, requires_response):
    header = bytes((
        DELIMITER, cmd, REQ_WITH_RESPONSE if requires_response else REQ_WITHOUT_RESPONSE,
        FUNC_HOST, 0x00, func, DEV_PLATFORM,
        len(payload) & 0xFF, (len(payload) >> 8) & 0xFF,
    ))
    return header + payload + bytes((crc8(header + payload),))


def status_request():
    return build_frame(CMD_READ_REQUEST, CMD_STATUS, b"", True)


def speed_frame(yaw, pitch):
    return build_frame(CMD_WRITE_REQUEST, CMD_CONTROL_SPEED,
                       struct.pack("<ff", float(yaw), float(pitch)), False)


def mode_frame(mode):
    return build_frame(CMD_WRITE_REQUEST, CMD_MODE, struct.pack("<B", mode), False)


def iso(epoch_ns):
    return datetime.datetime.fromtimestamp(epoch_ns / 1e9).isoformat(
        timespec="milliseconds")


def kernel_stamp(ser):
    """TIOCGSTAMP (0x8906) when the kernel/driver supports it, else None."""
    try:
        raw = fcntl.ioctl(ser.fileno(), 0x8906, struct.pack("ll", 0, 0))
        sec, usec = struct.unpack("ll", raw[:16])
        return sec + usec / 1e6
    except Exception:
        return None


def read_exact(ser, count, deadline_ns):
    out = bytearray()
    while len(out) < count:
        remaining = (deadline_ns - time.monotonic_ns()) / 1e9
        if remaining <= 0:
            break
        ser.timeout = min(0.01, remaining)
        chunk = ser.read(count - len(out))
        if not chunk:
            break
        out.extend(chunk)
    return bytes(out)


def decode_status(payload):
    if len(payload) != STATUS_PAYLOAD_LEN:
        return None
    f = lambda off: struct.unpack_from("<f", payload, off)[0]
    return {
        "mode": payload[0],
        "mems_mode": payload[1],
        "mems_errors": payload[2],
        "mems_speed_yaw": f(9),
        "mems_speed_pitch": f(13),
        "mems_angle_yaw": f(17),
        "mems_angle_pitch": f(21),
        "motor_yaw_mode": payload[25],
        "motor_yaw_errors": payload[26],
        "motor_yaw_angle": f(28),
        "motor_yaw_speed": f(32),
        "motor_pitch_mode": payload[36],
        "motor_pitch_errors": payload[37],
        "motor_pitch_angle": f(39),
        "motor_pitch_speed": f(43),
    }


def read_status(ser, request, timeout_s):
    """One request -> one CRC-valid STATUS reply (or an explicit failure)."""
    ser.reset_input_buffer()
    tx_mono = time.monotonic_ns()
    tx_wall = time.time_ns()
    ser.write(request)
    deadline = time.monotonic_ns() + int(timeout_s * 1e9)

    first = read_exact(ser, 1, deadline)
    while first and first[0] != DELIMITER and time.monotonic_ns() < deadline:
        first = read_exact(ser, 1, deadline)
    if not first or first[0] != DELIMITER:
        now_mono, now_wall = time.monotonic_ns(), time.time_ns()
        return {"ok": False, "reason": "no delimiter before deadline",
                "tx_hex": hexstr(request), "tx_mono_ns": tx_mono,
                "tx_wall_ns": tx_wall, "rx_mono_ns": now_mono,
                "rx_wall_ns": now_wall, "rx_wall_iso": iso(now_wall),
                "rx_hex": hexstr(first), "kernel_stamp_ns": None,
                "rtt_ms": (now_mono - tx_mono) / 1e6}

    header = first + read_exact(ser, HEADER_SIZE, deadline)
    if len(header) != HEADER_SIZE + 1:
        now_mono, now_wall = time.monotonic_ns(), time.time_ns()
        return {"ok": False, "reason": "short header",
                "tx_hex": hexstr(request), "tx_mono_ns": tx_mono,
                "tx_wall_ns": tx_wall, "rx_mono_ns": now_mono,
                "rx_wall_ns": now_wall, "rx_wall_iso": iso(now_wall),
                "rx_hex": hexstr(header), "kernel_stamp_ns": None,
                "rtt_ms": (now_mono - tx_mono) / 1e6,
                "rx_partial_hex": hexstr(header)}
    count = header[7] | (header[8] << 8)
    if count > 1024:
        now_mono, now_wall = time.monotonic_ns(), time.time_ns()
        return {"ok": False, "reason": "implausible byteCount=%d" % count,
                "tx_hex": hexstr(request), "tx_mono_ns": tx_mono,
                "tx_wall_ns": tx_wall, "rx_mono_ns": now_mono,
                "rx_wall_ns": now_wall, "rx_wall_iso": iso(now_wall),
                "rx_hex": hexstr(header), "kernel_stamp_ns": None,
                "rtt_ms": (now_mono - tx_mono) / 1e6,
                "rx_partial_hex": hexstr(header)}

    tail = read_exact(ser, count + 1, deadline)
    rx_mono = time.monotonic_ns()
    rx_wall = time.time_ns()
    frame = header + tail
    sample = {
        "ok": False, "reason": "", "tx_hex": hexstr(request),
        "rx_hex": hexstr(frame), "rx_len": len(frame),
        "tx_mono_ns": tx_mono, "rx_mono_ns": rx_mono,
        "tx_wall_ns": tx_wall, "rx_wall_ns": rx_wall,
        "rx_wall_iso": iso(rx_wall),
        "kernel_stamp_ns": None,
        "rtt_ms": (rx_mono - tx_mono) / 1e6,
    }
    kstamp = kernel_stamp(ser)
    if kstamp is not None:
        sample["kernel_stamp_ns"] = int(kstamp * 1e9)
    if len(tail) != count + 1:
        sample["reason"] = "short payload (%d/%d)" % (len(tail), count + 1)
        return sample
    if crc8(frame[:-1]) != frame[-1]:
        sample["reason"] = "CRC mismatch"
        return sample
    if frame[1] != 0x81 or frame[3] != CMD_STATUS:
        sample["reason"] = "not a STATUS reply (cmd=%02x src.func=%02x)" % (
            frame[1], frame[3])
        return sample

    decoded = decode_status(frame[9:-1])
    if decoded is None:
        sample["reason"] = "unexpected payload length %d" % (len(frame) - 10)
        return sample
    sample["ok"] = True
    sample["decoded"] = decoded
    return sample


def send_write(ser, frame, label):
    tx_mono = time.monotonic_ns()
    tx_wall = time.time_ns()
    ser.write(frame)
    return {"label": label, "tx_hex": hexstr(frame),
            "tx_mono_ns": tx_mono, "tx_wall_ns": tx_wall,
            "tx_wall_iso": iso(tx_wall)}


def mad_sigma(values):
    if len(values) < 2:
        return 0.0
    med = statistics.median(values)
    return 1.4826 * statistics.median([abs(v - med) for v in values])


def linfit(times, values):
    """OLS y = a + b*t; returns slope, R2, 95 % CI of slope, sigma, n."""
    n = len(times)
    if n < 3:
        return None
    mt = sum(times) / n
    my = sum(values) / n
    sxx = sum((t - mt) ** 2 for t in times)
    sxy = sum((t - mt) * (y - my) for t, y in zip(times, values))
    if sxx <= 0:
        return None
    slope = sxy / sxx
    intercept = my - slope * mt
    sse = sum((y - (intercept + slope * t)) ** 2 for t, y in zip(times, values))
    sst = sum((y - my) ** 2 for y in values)
    r2 = 1.0 - sse / sst if sst > 0 else 1.0
    df = n - 2
    sigma = math.sqrt(sse / df) if df > 0 and sse > 0 else 0.0
    ci = t_crit(df) * sigma / math.sqrt(sxx)
    return {"slope": slope, "intercept": intercept, "r2": r2,
            "ci95": ci, "sigma": sigma, "n": n,
            "t_start_s": times[0], "t_end_s": times[-1]}


def unwrap(values):
    out = list(values)
    for i in range(1, len(out)):
        while out[i] - out[i - 1] > 180.0:
            out[i] -= 360.0
        while out[i] - out[i - 1] < -180.0:
            out[i] += 360.0
    return out


def velocity_from_angle(times, angles, idxs):
    """Central difference d(angle)/dt at the given sample indices."""
    out = []
    for i in idxs:
        if i <= 0 or i >= len(times) - 1:
            continue
        dt_ms = times[i + 1] - times[i - 1]
        if dt_ms > 0:
            # times are ms; velocity must be deg/s and abscissa seconds.
            out.append((times[i] / 1000.0,
                        (angles[i + 1] - angles[i - 1]) / (dt_ms / 1000.0)))
    return out


def analyse_run(run, axis, step_value, speed_source):
    """Return a dict; 'measured' is true only after a real step response."""
    samples = run["samples"]
    step_ev = next((e for e in run["events"] if e["label"] == "STEP"), None)
    result = {"measured": False, "reason": "", "axis": axis,
              "step_deg_s": step_value, "speed_source": speed_source}
    if step_ev is None:
        result["reason"] = "no STEP event (baseline run)"
        return result

    start = run["start_mono_ns"]
    step_ms = (step_ev["tx_mono_ns"] - start) / 1e6
    result["step_t_ms"] = step_ms

    key_speed = "mems_speed_yaw" if speed_source == "mems" else "motor_yaw_speed"
    key_angle = "motor_yaw_angle"
    if axis == "pitch":
        key_speed = "mems_speed_pitch" if speed_source == "mems" else "motor_pitch_speed"
        key_angle = "motor_pitch_angle"

    valid = [(i, s) for i, s in enumerate(samples)
             if s["ok"] and "decoded" in s]
    if len(valid) < 10:
        result["reason"] = "too few valid STATUS replies (%d)" % len(valid)
        return result

    times = [(s["rx_mono_ns"] - start) / 1e6 for _, s in valid]
    speeds = [s["decoded"][key_speed] for _, s in valid]
    pre = [(t, v, i) for (t, v, (i, _)) in zip(times, speeds, valid) if t < step_ms]
    post = [(t, v, i) for (t, v, (i, _)) in zip(times, speeds, valid) if t >= step_ms]
    if len(pre) < 5 or len(post) < 10:
        result["reason"] = "pre=%d post=%d samples" % (len(pre), len(post))
        return result

    base = statistics.median([v for _, v, _ in pre])
    noise = mad_sigma([v for _, v, _ in pre])
    tail_n = max(5, min(25, len(post) // 3))
    plateau = statistics.median([v for _, v, _ in post[-tail_n:]])
    delta = plateau - base
    result.update({"baseline_speed": base, "baseline_noise_sigma": noise,
                   "plateau_speed": plateau, "delta_speed": delta,
                   "n_pre": len(pre), "n_post": len(post)})

    if abs(delta) < max(0.5, 3.0 * noise):
        result["reason"] = ("no speed response: |delta|=%.4f below max(0.5, 3*sigma=%.4f)"
                            % (abs(delta), 3.0 * noise))
        return result

    sign = 1.0 if delta > 0 else -1.0
    onset = None
    end = None
    for j, (t, v, i) in enumerate(post):
        if sign * (v - base) >= 0.1 * abs(delta):
            onset = j
            break
    if onset is None:
        result["reason"] = "no onset found"
        return result
    for j in range(onset, len(post)):
        t, v, i = post[j]
        if sign * (v - base) >= 0.9 * abs(delta):
            end = j
            break
    if end is None:
        end = len(post) - 1
    if end - onset + 1 < 3:
        result["reason"] = "ramp has %d samples (<3)" % (end - onset + 1)
        return result

    ramp = post[onset:end + 1]
    ramp_idx = [i for _, _, i in ramp]
    # times are in ms here; the regression abscissa must be seconds so that
    # the slope of speed (deg/s) is acceleration in deg/s^2.
    fit_speed = linfit([t / 1000.0 for t, _, _ in ramp], [v for _, v, _ in ramp])
    if fit_speed is None:
        result["reason"] = "linear fit failed"
        return result

    angles = unwrap([s["decoded"][key_angle] for _, s in valid])
    vel = velocity_from_angle(times, angles, ramp_idx)
    fit_angle = linfit([t for t, _ in vel], [v for _, v in vel]) if len(vel) >= 3 else None

    result["measured"] = True
    result["ramp_window_ms"] = [ramp[0][0] - step_ms, ramp[-1][0] - step_ms]
    result["ramp_n"] = len(ramp)
    result["a_speed_deg_s2"] = fit_speed["slope"]
    result["a_speed_ci95"] = fit_speed["ci95"]
    result["a_speed_r2"] = fit_speed["r2"]
    result["a_speed_sigma"] = fit_speed["sigma"]
    if fit_angle:
        result["a_angle_deg_s2"] = fit_angle["slope"]
        result["a_angle_ci95"] = fit_angle["ci95"]
        result["a_angle_r2"] = fit_angle["r2"]
        result["a_angle_n"] = fit_angle["n"]
        denom = max(abs(fit_speed["slope"]), abs(fit_angle["slope"]))
        result["method_spread"] = (abs(fit_speed["slope"] - fit_angle["slope"]) / denom
                                   if denom > 0 else float("inf"))
    else:
        result["a_angle_deg_s2"] = None
        result["method_spread"] = None
    return result


def run_samples(ser, request, duration_s, period_ns, timeout_s, start,
                step_at_s=None, step_frame=None):
    """Poll STATUS for duration_s; optionally inject one write at step_at_s."""
    samples = []
    events = []
    step_sent = False
    next_tick = start + period_ns
    end = start + int(duration_s * 1e9)
    while time.monotonic_ns() < end:
        sample = read_status(ser, request, timeout_s)
        sample["t_ms"] = (sample["rx_mono_ns"] - start) / 1e6
        samples.append(sample)
        if (step_frame is not None and not step_sent
                and (time.monotonic_ns() - start) >= int(step_at_s * 1e9)):
            events.append(send_write(ser, step_frame, "STEP"))
            step_sent = True
        now = time.monotonic_ns()
        if now < next_tick:
            time.sleep((next_tick - now) / 1e9)
        next_tick += period_ns
    return samples, events


def speed_of(sample):
    d = sample.get("decoded", {})
    return max(abs(d.get("mems_speed_yaw", 0.0)),
               abs(d.get("mems_speed_pitch", 0.0)))


def restore(ser, request, timeout_s, retries=3):
    """ALWAYS stop motion and return to Stabilization; verify BOTH by STATUS.

    Writes are intermittently dropped by this board, so each write is repeated
    until the following STATUS poll confirms the state (max ``retries``).
    A mode=C1 alone is NOT enough: speed=0 is verified independently.
    """
    events = []
    for attempt in range(retries):
        events.append(send_write(ser, speed_frame(0.0, 0.0),
                                 "RESTORE_SPEED_ZERO"))
        time.sleep(0.05)
        s = read_status(ser, request, timeout_s)
        if s["ok"] and speed_of(s) < 0.5:
            break
    for attempt in range(retries):
        events.append(send_write(ser, mode_frame(MODE_STABILIZATION),
                                 "RESTORE_MODE_C1"))
        time.sleep(0.05)
        s = read_status(ser, request, timeout_s)
        if s["ok"] and s["decoded"]["mode"] == MODE_STABILIZATION and speed_of(s) < 0.5:
            break
    verify = []
    for _ in range(3):
        s = read_status(ser, request, timeout_s)
        d = s.get("decoded", {})
        verify.append({
            "ok": s["ok"], "mode": d.get("mode"),
            "mems_speed_yaw": d.get("mems_speed_yaw"),
            "mems_speed_pitch": d.get("mems_speed_pitch"),
            "rx_hex": s.get("rx_hex", ""), "reason": s.get("reason", ""),
        })
    verified = all(v["ok"] and v["mode"] == MODE_STABILIZATION
                   and max(abs(v["mems_speed_yaw"]), abs(v["mems_speed_pitch"])) < 0.5
                   for v in verify)
    return events, {"verified": verified, "polls": verify}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", default="/dev/ttyS1")
    ap.add_argument("--baudrate", type=int, default=BAUDRATE)
    ap.add_argument("--period-ms", type=int, default=20)
    ap.add_argument("--timeout", type=float, default=0.02)
    ap.add_argument("--baseline-s", type=float, default=1.5)
    ap.add_argument("--pre-s", type=float, default=0.5)
    ap.add_argument("--step-s", type=float, default=3.0)
    ap.add_argument("--rest-s", type=float, default=0.5)
    ap.add_argument("--step-deg-s", type=float, default=5.0)
    ap.add_argument("--axis", choices=("yaw", "pitch"), default="yaw")
    ap.add_argument("--repeat", type=int, default=2)
    ap.add_argument("--restore-retries", type=int, default=3,
                    help="write retries until mode=C1 AND |speed|<0.5 deg/s")
    ap.add_argument("--speed-source", choices=("auto", "mems", "motor"), default="auto")
    ap.add_argument("--allow-write", action="store_true",
                    help="required to send any CONTROL_SPEED/MODE frame")
    ap.add_argument("--dry-run", action="store_true",
                    help="print the wire frames without opening the port")
    args = ap.parse_args(argv)

    if args.period_ms < 5 or args.period_ms > 50:
        ap.error("--period-ms must be in [5, 50]")
    if not 0.01 <= args.timeout <= 0.5:
        ap.error("--timeout must be in [0.01, 0.5]")
    if not 0.5 <= abs(args.step_deg_s) <= 5.0:
        ap.error("|step-deg-s| must be in [0.5, 5.0] deg/s (small step only)")
    if args.repeat < 0 or args.repeat > 4:
        ap.error("--repeat must be in [0, 4]")
    if not 1 <= args.restore_retries <= 6:
        ap.error("--restore-retries must be in [1, 6]")
    if args.step_s <= args.pre_s:
        ap.error("--step-s must exceed --pre-s")

    request = status_request()
    step = abs(args.step_deg_s) * (1.0 if args.step_deg_s > 0 else -1.0)
    if args.axis == "pitch":
        step_payload = (0.0, step)
    else:
        step_payload = (step, 0.0)
    step_frame = speed_frame(*step_payload)

    print("STATUS request : %s" % hexstr(request))
    print("STEP frame     : %s (%s=%+.2f deg/s)" % (
        hexstr(step_frame), args.axis, step))
    print("RESTORE frames : %s | %s" % (
        hexstr(speed_frame(0.0, 0.0)), hexstr(mode_frame(MODE_STABILIZATION))))
    if args.dry_run:
        return 0
    if not args.allow_write:
        print("READ-ONLY: --allow-write not given; no write command will be sent")

    try:
        import serial
    except ImportError:
        print("pyserial missing", file=sys.stderr)
        return 2

    try:
        ser = serial.Serial(args.port, baudrate=args.baudrate, timeout=args.timeout)
    except Exception as exc:
        print("cannot open %s: %s" % (args.port, exc), file=sys.stderr)
        return 2

    report = {
        "meta": {
            "port": args.port, "baudrate": args.baudrate,
            "period_ms": args.period_ms, "timeout_s": args.timeout,
            "baseline_s": args.baseline_s, "pre_s": args.pre_s,
            "step_s": args.step_s, "rest_s": args.rest_s,
            "axis": args.axis, "step_deg_s": step,
            "allow_write": bool(args.allow_write),
            "utc_start": datetime.datetime.now(datetime.timezone.utc).isoformat(
                timespec="seconds").replace("+00:00", "Z"),
            "script": "hw_a_real_probe.py",
        },
        "runs": [], "restore": None, "summary": {},
    }

    try:
        if args.baseline_s > 0:
            start = time.monotonic_ns()
            samples, events = run_samples(ser, request, args.baseline_s,
                                          args.period_ms * 1000000, args.timeout,
                                          start)
            report["runs"].append({"kind": "baseline", "start_mono_ns": start,
                                   "samples": samples, "events": events})
            ok = [s for s in samples if s["ok"]]
            print("baseline: %d/%d valid frames" % (len(ok), len(samples)))
            if ok:
                ang = [s["decoded"]["motor_%s_angle" % args.axis] for s in ok]
                spd = [s["decoded"]["mems_speed_%s" % args.axis] for s in ok]
                print("baseline motor angle: first=%.4f last=%.4f sigma(dAngle)=%.5f"
                      % (ang[0], ang[-1], mad_sigma([b - a for a, b in zip(ang, ang[1:])])))
                print("baseline mems speed : median=%.4f sigma=%.4f"
                      % (statistics.median(spd), mad_sigma(spd)))

        source = args.speed_source
        if source == "auto":
            source = "mems"  # MotorStatus.speed is all-zero here; see A_REAL_ANALYSIS

        for n in range(args.repeat):
            # Between runs: stop and restore before arming the next step.
            if args.allow_write:
                restore(ser, request, args.timeout, args.restore_retries)
                time.sleep(args.rest_s)
            start = time.monotonic_ns()
            samples, events = run_samples(
                ser, request, args.step_s, args.period_ms * 1000000,
                args.timeout, start, step_at_s=args.pre_s,
                step_frame=step_frame if args.allow_write else None)
            run = {"kind": "step", "index": n + 1, "start_mono_ns": start,
                   "samples": samples, "events": events}
            run["analysis"] = analyse_run(run, args.axis, step, source)
            report["runs"].append(run)
            a = run["analysis"]
            print("run %d: valid=%d/%d measured=%s reason=%s" % (
                n + 1, sum(1 for s in samples if s["ok"]), len(samples),
                a["measured"], a["reason"] or "-"))
            if a["measured"]:
                print("  a_speed=%.3f +/- %.3f deg/s^2 (n=%d, R2=%.3f), "
                      "a_angle=%s" % (
                          a["a_speed_deg_s2"], a["a_speed_ci95"], a["ramp_n"],
                          a["a_speed_r2"],
                          ("%.3f" % a["a_angle_deg_s2"]
                           if a["a_angle_deg_s2"] is not None else "n/a")))
    finally:
        if args.allow_write:
            events, verification = restore(ser, request, args.timeout,
                                           args.restore_retries)
            report["restore"] = {"events": events, "verification": verification}
            print("RESTORE: mode=%s speed=%s verified=%s" % (
                [v["mode"] for v in verification["polls"]],
                [v["mems_speed_yaw"] for v in verification["polls"]],
                verification["verified"]))
        ser.close()
        print("UART closed")

    measured = [r["analysis"] for r in report["runs"]
                if r["kind"] == "step" and r["analysis"].get("measured")]
    summary = {
        "provenance": "MEASURED" if measured else "NOT MEASURED",
        "n_runs_measured": len(measured),
        "n_attempted": args.repeat if args.allow_write else 0,
    }
    if measured:
        vals = [a["a_speed_deg_s2"] for a in measured]
        med = statistics.median(vals)
        spread = (max(vals) - min(vals)) / abs(med) if med else float("inf")
        summary.update({
            "a_speed_deg_s2_median": med,
            "a_speed_deg_s2_values": vals,
            "repeat_spread": spread,
            "method_spreads": [a.get("method_spread") for a in measured],
            "min_ramp_n": min(a["ramp_n"] for a in measured),
            "relative_ci": max(a["a_speed_ci95"] / abs(a["a_speed_deg_s2"])
                               for a in measured),
        })
        criteria = {
            "ramp_n_ge_30": summary["min_ramp_n"] >= 30,
            "ci_rel_le_0_30": summary["relative_ci"] <= 0.30,
            "repeat_spread_le_0_30": spread <= 0.30,
            "at_least_2_runs": len(measured) >= 2,
            "methods_agree_le_0_30": all(
                s is not None and s <= 0.30 for s in summary["method_spreads"]),
            "restore_verified": (report["restore"] is not None
                                 and report["restore"]["verification"]["verified"]),
        }
        summary["criteria"] = criteria
        summary["certifiable"] = all(criteria.values())
    else:
        summary["criteria"] = {}
        summary["certifiable"] = False
    summary["verdict"] = ("R22 CAN BE CLOSED" if summary["certifiable"]
                          else "NOT CERTIFIED - R22 REMAINS OPEN")
    report["summary"] = summary

    print("\nSUMMARY: provenance=%s n_measured=%d/%d certifiable=%s" % (
        summary["provenance"], summary["n_runs_measured"],
        summary["n_attempted"], summary["certifiable"]))
    if measured:
        print("a_real(m.speed)=%.3f deg/s^2, repeat spread=%.3f, min ramp n=%d"
              % (summary["a_speed_deg_s2_median"], summary["repeat_spread"],
                 summary["min_ramp_n"]))
    print("VERDICT: %s" % summary["verdict"])
    print("===JSON_BEGIN===")
    print(json.dumps(report, sort_keys=True))
    print("===JSON_END===")
    return 0


if __name__ == "__main__":
    sys.exit(main())
