# sailing-horn

A Raspberry Pi Pico 2 controlled horn for the start and stop patterns used in sailing races.

> **Status:** early — hardware design is settled; the firmware and configuration app are scaffolded
> and build, but have not yet run on real hardware.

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

All four buttons have firmware-controlled LEDs. Each sequence button shows an active pattern while
its own sequence runs. The horn button's LED follows the relay, so it also lights during a sequence's
blasts. The hard-stop LED is lit whenever there is something to stop — a sequence running, or the
button held.

## Hardware

- Raspberry Pi Pico 2 (RP2350), powered at 5V over micro-USB
- Relay module switching the horn, driven active high
- Four illuminated 24mm panel-mount pushbuttons (M24×P2 thread, 27.6mm cap)

### Pinout

| GP | Physical pin | Connection |
|----|--------------|------------|
| GP2  | 4  | 3-minute button LED (high = illuminated) |
| GP3  | 5  | Horn button LED (high = illuminated) |
| GP4  | 6  | 5-minute button LED (high = illuminated) |
| GP5  | 7  | Hard-stop button LED (high = illuminated) |
| GP6  | 9  | 3-minute button input (active low, internal pull-up) |
| GP8  | 11 | 5-minute button input (active low, internal pull-up) |
| GP10 | 14 | Horn button input (active low, internal pull-up) |
| GP12 | 16 | Hard-stop button input (active low, internal pull-up) |
| GP20 | 26 | Horn relay control (high = horn on) |

Button inputs are debounced in firmware. The LED pins are driven at 8mA rather than the 4mA reset
default, to cover a ~5-10mA lamp.

## Firmware

Built with the [Raspberry Pi Pico C/C++ SDK](https://github.com/raspberrypi/pico-sdk) and flashed as
a `.uf2` over BOOTSEL:

```sh
export PICO_SDK_PATH=~/pico-sdk
cmake -B firmware/build -S firmware
cmake --build firmware/build
```

Then hold **BOOTSEL** while plugging the board in and drag `firmware/build/sailing_horn.uf2` onto
the volume that appears. There are host tests that need neither the SDK nor a board:

```sh
firmware/test/run.sh
```

Signal patterns are stored as data in flash, not compiled into the program, so they can be changed
without rebuilding. The firmware falls back to built-in defaults if the stored configuration is
missing or invalid, so the device always comes up usable.

The three-minute default includes signals at 3, 2, and 1 minute remaining; three short blasts
starting at 30 seconds; two starting at 20 seconds; one at 10 seconds; one each at 5, 4, 3, 2,
and 1 second; and the start signal. See [default schedules](firmware/README.md#default-schedules)
for blast durations and spacing.

The **5 Minute** button uses the confirmed 4:10 countdown: five short horns, then groups of
three long, two long, one long plus one short, one long, three short, two short, one short,
and five final short horns at one-second intervals, followed by a long horn at the start.
Long horns last 1 s; short horns last 250 ms. See the default schedules above for exact offsets.

See [`firmware/README.md`](firmware/README.md) for the layout and the design rules worth preserving.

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

```sh
cd app
npm install
npm run dev
```

See [`app/README.md`](app/README.md). The device protocol is plain line-based text
([`protocol/PROTOCOL.md`](protocol/PROTOCOL.md)), so a serial terminal works as a fallback if the
app is unavailable.

## License

MIT — see [LICENSE](LICENSE).
