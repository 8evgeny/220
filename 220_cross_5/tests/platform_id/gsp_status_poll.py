#!/usr/bin/env python3
"""Elementary STATUS (0x05) poller for the gyro platform over UART.

Read-only helper: it only sends STATUS read requests and prints what comes
back.  It never writes configuration, never touches production sources and
never stops/kills any process.  If the port is already held by the daemon,
it prints "port busy" and exits.

Wire frame (VdbProtocol.h / VdbCommand.cpp / DelimiterAndCrc8CommandDecorator.cpp):

    byte 0     : 0xAA start delimiter
    byte 1     : cmd       0x01 = ReadRequest
    byte 2     : status    0x80 = RequestWithResponse
    byte 3     : src.function  (host = 0x00)
    byte 4     : src.device
    byte 5     : dst.function  (STATUS = 0x05, GyroPlatformProtocol.h)
    byte 6     : dst.device    (platform = 0x01)
    bytes 7,8  : byteCount LE (0 for the request)
    bytes 9..  : payload (none for the request)
    last byte  : CRC8, poly 0x31, init 0xFF, xor 0x00, non-reflected

Default request (same as the observed board log):
    aa 01 80 00 00 05 01 00 00 15

A real STATUS reply carries a 47-byte packed TelemetryUART payload
(GyroPlatformProtocol.h):

    off 0   uint8  mode                         off 25  motorYaw.mode
    off 1   uint8  mems.mode                    off 26  motorYaw.errors
    off 2   uint8  mems.errors                  off 27  motorYaw.flags
    off 3-6 uint8  mems.flags (4 bytes)         off 28  motorYaw.angle   f32 LE
    off 7   uint8  mems.axisSwitchMode          off 32  motorYaw.speed   f32 LE
    off 8   uint8  mems.memsProcessMode         off 36  motorPitch.mode
    off 9   f32 LE mems.speedYaw                off 37  motorPitch.errors
    off 13  f32 LE mems.speedPitch              off 38  motorPitch.flags
    off 17  f32 LE mems.angleYaw                off 39  motorPitch.angle f32 LE
    off 21  f32 LE mems.anglePitch              off 43  motorPitch.speed f32 LE

Payloads of unknown length are printed as RAW + length only, without
inventing fields.  The 16-byte payload emitted by Software/tests/gsp_plant_sim.h
(4 float32: yaw angle, pitch angle, yaw speed, pitch speed) is also decoded.
"""

import argparse
import datetime
import struct
import sys
import time

BAUDRATE = 115200
DELIMITER = 0xAA
CMD_READ_REQUEST = 0x01
STATUS_WITH_RESPONSE = 0x80
FUNC_HOST = 0x00
FUNC_STATUS = 0x05
DEV_PLATFORM = 0x01
HEADER_SIZE = 8

MODE_NAMES = {
    0xC0: "Dummy",
    0xC1: "Stabilization",
    0xC2: "RotaryPlatform",
    0xC3: "Parkin",
    0xC4: "Off",
    0xFF: "Unknown",
}

MOTOR_ERROR_BITS = (
    "overcurrent", "overtemperature", "overspeed",
    "weakMagneticField", "lowVoltage",
)
MOTOR_FLAG_BITS = (
    "error", "sectorLimitEnable", "calibrationEnable", "unsavedData",
)


def crc8(data):
    """Goen220Crc.cpp: table poly 0x31, init 0xFF, xor 0x00, non-reflected."""
    crc = 0xFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ 0x31) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def build_request(src_dev=0x00, dst_dev=DEV_PLATFORM):
    header = bytes((
        DELIMITER,
        CMD_READ_REQUEST,
        STATUS_WITH_RESPONSE,
        FUNC_HOST,
        src_dev & 0xFF,
        FUNC_STATUS,
        dst_dev & 0xFF,
        0x00, 0x00,  # byteCount = 0, little endian
    ))
    return header + bytes((crc8(header),))


def hexstr(data):
    return " ".join("%02x" % b for b in data)


def bits(value, names):
    set_bits = [name for i, name in enumerate(names) if value & (1 << i)]
    return "%02x (%s)" % (value, ",".join(set_bits) if set_bits else "-")


def float_at(payload, offset):
    return struct.unpack_from("<f", payload, offset)[0]


def find_frame(buf):
    """Return the first CRC-valid frame in buf, or None."""
    for i, byte in enumerate(buf):
        if byte != DELIMITER or len(buf) < i + HEADER_SIZE + 2:
            continue
        count = buf[i + 7] | (buf[i + 8] << 8)
        size = 1 + HEADER_SIZE + count + 1
        if len(buf) < i + size:
            continue
        frame = bytes(buf[i:i + size])
        if crc8(frame[:-1]) == frame[-1]:
            return frame
    return None


