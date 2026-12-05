#!/usr/bin/env python3
"""Observe STM32 telemetry and optionally verify a CAN diagnostic round trip."""
import argparse
import os
import select
import socket
import struct
import time

FRAME = struct.Struct("=IB3x8s")
CAN_EFF_RTR_ERR = 0xE0000000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--interface", default="can0")
    parser.add_argument("--seconds", type=float, default=5.0)
    parser.add_argument("--ping", action="store_true", help="send one diagnostic request")
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error("--seconds must be positive")
    sock = socket.socket(socket.PF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
    sock.bind((args.interface,))
    challenge = os.urandom(8)
    if args.ping:
        sock.send(FRAME.pack(0x7E1, 8, challenge))
        print("request:", challenge.hex(), flush=True)
    telemetry_count = 0
    reply_ok = False
    deadline = time.monotonic() + args.seconds
    while time.monotonic() < deadline:
        ready, _, _ = select.select([sock], [], [], max(0, deadline - time.monotonic()))
        if not ready:
            break
        frame = sock.recv(FRAME.size)
        if len(frame) != FRAME.size:
            continue
        can_id, dlc, data = FRAME.unpack(frame)
        if can_id & CAN_EFF_RTR_ERR or dlc != 8:
            continue
        if can_id == 0x101:
            adc = int.from_bytes(data[2:4], "little")
            telemetry_count += 1
            print("telemetry seq={} adc={}".format(data[7], "invalid" if adc == 0xFFFF else adc), flush=True)
        elif can_id == 0x7E2 and args.ping and data == challenge:
            reply_ok = True
            print("diagnostic reply matched:", data.hex(), flush=True)
    print("received {} telemetry frames; diagnostic reply {}".format(
        telemetry_count, "matched" if reply_ok else "not requested" if not args.ping else "missing"))
    return 0 if telemetry_count and (reply_ok or not args.ping) else 1


if __name__ == "__main__":
    raise SystemExit(main())
