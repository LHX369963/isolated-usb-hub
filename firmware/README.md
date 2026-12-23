# Isolated USB Hub Switch Firmware

Firmware for the STM32F103C6T6A on the programmed isolated USB hub. It uses
STM32CubeF1 HAL + USB Device CDC and builds with GNU Arm Embedded GCC.

## Flash layout

There is one executable firmware image. It is always linked for and executed
from `0x08000400`:

```text
0x08000000..0x080003FF  resident bootloader
0x08000400..0x08003FFF  application execution area
0x08004000..0x08007BFF  temporary update staging area
0x08007C00..0x08007FFF  update metadata
```

The application never runs from the staging area. On update, it writes the
image there; after reset the bootloader verifies it and copies it to the fixed
application area. This keeps USB updates independent of ST-Link while
retaining a recoverable copy if power is removed during the transfer/copy.

## Hardware mapping

LPW5209 enable inputs are active high.

At power-up/reset all six enables start off, then are asserted one at a time
with a short non-blocking interval between ports.  This limits simultaneous
VBUS-capacitor inrush while preserving the transparent-hub default
(`STATE 0x3F`) after startup.  Any explicit `SET`, `ON`, `OFF`, or `ALL`
command cancels the remaining startup sequence and takes immediate control.

| Logical port | MCU pin | Net |
|---:|---|---|
| 1 | PB0 | SLAVE1_EN |
| 2 | PA7 | SLAVE2_EN |
| 3 | PA6 | SLAVE3_EN |
| 4 | PA5 | SLAVE4_EN |
| 5 | PA4 | SLAVE5_EN |
| 6 | PA3 | SLAVE6_EN |

The firmware uses 72 MHz (8 MHz HSE ×9) and the conventional 48 MHz USB clock
(PLL/1.5). The main loop stays active to keep SWD attach reliable.

## Build and first flash

```bash
make -C firmware
```

The output is `firmware/build/usb_switch.bin`, linked at `0x08000400`.
Install the bootloader first, then install the application at that address as
described in `bootloader/README.md`. Do not write the application binary at
`0x08000000`; that address is reserved for the bootloader.

## Update without ST-Link

```bash
python firmware/tools/update.py firmware/build/usb_switch.bin
```

The command has no target-area argument. It writes the image to the internal
staging area, verifies CRC-32, requests a reboot, and lets the bootloader copy the
image to the execution area. ST-Link is needed only for first installation or
recovery. Since the PCB has a fixed external D+ pull-up, unplug/replug USB1 if
the host keeps a stale CDC instance after reset.

## USB control protocol

The firmware enumerates as CDC ACM (`0483:5740`) named `Isolated Hub Switch
Control`. Baud rate is ignored.

Commands are ASCII lines:

```text
GET
SET 0x15
ON 1
OFF 1
ALL ON
ALL OFF
REBOOT
HELP
```

Bits 0..5 of `SET` correspond to ports 1..6. Replies use `STATE 0xNN` or
`ERR ...`. `REBOOT` is used by the update tool after a successful staged write.

Host examples:

```bash
python tools/hubctl.py status
python tools/hubctl.py on 1
python tools/hubctl.py set 0x15
python tools/hubctl.py all off
```

The ST VID/PID is retained for prototype testing. A product VID/PID should be
assigned before distribution.
