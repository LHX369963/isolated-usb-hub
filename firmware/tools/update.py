#!/usr/bin/env python3
"""Update the single application image through USB CDC.

The running application writes the image to the non-executable staging area.
After reset, the resident bootloader verifies it and copies it to the fixed
application address. The staging area is not an alternate executable image.
"""
import argparse
import struct
import time
import zlib

import serial


def frame(cmd, payload=b""):
    return b"UP" + bytes([cmd]) + struct.pack("<H", len(payload)) + payload


def ack(ser, cmd):
    data = ser.read(3)
    if len(data) != 3 or data[0] != 0xAC or data[1] != cmd:
        raise RuntimeError(f"bad ACK: {data.hex()}")
    if data[2] != 0:
        raise RuntimeError(f"device rejected command {cmd}: status {data[2]}")


def send(ser, cmd, payload=b""):
    ser.write(frame(cmd, payload))
    ser.flush()
    ack(ser, cmd)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image", help="single image linked for 0x08000400")
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=115200)
    args = ap.parse_args()
    image = open(args.image, "rb").read()
    crc = zlib.crc32(image) & 0xFFFFFFFF
    with serial.Serial(args.port, args.baud, timeout=2) as ser:
        time.sleep(0.1)
        ser.reset_input_buffer()
        # BEGIN is length + CRC only; the device always stages in the
        # non-executable second area.
        send(ser, 1, struct.pack("<II", len(image), crc))
        for offset in range(0, len(image), 48):
            chunk = image[offset:offset + 48]
            send(ser, 2, struct.pack("<IH", offset, len(chunk)) + chunk)
            if (offset & 0x3FF) == 0:
                print(f"{offset}/{len(image)}")
        send(ser, 3)
        ser.write(b"REBOOT\r\n")
        ser.flush()
        deadline = time.monotonic() + 1.0
        response = b""
        while time.monotonic() < deadline and b"OK REBOOT" not in response:
            response += ser.read(64)
    print(f"uploaded {len(image)} bytes to staging, crc=0x{crc:08X}")
    print("reboot requested; bootloader will copy the image to the application area")


if __name__ == "__main__":
    main()
