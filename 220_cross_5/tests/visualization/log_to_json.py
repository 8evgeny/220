#!/usr/bin/env python3
"""Конвертер логов демона в JSON для tracking_visualizer.html.

Источники (включаются ключами GyroPlatform.Trace_Speed_Cmd=true и,
опционально, GyroPlatform.UART_Debug=true):
  [PLATFORM] updateTrackerObject cx=… cy=… w=… h=…   → ожидаемая/визуальная линия
  [PLATFORM] onTrackerSpeed pitch=… yaw=…            → команда скорости (°/с)
  GSP  TX: xx xx …                                    → байты CONTROL_SPEED (°/с)

Угол по кадру: (cx − W/2)/W · FOV_W  (азимут), (cy − H/2)/H · FOV_H (угол места).
Реальный угол наведения интегрируется из команд скорости по времени:
    real(t+dt) = real(t) + speed(t) · dt

Usage:
  python3 log_to_json.py journal.log -o tracking.json --test HW-37 --channel tv
  python3 log_to_json.py journal.log -o tracking.json --test HW-49 --use-uart
"""
import argparse
import datetime as dt
import json
import re
import struct
import sys

TS_RE = re.compile(r'^(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)')
RECT_RE = re.compile(r'updateTrackerObject cx=(\d+) cy=(\d+) w=(\d+) h=(\d+)')
SPD_RE = re.compile(r'onTrackerSpeed pitch=(-?[\d.]+) yaw=(-?[\d.]+)')
TX_RE = re.compile(r'TX:\s*((?:[0-9a-fA-F]{2}\s*)+)')

CRC_TABLE = []
for i in range(256):
    v = i
    for _ in range(8):
        v = ((v << 1) ^ 0x31) & 0xFF if v & 0x80 else (v << 1) & 0xFF
    CRC_TABLE.append(v)


def crc8(data):
    c = 0xFF
    for b in data:
        c = CRC_TABLE[c ^ b]
    return c & 0xFF


def parse_ts(line):
    m = TS_RE.match(line)
    if not m:
        return None
    try:
        return dt.datetime.strptime(m.group(1), '%Y-%m-%d %H:%M:%S.%f')
    except ValueError:
        return None


def decode_tx(hexstr):
    bs = bytes(int(x, 16) for x in hexstr.split())
    if len(bs) < 17:
        return None
    cmd, status, sfunc, sdev, dstfunc, dstddev = bs[0:6]
    count = bs[6] | (bs[7] << 8)
    if cmd != 0x00 or dstfunc != 0x03 or count != 8 or len(bs) != 17:
        return None
    if crc8(bs[:-1]) != bs[-1]:
        return None
    yaw, pitch = struct.unpack('<ff', bs[8:16])
    if not (abs(yaw) < 1e6 and abs(pitch) < 1e6):
        return None
    return yaw, pitch


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('log', help='файл лога (journalctl -o short-iso > log)')
    ap.add_argument('-o', '--out', default='tracking.json')
    ap.add_argument('--test', default='HW-37', help='ID теста для селектора')
    ap.add_argument('--channel', choices=['tv', 'ir'], default='tv')
    ap.add_argument('--use-uart', action='store_true', help='брать скорость из байт GSP TX вместо onTrackerSpeed')
    ap.add_argument('--fov-w', type=float, default=None)
    ap.add_argument('--fov-h', type=float, default=None)
    ap.add_argument('--frame-w', type=int, default=None)
    ap.add_argument('--frame-h', type=int, default=None)
    args = ap.parse_args()

    if args.channel == 'tv':
        fw = args.frame_w or 1920
        fh = args.frame_h or 1080
        fov_w = args.fov_w or 58.1
        fov_h = args.fov_h or 45.1
    else:
        fw = args.frame_w or 640
        fh = args.frame_h or 512
        fov_w = args.fov_w or 26.99
        fov_h = args.fov_h or 21.73

    rects, speeds = [], []
    t0 = None
    with open(args.log, 'r', errors='replace') as f:
        for line in f:
            ts = parse_ts(line)
            if ts is None:
                continue
            if t0 is None:
                t0 = ts
            t_ms = (ts - t0).total_seconds() * 1000.0
            m = RECT_RE.search(line)
            if m:
                cx, cy, w, h = map(int, m.groups())
                rects.append((t_ms, cx, cy, w, h))
                continue
            if args.use_uart:
                m = TX_RE.search(line)
                if m:
                    sp = decode_tx(m.group(1))
                    if sp:
                        speeds.append((t_ms, sp[0], sp[1]))  # yaw, pitch
            else:
                m = SPD_RE.search(line)
                if m:
                    pitch, yaw = map(float, m.groups())
                    speeds.append((t_ms, yaw, pitch))

    if not rects:
        print('НЕТ меток updateTrackerObject — включите GyroPlatform.Trace_Speed_Cmd=true', file=sys.stderr)
        return 2

    samples = []
    real_yaw = real_pitch = 0.0
    si = 0
    for t_ms, cx, cy, w, h in rects:
        exp_yaw = (cx - fw / 2.0) / fw * fov_w
        exp_pitch = (cy - fh / 2.0) / fh * fov_h
        vis_yaw = exp_yaw
        vis_pitch = exp_pitch
        while si < len(speeds) and speeds[si][0] <= t_ms:
            st, sy, sp_ = speeds[si]
            if si + 1 < len(speeds):
                dt_s = max(0.0, (speeds[si + 1][0] - st) / 1000.0)
            else:
                dt_s = 0.0
            real_yaw += sy * dt_s
            real_pitch += sp_ * dt_s
            si += 1
        samples.append({
            't': round(t_ms, 1),
            'expected_yaw': round(exp_yaw, 4),
            'expected_pitch': round(exp_pitch, 4),
            'real_yaw': round(real_yaw, 4),
            'real_pitch': round(real_pitch, 4),
            'visual_yaw': round(vis_yaw, 4),
            'visual_pitch': round(vis_pitch, 4),
            'locked': 1 if (cx or cy) else 0,
            'cmd_yaw': round(speeds[si][1], 4) if si < len(speeds) else 0.0,
            'cmd_pitch': round(speeds[si][2], 4) if si < len(speeds) else 0.0,
            # поля для видеокадра с рамкой захвата
            'frame_w': fw,
            'frame_h': fh,
            'target_cx': cx,
            'target_cy': cy,
            'target_w': w,
            'target_h': h,
        })

    out = {
        'test': args.test,
        'name': f'{args.test} — {args.channel.upper()} (log → JSON)',
        'duration_ms': round(samples[-1]['t'] - samples[0]['t'], 1) if samples else 0,
        'source': args.log,
        'samples': samples,
    }
    with open(args.out, 'w') as f:
        json.dump(out, f, ensure_ascii=False)
    print(f'{len(samples)} сэмплов → {args.out} (канал {args.channel}, FOV {fov_w}×{fov_h}°)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
