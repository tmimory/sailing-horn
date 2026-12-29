# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project status

**Scaffolded, never run on hardware.** Both components exist and build, but no firmware image has
been flashed to a Pico and the app has never talked to a real device. Treat the on-device behavior
as unverified.

Three top-level directories:

- `firmware/` — **Raspberry Pi Pico C/C++ SDK** on a Pico 2 (RP2350). Standard
  `pico_sdk_import.cmake` + CMake layout, out-of-tree `build/`, deployed by dragging the resulting
  `.uf2` onto the BOOTSEL volume.
- `app/` — the **Electron + React** sequence configuration app.
- `protocol/PROTOCOL.md` — the wire protocol, which both of the above implement.

### Commands

Firmware (needs `PICO_SDK_PATH` and the `arm-none-eabi` toolchain):

```sh
cmake -B firmware/build -S firmware
cmake --build firmware/build          # -> firmware/build/sailing_horn.uf2
```

Firmware host tests — **no SDK and no board required**, the SDK headers are stubbed in
`firmware/test/stubs/`:

```sh
firmware/test/run.sh
```

It compiles every source under `-Wall -Wextra -Werror` and drives the real `protocol.c` through a
full config round trip. Run it after touching anything in `firmware/src/`.

App:

```sh
cd app
npm install
npm run dev        # hot-reloading Electron window
npm run typecheck  # both TS projects: main/preload/shared, and renderer/shared
npm run build      # typecheck, then bundle to out/
npm run dist:mac   # unsigned .dmg + .zip in dist/
```

### The CRC contract between the two

`CONFIG COMMIT` carries a CRC-32 of the packed configuration, and the device refuses the write
unless its own staged image hashes identically. So `packConfig()` in `app/src/shared/protocol.ts`
is a byte-for-byte mirror of `config_t` in `firmware/src/config.h`, explicit padding fields
included. **Change one and you must change the other**, or every deploy fails with `ERR crc`.
`firmware/test/run.sh` pins the expected value.

The parser is shared in spirit too: `CONFIG GET` emits exactly the syntax the write commands
accept, so a GET can be replayed verbatim as a write. The host test asserts that round trip.

## Hardware

Power is 5V over the Pico's micro-USB connector. The horn is switched by an external relay module.
Everything uses conventional Pico wiring — no inverted or high-impedance tricks.

| GP | Pin | Function | Convention |
|----|-----|----------|------------|
| GP2  | 4  | 3-minute sequence button LED | Active high — drive high to illuminate |
| GP3  | 5  | Horn-while-held button LED | Active high — drive high to illuminate |
| GP4  | 6  | 5-minute sequence button LED | Active high — drive high to illuminate |
| GP5  | 7  | Hard-stop button LED | Active high — drive high to illuminate |
| GP6  | 9  | 3-minute sequence button input | Active low, internal pull-up (`gpio_pull_up`) |
| GP8  | 11 | 5-minute sequence button input | Active low, internal pull-up |
| GP10 | 14 | Horn-while-held button input | Active low, internal pull-up |
| GP12 | 16 | Hard-stop button input | Active low, internal pull-up |
| GP20 | 26 | Horn relay control | Active high — high = horn sounding |

- All four buttons have firmware-controlled LEDs. The horn-while-held and hard-stop lamps were
  originally wired to their own 5V rail with no GPIO; a hardware revision moved them onto GP3 and
  GP5, so nothing about their illumination is outside firmware control any more.
- The LED pins are set to **8mA drive** (`GPIO_DRIVE_STRENGTH_8MA`) rather than the 4mA reset
  default, which is marginal for a ~5-10mA lamp.
- An open or broken input wire reads as *not pressed*. That matters most for hard stop: a failed
  hard-stop connection fails silently rather than failing safe, so treat it as a known limitation
  when reasoning about the safety story.

## Behavior

Four operator buttons:

1. **Horn while held** (GP10) — horn sounds for exactly as long as the button is held. Pressing it
   also **aborts any running sequence**.
2. **Hard stop** (GP12) — silences the horn and cancels everything, for as long as it is held.
3. **5-minute sequence** (GP8) — runs the 5-minute start sequence.
4. **3-minute sequence** (GP6) — runs the 3-minute start sequence.

Precedence is absolute and must be enforced in one place: **hard stop overrides everything**. Route
every horn decision through a single function that computes the relay state, with hard stop checked
first, so no future code path can sound the horn around it. Hard stop is the one behavior that is
**never configurable**.

LED behavior:

- **Sequence LEDs** — while a sequence runs, its button's LED shows its configured active pattern;
  the other sequence LED is off.
