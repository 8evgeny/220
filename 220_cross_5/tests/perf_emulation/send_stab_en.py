#!/usr/bin/env python3
"""Send STAB_EN (code 0x21, PAYLOAD[0]=1) to a running qgst-goen220 daemon.

This is a *stabilization-only* command. It never sends any motion command
(AUTOTUNE / SETPOS / SET_SPEED / PARK / angles are never used here).

Usage (on the board or from any host that can reach it):

    python3 send_stab_en.py                 # TCP 127.0.0.1:52517
    python3 send_stab_en.py 192.168.1.95    # TCP to a remote board

Packet layout (516 bytes, Telemetry::udp_command_pack):

    [0:2]   pkt_preambule   = 0
    [2:4]   service_pkt_flag= 0x0100
    [4]     CMD             = 0
    [5]     STATUS          = 0
    [6:8]   SRC             = 0
    [8:10]  DST             = 0x0103   (GSP motor)
    [10:12] WORD_COUNT      = 1
    [12:14] CODE            = 0x21     (STAB_EN)
    [14:16] SUPP            = 0
    [16:28] PAYLOAD[12]     = PAYLOAD[0] = 1 (STAB_ON)
    [28:516] RESERVE[488]   = 0

Expected log lines after a successful send:

    qint32 CMD_Parser::proc_STAB_EN()
    STAB EN:  "STAB_ON"
    virtual void Calculator::setMode(...) Stabilization ...
"""

import socket
import struct
import sys

CMD_PACKET_SIZE = 516
STAB_EN = 0x21
STAB_ON = 0x01
GSP_MOTOR_DST = 0x0103


def build_packet(enable: bool = True, dst: int = GSP_MOTOR_DST) -> bytes:
    pkt = bytearray(CMD_PACKET_SIZE)
    struct.pack_into("<H", pkt, 0, 0)           # pkt_preambule
    struct.pack_into("<H", pkt, 2, 0x0100)      # service_pkt_flag
    pkt[4] = 0                                  # CMD
    pkt[5] = 0                                  # STATUS
    struct.pack_into("<H", pkt, 6, 0)           # SRC
    struct.pack_into("<H", pkt, 8, dst)         # DST
    struct.pack_into("<H", pkt, 10, 1)          # WORD_COUNT
    struct.pack_into("<H", pkt, 12, STAB_EN)    # CODE
    struct.pack_into("<H", pkt, 14, 0)          # SUPP
    pkt[16] = STAB_ON if enable else 0x00       # PAYLOAD[0]
    return bytes(pkt)


def main() -> int:
    host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 52517  # Network.CtrlAutoCalibPort
    pkt = build_packet()
    with socket.create_connection((host, port), timeout=5) as sock:
        sock.sendall(pkt)
        sock.settimeout(1)
        try:
            reply = sock.recv(4096)
        except socket.timeout:
            reply = b""
    print(f"sent {len(pkt)}-byte STAB_EN packet to {host}:{port} "
          f"(code=0x{STAB_EN:02x}, payload[0]={STAB_ON}); "
          f"reply_len={len(reply)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
