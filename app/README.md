# app

The sequence configuration app for the sailing-horn controller. Electron + React, talking to the
device over the Web Serial API.

Intended users are race officers, not developers: plug the controller in, open the app, it discovers
the device and reads back what is configured, edit the sequence as a timeline and table, press one
button to deploy.

## Develop

```sh
npm install
npm run dev
```

`npm run dev` opens the app with hot reload. `npm run typecheck` runs both TypeScript projects (main
and renderer); `npm run build` runs the typecheck and then bundles into `out/`.

Both `npm run dev` and `npm start` first run Electron's `install-electron` command. Electron 44
downloads its executable on first use, but electron-vite checks for it before that download can
run. The launch scripts ensure it is installed, avoiding `Error: Electron uninstall` on a fresh
checkout. The first launch needs internet access; subsequent launches reuse the installed binary.

## Package

```sh
npm run dist:mac
```

Produces an unsigned `.dmg` and `.zip` in `dist/`. See the comments in `electron-builder.yml` for
why the build is unsigned and unsandboxed.

## Why Electron, and what follows from it

Electron bundles Chromium, so `navigator.serial` is available with no native serial module and no
Rust bridge. Tauri on macOS uses WKWebView, which has no Web Serial.

Two consequences worth keeping:

- **Web Serial, not the `serialport` npm package.** Keeping the serial layer to `navigator.serial`
  means the renderer also runs as a plain page in Chrome, so a no-install browser fallback stays
  available for free. Don't introduce a Node-only serial dependency without a deliberate reason.
- **The main process must register a `select-serial-port` handler.** Without it `requestPort()`
  never resolves and the picker silently hangs. See `src/main/index.ts`, which also filters the
  candidates to Raspberry Pi's USB vendor id.

## Layout

| Path | Responsibility |
|------|----------------|
| `src/main/index.ts` | Window, serial port picker, serial permissions |
| `src/preload/index.ts` | Deliberately tiny — the device is reached from the renderer |
| `src/shared/protocol.ts` | Wire protocol: types, packing, CRC, validation, parse/serialise |
| `src/renderer/src/serial/transport.ts` | Line-oriented Web Serial transport with queued requests |
| `src/renderer/src/serial/device.ts` | Command layer: identify, read, deploy, test |
| `src/renderer/src/components/` | Timeline, blast table, horn-button settings |

## The CRC contract

`CONFIG COMMIT` carries a CRC-32 of the packed configuration, and the device rejects the write
unless its own staged image produces the same value. That makes `packConfig()` in
`src/shared/protocol.ts` a byte-for-byte mirror of `config_t` in `firmware/src/config.h` — if you
change one, change the other, or every deploy will fail with `ERR crc`.

`firmware/test/run.sh` checks the two agree without needing a board.

## Talking to the device by hand

The protocol is plain text (see [`../protocol/PROTOCOL.md`](../protocol/PROTOCOL.md)), so a serial
terminal is a complete fallback if the app is unavailable:

```sh
screen /dev/tty.usbmodem* 115200
```