- **Horn-while-held LED** — mirrors the relay, so it also lights during a sequence's blasts.
- **Hard-stop LED** — lit whenever a sequence is running or the button is held, otherwise off. Like
  the hard stop itself, this is **never configurable**.

All four inputs need **digital debouncing** — a shared debounce routine over a periodic sample, not
per-button `sleep_ms()` delays, which would stall sequence timing.

Sequence timing must be scheduled from a **single sequence-start timestamp** (absolute offsets), not
by accumulating sleeps — otherwise blast duration and loop overhead drift the schedule, and in racing
the signal times are authoritative.

## Configuration app

The intended users are race officers, not developers. The design target is: **plug the device in,
open the app, it discovers the device and reads back what is currently configured, the sequence is
shown as an editable visual timeline / block or table view, and one button deploys the changes.**
No toolchain, no re-flashing, no text file editing to change a sequence.

That drives the firmware design:

- Sequences are **data, not control flow** — per sequence, a list of `(offset_ms_from_start,
  blast_length_ms)` entries plus the LED pattern, interpreted by one generic sequence runner. Adding
  or moving a blast must never require touching the runner.
- Configurable: both sequences, and the horn-while-held button's behavior. **Not** configurable:
  hard stop, or either of the two non-sequence LEDs.
- Config lives in a **reserved flash sector**, versioned and CRC-checked, with the firmware falling
  back to built-in defaults when it is absent, corrupt, or written by a newer schema version. The
  device must always come up usable.
- The device talks to the app over **USB CDC** with a small request/response protocol —
  identify, read config, write config, plus an explicit commit/verify step so a half-written config
  is never left active. Keep it human-readable (line-based text/JSON) so a serial terminal works as
  a fallback when the app is unavailable.
- The app needs to pick this device out of the user's serial ports: give it a distinct USB
  product string and support an `IDENT`-style command.

### App platform: Electron (decided)

**Electron + React**, chosen over Tauri specifically because Electron bundles Chromium and therefore
has the **Web Serial API** (`navigator.serial`) built in — no native serial module and no Rust bridge
to hand-write. Tauri on macOS uses WKWebView, which has no Web Serial.

Consequences to hold on to:

- Talk to the device through `navigator.serial`, **not** the `serialport` npm package. Keeping the
  serial layer to Web Serial means the same UI code also runs as a plain page in Chrome, so a
  no-install browser fallback stays available for free. Don't introduce a Node-only serial dependency
  without a deliberate reason.
- Electron needs a `select-serial-port` handler registered on the session for `requestPort()` to
  resolve; without it the picker silently never returns. Filter to the device's USB VID/PID there.
- ~200MB bundles are fine — distribution is hand-delivery to one to three people, not the App Store.

Distribution and signing:

- **Not** App Store distributed, so the app is **not sandboxed** — serial access needs no
  `com.apple.security.device.serial` entitlement and no permission prompt. Do not add a sandbox.
- Unsigned builds are acceptable for this audience if delivered by USB stick or `scp`, which set no
  quarantine attribute. A *downloaded* unsigned build trips Gatekeeper and needs a per-app trip
  through System Settings → Privacy & Security. Developer ID signing + notarization ($99/yr) is the
  clean fix if that gets tiresome; nothing in the code depends on which path is taken.

Default schedules:

- The 3-minute default follows the requested signals at 3, 2, and 1 minute remaining, three short
  blasts starting at 30 seconds, two starting at 20 seconds, one at 10 seconds, one each at 5, 4,
  3, 2, and 1 second, and a final start signal. See `firmware/README.md` for durations and spacing.
- The 5-minute button retains its name but uses the user-confirmed 4:10 countdown. Long horns
  last 1 s and short horns last 250 ms. Waits are measured between signal-group starts, with
  five final short horns at 245–249 s and a long horn at the 250 s race start.
  See `firmware/README.md` for all offsets and within-group spacing.

## docs/

- `RP-008299-DS-3-pico-2-datasheet.pdf` — Pico 2 datasheet (pinout, power, GPIO drive limits).
- `RP-008302-DS-2-pico-2-product-brief.pdf` — Pico 2 product brief.
- `3432_diagram.jpg` — mechanical drawing of the operator pushbutton: 24mm threaded panel mount
  (M24×P2), 27.6mm cap, illuminated, with lamp terminals separate from the switch terminals.
- `81OZbOk07HL._SL1500_.jpg` — product photo. Despite the `.jpg` extension this file is **AVIF**; tools
  that trust the extension will fail to open it.

## Conventions

`.gitignore` covers `.DS_Store`, the CMake `build/` directory, and app build output. The hardware
PDFs in `docs/` are committed deliberately so a fresh clone has the references this file cites.
