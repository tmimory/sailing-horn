# sailing-horn

A Raspberry Pi Pico 2 controlled horn for the start and stop patterns used in sailing races.

> **Status:** early — hardware design is settled, firmware and configuration app are not yet written.

## Overview

A Pico 2 (RP2350) drives a horn through a relay and runs the timed audible signal patterns used to
start sailing races. A race officer operates it with four panel-mounted, illuminated 24mm buttons,
and configures the signal patterns from a companion app rather than by editing or re-flashing code.

## Controls

| Button | Behavior |
|--------|----------|
| **Hard stop** | Silences the horn and cancels any running sequence, for as long as it is held. Takes precedence over everything else. |
| **Horn** | Sounds the horn for as long as it is held, and aborts a running sequence. |
| **5-minute sequence** | Starts the 5-minute race start sequence. |
| **3-minute sequence** | Starts the 3-minute race start sequence. |

The hard-stop and horn buttons are permanently lit from their own 5V rail. The two sequence buttons
have firmware-controlled LEDs that show an active pattern while their sequence is running.

## Hardware

- Raspberry Pi Pico 2 (RP2350), powered at 5V over micro-USB
- Relay module switching the horn, driven active high
- Four illuminated 24mm panel-mount pushbuttons (M24×P2 thread, 27.6mm cap)

### Pinout

| GP | Physical pin | Connection |
|----|--------------|------------|
| GP2  | 4  | 3-minute button LED (high = illuminated) |
| GP4  | 6  | 5-minute button LED (high = illuminated) |
| GP6  | 9  | 3-minute button input (active low, internal pull-up) |
| GP8  | 11 | 5-minute button input (active low, internal pull-up) |
| GP10 | 14 | Horn button input (active low, internal pull-up) |
| GP12 | 16 | Hard-stop button input (active low, internal pull-up) |
| GP20 | 26 | Horn relay control (high = horn on) |

Button inputs are debounced in firmware.

## Firmware

Built with the [Raspberry Pi Pico C/C++ SDK](https://github.com/raspberrypi/pico-sdk) and flashed as
a `.uf2` over BOOTSEL. Build instructions will be added with the first code.

Signal patterns are stored as data in flash, not compiled into the program, so they can be changed
without rebuilding. The firmware falls back to built-in defaults if the stored configuration is
missing or invalid, so the device always comes up usable.

## Configuration app

A companion app for editing the signal sequences visually — no toolchain and no re-flashing:

1. Connect the horn controller over USB.
2. The app discovers it and reads back the sequences currently on the device.
3. Edit the sequence as a timeline of horn blasts, in a block or table view.
4. One button deploys the changes to the device.

Hard stop is deliberately not configurable and always stops the horn.

The app is built with Electron and React, using the Web Serial API to talk to the controller. It is
distributed directly rather than through the App Store; unsigned builds are fine when copied across
by USB stick or `scp`.

## License

MIT — see [LICENSE](LICENSE).
