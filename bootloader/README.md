# Minimal single-image staging bootloader

The application is compiled once and always executes from the same address.
The second flash area is only a temporary update buffer; it is never jumped to.

```text
0x08000000..0x080003FF  bootloader (1 KiB)
0x08000400..0x08003FFF  application area (15 KiB, fixed execution address)
0x08004000..0x08007BFF  staging image (15 KiB, non-executable)
0x08007C00..0x08007FFF  update metadata (1 KiB)
```

The bootloader validates the staged image with the vector table and CRC-32.
When metadata is marked pending, it erases the fixed application area, copies
staging to the application area, verifies the copy, commits the metadata, and
jumps to the application. If power is lost during the copy, the staged image
remains available and the next reset retries it. The bootloader is 996 bytes,
leaving about 28 bytes in its 1 KiB region.

The bootloader contains no USB stack. The running USB CDC application performs
the transfer to staging and then requests a reset, so normal updates do not
need ST-Link.

## Initial installation or recovery

The first installation requires SWD because the bootloader must exist before
the application can update itself:

```bash
P=/home/harry/st/stm32cubeclt_1.22.0/STM32CubeProgrammer/bin/STM32_Programmer_CLI
$P -c port=SWD mode=UR freq=100 reset=HWrst \
  -w bootloader/build/bootloader.bin 0x08000000 -v
$P -c port=SWD mode=UR freq=100 reset=HWrst \
  -w firmware/build/usb_switch.bin 0x08000400 -v -rst
```

ST-Link is also the recovery path if the application and staging area are both
invalid.

## Build

```bash
make -C bootloader
make -C firmware
```

## Routine update without ST-Link

With the board enumerated as `/dev/ttyACM0`:

```bash
python firmware/tools/update.py firmware/build/usb_switch.bin
```

The tool writes the complete image to staging, checks the device CRC, and sends
`REBOOT`. The bootloader then performs the copy automatically.

Because this board uses a fixed external USB D+ pull-up, the host may retain
the old CDC instance across the reset. If `/dev/ttyACM0` does not answer after
an update, unplug/replug USB1 once; this does not require ST-Link.
