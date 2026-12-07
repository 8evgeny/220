#!/usr/bin/env python3
"""Build/send the 516-byte UDP command packet used by the daemon.

SAFETY: this helper deliberately accepts ONLY AUTOTUNE_START (0x3A) and
AUTOTUNE_STOP (0x3B).  It cannot send SET_SPEED, SET_RELATIVE_ANGLE or any
other motion command.  consult README.md before using it.

Packet layout (Software/EXTERNAL_PROTOCOL.md, section 3):
  0  uint16 preambule = 0
  2  uint16 flag      = 0x0100
  4  uint8  CMD       = 0
  5  uint8  STATUS    = 0
  6  uint16 SRC       = 0
  8  uint16 DST       = 0x0103
  10 uint16 WORD_COUNT= 126
  12 uint16 CODE      (0x3A start / 0x3B stop)
  14 uint16 SUPP      = 0
  16 ... 516 bytes total, payload zeros
"""

import argparse
import socket
import struct
import sys

PACKET_SIZE = 516
HOST_DEFAULT = "192.168.1.96"
PORT_DEFAULT = 52516
ALLOWED = {0x3A: "AUTOTUNE_START", 0x3B: "AUTOTUNE_STOP"}


def build_packet(code: int) -> bytes:
    if code not in ALLOWED:
        raise ValueError("code 0x%02X is not allowed by this safety helper" % code)
    packet = bytearray(PACKET_SIZE)
    struct.pack_into("<HHBBHHHHH", packet, 0,
                     0x0000, 0x0100, 0x00, 0x00, 0x0000, 0x0103, 126, code, 0)
    return bytes(packet)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--code", required=True,
                    help="0x3A (AUTOTUNE_START) or 0x3B (AUTOTUNE_STOP)")
    ap.add_argument("--host", default=HOST_DEFAULT)
    ap.add_argument("--port", type=int, default=PORT_DEFAULT)
    ap.add_argument("--dry-run", action="store_true",
                    help="print the packet but do not open a socket")
    args = ap.parse_args(argv)
    try:
        code = int(args.code, 0)
    except ValueError:
        ap.error("--code must be 0x3A or 0x3B")
    if code not in ALLOWED:
        ap.error("only AUTOTUNE_START/STOP are permitted (refusing code 0x%02X)" % code)
    packet = build_packet(code)
    print("[CMD] %s 0x%02X -> %s:%d  packet=%d bytes" %
          (ALLOWED[code], code, args.host, args.port, len(packet)))
    print("[CMD] hex(first 24): " + packet[:24].hex(" "))
    if args.dry_run:
        print("[CMD] DRY-RUN: nothing was sent")
        return 0
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.sendto(packet, (args.host, args.port))
    finally:
        sock.close()
    print("[CMD] sent")
    return 0


if __name__ == "__main__":
    sys.exit(main())
