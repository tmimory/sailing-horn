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
| `src/leds.c` | The four button LEDs |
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

## Default schedules

The three-minute default in `config_load_defaults()` (`src/config.c`) uses the following horn
signals. All offsets are measured from the moment the sequence starts; the race starts at 180 s.

| Time remaining | Offset from sequence start | Horn signal |
|----------------|----------------------------|-------------|
| 3 minutes (warning) | 0 s | One 1 s blast |
| 2 minutes (preparatory) | 60 s | One 1 s blast |
| 1 minute | 120 s | One 3 s blast |
| 30 seconds | 150, 151, 152 s | Three 500 ms blasts |
| 20 seconds | 160, 161 s | Two 500 ms blasts |
| 10 seconds | 170 s | One 500 ms blast |
| 5, 4, 3, 2, 1 seconds | 175, 176, 177, 178, 179 s | One 500 ms blast each |
| Start | 180 s | One 1 s blast |

Short blasts start one second apart, leaving 500 ms of silence between blasts. The minute-signal
and start-blast lengths retain their existing values. The sequence finishes when the start blast
ends, at 181 s.

The **5 Minute** button retains its name but uses the confirmed **4:10 countdown** below.
Long horns last 1 s and short horns last 250 ms. Waits are measured between the starts of
signal groups, so blast durations do not shift the countdown.

| Offset from sequence start | Horn signal |
|----------------------------|-------------|
| 0, 1, 2, 3, 4 s | Five short horns |
| 60, 62, 64 s | Three long horns |
| 120, 122 s | Two long horns |
| 150, 152 s | One long horn, then one short horn |
| 180 s | One long horn |
| 210, 211, 212 s | Three short horns |
| 230, 231 s | Two short horns |
| 240 s | One short horn |
| 245, 246, 247, 248, 249 s | Five short horns, one per second until start |
| 250 s (start) | One long horn |

Within groups, short horns start one second apart (750 ms of silence), and long horns
start two seconds apart (1 s of silence). The short horn in the mixed group starts two
seconds after the long horn. The final five short horns count down 5, 4, 3, 2, 1;
the long start horn sounds at 0 (250 s). The runner finishes when that horn ends at 251 s.

Updating built-in defaults does not overwrite a valid configuration already stored in flash.
