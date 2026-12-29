# firmware

Raspberry Pi Pico C/C++ SDK firmware for the sailing-horn controller, targeting a Pico 2 (RP2350).

## Prerequisites

Four things, none of which ship with macOS:

| Need | Why |
|------|-----|
| CMake 3.13+ | Build system |
| `arm-none-eabi` GCC | Cross-compiler for the RP2350 |
| [Pico SDK](https://github.com/raspberrypi/pico-sdk) **2.0 or newer** | RP2350 support landed in 2.0 |
| `picotool` | SDK 2.x uses it to produce the `.uf2` |

Xcode Command Line Tools (`xcode-select --install`) supplies `git` and the host compiler, and is
all the [host tests](#host-tests) need.

### With Homebrew

Install Homebrew first if it is not already there — see <https://brew.sh>.

```sh
brew install cmake ninja picotool
brew install --cask gcc-arm-embedded

git clone --branch 2.3.1 --recurse-submodules https://github.com/raspberrypi/pico-sdk ~/pico-sdk
export PICO_SDK_PATH=~/pico-sdk   # add to ~/.zshrc to make it stick
```

Installing `picotool` yourself is optional: if CMake cannot find one, the SDK fetches and builds it
during the first configure. Doing it up front makes that step predictable, and avoids a build that
fails on a missing `libusb` (`brew install libusb`).

### Without Homebrew

The **Raspberry Pi Pico** VS Code extension installs a self-contained toolchain — SDK, compiler,
CMake, Ninja, and picotool — under `~/.pico-sdk`, with no package manager and no `PATH` changes.
It is the least fiddly route if you only need this toolchain for this project.

Failing that, install [CMake](https://cmake.org/download/) and the
[Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (pick the
macOS AArch64 host, `arm-none-eabi` target) from their own installers, and clone the SDK as above.

### Letting CMake fetch the SDK

If you would rather not manage a checkout, drop `PICO_SDK_PATH` and configure with
`-DPICO_SDK_FETCH_FROM_GIT=ON`. It clones the SDK into the build tree, which means a fresh clone per
build directory.

## Build

```sh
cmake -B build -S .
cmake --build build
```

Produces `build/sailing_horn.uf2`. The first configure is slow — it may fetch and build picotool.

## Host tests

```sh
test/run.sh
```

Needs neither the SDK nor a board: the SDK headers are stubbed in `test/stubs/`, so this runs on a
machine with nothing but the Command Line Tools. It compiles every source under
`-Wall -Wextra -Werror` and drives the real `protocol.c` through a full configuration round trip.

## Flash

Hold **BOOTSEL** while plugging the Pico in, then drag `build/sailing_horn.uf2` onto the
`RP2350` volume that appears. The board reboots into the firmware on its own.

## Talking to it

The firmware presents a USB CDC serial port with the product string `Sailing Horn Controller`. The
protocol is line-based text — see [`../protocol/PROTOCOL.md`](../protocol/PROTOCOL.md). Any serial
terminal works:

```sh
screen /dev/tty.usbmodem* 115200
```

`IDENT` confirms you have the right port; `CONFIG GET` dumps the active configuration in the same
syntax the write commands accept.

## Layout

| File | Responsibility |
|------|----------------|
| `src/main.c` | 1 ms tick loop; nothing else sequences time |
| `src/board.h` | Pin map |
| `src/buttons.c` | Shared debounce integrator over the periodic sample |
| `src/horn.c` | **The only place the relay is driven.** Hard stop is checked first |
| `src/sequence.c` | Generic runner: interprets blast lists, never contains a schedule |
| `src/leds.c` | The two firmware-controlled sequence LEDs |
| `src/config.c` | Data model, built-in defaults, validation |
| `src/config_store.c` | Reserved flash sector: versioned, CRC-checked, verified read-back |
| `src/protocol.c` | USB CDC request/response protocol |
| `src/crc32.c` | CRC-32 used by both the flash record and the commit step |

## Design rules

Three invariants are worth preserving when changing this code:

1. **Hard stop overrides everything, in one place.** `horn_update()` in `src/horn.c` is the only
   function that writes `PIN_HORN_RELAY`, and it checks the hard-stop button before considering any
   other source. Do not drive the relay from anywhere else.
2. **Sequences are data.** A sequence is a list of `(at_ms, len_ms)` pairs plus an LED pattern.
   Adding or moving a blast is a configuration change, never an edit to `sequence.c`.
3. **Timing is absolute.** Every offset is measured from a single sequence-start timestamp. Nothing
   accumulates sleeps, so blast duration and loop overhead cannot drift the schedule.

### Known limitation

Inputs are active low with internal pull-ups, so an open or broken wire reads as *not pressed*. A
failed hard-stop connection therefore fails silently rather than failing safe. This is a property of
the wiring, not the firmware.

## Default schedules are placeholders

The blast schedules in `config_load_defaults()` (`src/config.c`) are **not confirmed** — they are a
plausible reading of RRS 26 and a 3-2-1 short-course start, present so the firmware, protocol, and
app carry real data end to end. Confirm the intended signals and replace them before the device is
used on the water. They are data, so nothing else has to change.
