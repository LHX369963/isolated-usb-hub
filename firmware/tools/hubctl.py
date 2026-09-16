#!/usr/bin/env python3
"""Control the six switched USB VBUS outputs over the firmware CDC port."""

import argparse
import sys
import time

import serial
from serial.tools import list_ports


VID = 0x0483
PID = 0x5740


def find_port() -> str:
    matches = [p.device for p in list_ports.comports() if p.vid == VID and p.pid == PID]
    if not matches:
        raise SystemExit("device not found (expected USB 0483:5740)")
    if len(matches) > 1:
        raise SystemExit("multiple devices found; use --port: " + ", ".join(matches))
    return matches[0]


def main() -> int:
    parser = argparse.ArgumentParser(description="isolated USB hub switch control")
    parser.add_argument("--port", help="CDC port, auto-detected when omitted")
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("status")
    p_set = sub.add_parser("set", help="set six-bit switch mask")
    p_set.add_argument("mask", type=lambda x: int(x, 0), choices=range(64))
    for action in ("on", "off"):
        p = sub.add_parser(action)
        p.add_argument("channel", type=int, choices=range(1, 7))
    p_all = sub.add_parser("all")
    p_all.add_argument("state", choices=("on", "off"))
    args = parser.parse_args()

    commands = {
        "status": "GET",
        "set": f"SET {getattr(args, 'mask', 0)}",
        "on": f"ON {getattr(args, 'channel', 1)}",
        "off": f"OFF {getattr(args, 'channel', 1)}",
        "all": f"ALL {getattr(args, 'state', 'off').upper()}",
    }
    port = args.port or find_port()
    with serial.Serial(port, 115200, timeout=0.5) as ser:
        time.sleep(0.05)
        ser.reset_input_buffer()
        ser.write((commands[args.action] + "\n").encode("ascii"))
        reply = ser.readline().decode("ascii", errors="replace").strip()
    if not reply:
        print("no reply", file=sys.stderr)
        return 1
    print(reply)
    return 0 if not reply.startswith("ERR") else 2


if __name__ == "__main__":
    raise SystemExit(main())
