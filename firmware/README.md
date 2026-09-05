# firmware

Raspberry Pi Pico C/C++ SDK firmware for the sailing-horn controller, targeting a Pico 2 (RP2350).

## Prerequisites

- CMake 3.13+ and the `arm-none-eabi` GCC toolchain
- The [Pico SDK](https://github.com/raspberrypi/pico-sdk) checked out somewhere, with
  `PICO_SDK_PATH` pointing at it

On macOS:

```sh
brew install cmake
brew install --cask gcc-arm-embedded
git clone --recurse-submodules https://github.com/raspberrypi/pico-sdk ~/pico-sdk
export PICO_SDK_PATH=~/pico-sdk
```

Alternatively, let CMake fetch the SDK itself with `-DPICO_SDK_FETCH_FROM_GIT=ON`.

## Build

```sh
cmake -B build -S .
cmake --build build
```

Produces `build/sailing_horn.uf2`.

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