def decode_payload(payload):
    """Print decoded fields only for layouts known from the repository."""
    if len(payload) == 47:  # sizeof(TelemetryUART) in GyroPlatformProtocol.h
        mode = payload[0]
        print("  mode=%02x (%s)  mems.mode=%02x  mems.errors=%s"
              % (mode, MODE_NAMES.get(mode, "?"), payload[1],
                 bits(payload[2], ("errorAllMems",))))
        print("  mems.flags notConfigured=%02x illegalData=%02x "
              "noResponseOnSpi=%02x reserve=%02x"
              % tuple(payload[3:7]))
        print("  mems.axisSwitchMode=%02x memsProcessMode=%02x"
              % (payload[7], payload[8]))
        print("  angle yaw=%.4f pitch=%.4f  speed yaw=%.4f pitch=%.4f "
              "(mems, deg/deg-s)"
              % (float_at(payload, 17), float_at(payload, 21),
                 float_at(payload, 9), float_at(payload, 13)))
        for name, off in (("motorYaw", 25), ("motorPitch", 36)):
            print("  %s mode=%02x errors=%s flags=%s angle=%.4f speed=%.4f"
                  % (name, payload[off],
                     bits(payload[off + 1], MOTOR_ERROR_BITS),
                     bits(payload[off + 2], MOTOR_FLAG_BITS),
                     float_at(payload, off + 3), float_at(payload, off + 7)))
    elif len(payload) == 16:  # gsp_plant_sim.h test subset: 4 x float32 LE
        print("  [16-byte simulator subset] angle yaw=%.4f pitch=%.4f  "
              "speed yaw=%.4f pitch=%.4f"
              % (float_at(payload, 0), float_at(payload, 4),
                 float_at(payload, 8), float_at(payload, 12)))
    else:
        print("  payload len=%d: unknown layout, RAW only" % len(payload))


def read_reply(ser, timeout):
    """Collect bytes until timeout or until a complete CRC-valid frame."""
    buf = bytearray()
    deadline = time.monotonic() + timeout
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        ser.timeout = remaining
        chunk = ser.read(256)
        if not chunk:
            break
        buf.extend(chunk)
        if find_frame(buf) is not None:
            break
    return bytes(buf)


def poll(ser, request, timeout):
    stamp = datetime.datetime.now().isoformat(timespec="milliseconds")
    ser.write(request)
    raw = read_reply(ser, timeout)
    frame = find_frame(raw)

    print("%s TX raw (%d bytes): %s" % (stamp, len(request), hexstr(request)))
    print("%s RX raw (%d bytes): %s"
          % (datetime.datetime.now().isoformat(timespec="milliseconds"),
             len(raw), hexstr(raw)))

    if frame is None:
        print("  no CRC-valid STATUS frame received")
        return

    count = frame[7] | (frame[8] << 8)
    payload = frame[9:-1]
    print("  frame: cmd=%02x status=%02x src.func=%02x src.dev=%02x "
          "dst.func=%02x dst.dev=%02x byteCount=%d crc=OK"
          % (frame[1], frame[2], frame[3], frame[4], frame[5], frame[6], count))
    if len(payload) != count:
        print("  byteCount mismatch: header=%d actual=%d, RAW only"
              % (count, len(payload)))
        return
    if frame[3] != FUNC_STATUS:
        print("  not a STATUS reply (src.func=%02x), RAW only" % frame[3])
        return
    decode_payload(payload)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", default="/dev/ttyS1", help="UART device (default: /dev/ttyS1)")
    ap.add_argument("--baudrate", type=int, default=BAUDRATE)
    ap.add_argument("--timeout", type=float, default=0.2,
                    help="read timeout in seconds (default: 0.2)")
    ap.add_argument("--period-ms", type=int, default=200,
                    help="poll period in ms (default: 200)")
    ap.add_argument("--count", type=int, default=0,
                    help="number of polls, 0 = until Ctrl+C (default: 0)")
    ap.add_argument("--once", action="store_true",
                    help="single poll (equivalent to --count 1)")
    ap.add_argument("--src-dev", type=int, default=0x00,
                    help="source device id (default: 0x00, as in the board log)")
    ap.add_argument("--dst-dev", type=int, default=DEV_PLATFORM,
                    help="platform device id (default: 0x01)")
    ap.add_argument("--dry-run", action="store_true",
                    help="print the request frame without opening the port")
    args = ap.parse_args(argv)

    if args.period_ms <= 0:
        ap.error("--period-ms must be positive")
    if args.count < 0:
        ap.error("--count must be >= 0")
    if not 0.2 <= args.timeout <= 0.5:
        ap.error("--timeout must be between 0.2 and 0.5 seconds")

    request = build_request(args.src_dev, args.dst_dev)
    print("STATUS request: %s (%d bytes)" % (hexstr(request), len(request)))
    if args.dry_run:
        return 0

    try:
        import serial
    except ImportError:
        print("pyserial is not installed (pip3 install pyserial)", file=sys.stderr)
        return 2

    try:
        ser = serial.Serial(args.port, baudrate=args.baudrate,
                            timeout=args.timeout)
    except serial.SerialException as exc:
        message = str(exc).lower()
        if ("busy" in message or "permission denied" in message
                or "could not open port" in message):
            print("port busy: %s: %s" % (args.port, exc), file=sys.stderr)
        else:
            print("serial error: %s: %s" % (args.port, exc), file=sys.stderr)
        return 2

    # None means "poll forever"; --once is one poll, an explicit --count wins.
    remaining = None if not (args.once or args.count) else (args.count or 1)
    try:
        with ser:
            while remaining is None or remaining > 0:
                started = time.monotonic()
                poll(ser, request, args.timeout)
                # Keep the requested period regardless of read duration.
                time.sleep(max(0.0, args.period_ms / 1000.0
                               - (time.monotonic() - started)))
                if remaining is not None:
                    remaining -= 1
    except KeyboardInterrupt:
        print("\ninterrupted by user, port closed")
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
