# Isolated Programmable USB Hub

Hardware design, STM32F103C6T6A bootloader, and switch-control firmware for a 6-port isolated programmable USB hub.

## Layout

- `bootloader/` — Resident STM32F103 bootloader (`0x08000000..0x080003FF`) for USB staged firmware updates.
- `firmware/` — STM32F103C6T6A USB CDC ACM (`0483:5740`) switch-control firmware, LPW5209 staggered startup, and updater (`firmware/tools/update.py`).
- `hardware/` — Altium source (`Altium.zip`), Gerber package (`Gerber.zip`), and netlist (`Netlist.asc`).
- `docs/hardware-test-facts.md` — Bench bring-up and power-transient notes.

## Host CLI

For daily host control, use the standalone CLI repository: [`isolated-usb-hub-cli`](https://github.com/LHX369963/isolated-usb-hub-cli).

## Quick Build

```bash
make -C bootloader
make -C firmware
python3 firmware/tools/update.py firmware/build/usb_switch.bin
```
