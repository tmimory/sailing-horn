# sailing-horn wire protocol

Version `1`. Transport: **USB CDC** (virtual serial). Line based, ASCII, human typable so a plain
serial terminal is a working fallback when the configuration app is unavailable.

Both `firmware/src/protocol.c` and `app/src/shared/protocol.ts` implement this file. Change them
together.

## Framing

- Host sends one **command** per line, terminated by `\n` (a trailing `\r` is ignored).
- Lines are at most **160 bytes** including the terminator. Longer lines are discarded and answered
  with `ERR toolong`.
- Commands and keywords are **case insensitive**; identifiers and quoted strings are not.
- Double quotes suppress the token delimiter and are stripped from the value, anywhere in a token —
  `name="5 Minute"` is one token whose value is `5 Minute`. There is no escape syntax, so a value
  cannot itself contain a double quote.
- The device never sends unsolicited output. Every command produces exactly one response, which is
  zero or more **data lines** beginning with `+ `, then exactly one **terminator** line:
  - `OK` or `OK <key>=<value> ...` — success
  - `ERR <code> <human readable message>` — failure

A host resynchronises by sending an empty line (answered `OK`) and discarding input until a
terminator arrives.

### Error codes

| Code | Meaning |
|------|---------|
| `syntax` | Unparseable command or argument |
| `unknown` | Unrecognised command |
| `toolong` | Line exceeded the length limit |
| `range` | A value was outside its permitted range |
| `nostage` | A `CONFIG SET`/`BLAST`/`COMMIT` arrived without `CONFIG BEGIN` |
| `full` | Staging buffer capacity exceeded |
| `crc` | CRC supplied with `CONFIG COMMIT` did not match the staged image |
| `verify` | Flash read-back after write did not match what was written |
| `busy` | Refused because a sequence is running |
| `schema` | Unsupported schema version |

## Commands

### `IDENT`

Identifies the device. This is how the app confirms a serial port is a horn controller.

```
IDENT
+ device=sailing-horn
+ fw=0.1.0
+ proto=1
+ schema=1
+ id=E66038B7134C2E30
+ source=flash
OK
```

`source` is `flash` when the active configuration was loaded from the reserved sector, or
`defaults` when the stored copy was absent, corrupt, or written by a newer schema version.

### `STATUS`

```
STATUS
+ horn=0
+ stop=0
+ sequence=none
OK
```

While a sequence runs, `sequence=<id> elapsed_ms=<n>`.

### `CONFIG GET`

Emits the active configuration in exactly the record syntax that `CONFIG` writes accept, so the
output of a `GET` can be replayed verbatim as a write.

```
CONFIG GET
+ schema 1
+ horn mode=while_held abort=1 fixed_ms=0 max_ms=0
+ seq 5min name="5 Minute" led=blink,1000,50
+ blast 5min 0 1000
+ blast 5min 60000 1000
+ seq 3min name="3 Minute" led=blink,500,50
+ blast 3min 0 1000
OK crc=1A2B3C4D
```

`crc` is the CRC-32 (IEEE 802.3, reflected, init `0xFFFFFFFF`, final xor `0xFFFFFFFF`) of the packed
binary configuration payload — the same value `CONFIG COMMIT` expects.

### Writing a configuration

Writes are staged in RAM and only become active on a successful `CONFIG COMMIT`. A disconnect,
reset, or error part way through leaves the previously active configuration untouched.

```
CONFIG BEGIN                                     -> OK
CONFIG SCHEMA 1                                  -> OK
CONFIG HORN mode=while_held abort=1 fixed_ms=0 max_ms=0  -> OK
CONFIG SEQ 5min name="5 Minute" led=blink,1000,50 -> OK
CONFIG BLAST 5min 0 1000                         -> OK
CONFIG BLAST 5min 60000 1000                     -> OK
CONFIG SEQ 3min name="3 Minute" led=blink,500,50  -> OK
CONFIG BLAST 3min 0 1000                         -> OK
CONFIG COMMIT 1A2B3C4D                           -> OK crc=1A2B3C4D
```

- `CONFIG BEGIN` clears the staging buffer and seeds it from the built-in defaults, so a write only
  needs to send what it wants to change.
- `CONFIG SEQ` resets that sequence's blast list; `CONFIG BLAST` appends to whichever sequence was
  most recently named.
- `CONFIG COMMIT <crc8hex>` validates the staged image, compares its CRC to the supplied value,
  erases and programs the reserved sector, **reads it back and re-verifies**, and only then swaps
  the active configuration. Any failure answers `ERR` and discards the staging buffer.
- `CONFIG ABORT` discards the staging buffer.
- `CONFIG DEFAULTS` stages the built-in defaults; still requires a `CONFIG COMMIT`.

Writes are refused with `ERR busy` while a sequence is running.

### Field reference

| Record | Field | Values |
|--------|-------|--------|
| `horn` | `mode` | `while_held`, `toggle`, `fixed` |
| | `abort` | `0`/`1` — whether the horn button aborts a running sequence |
| | `fixed_ms` | blast length for `mode=fixed` |
| | `max_ms` | safety cap on a single manual blast; `0` = uncapped |
| `seq` | id | `5min` or `3min` |
| | `name` | quoted, up to 23 characters |
| | `led` | `<pattern>,<period_ms>,<duty_pct>`; pattern is `off`, `solid`, `blink`, or `pulse` |
| `blast` | `at_ms` | offset from the single sequence-start timestamp |
| | `len_ms` | blast duration, 1..30000 |

Blasts must be sorted by `at_ms` and must not overlap. At most **32** blasts per sequence.

### `RUN <5min|3min>` / `STOP`

Starts or aborts a sequence, for the app's test button. The hard-stop button overrides both, as it
overrides everything — there is no protocol command that can sound the horn past it.

## Device identification

USB VID `0x2E8A` (Raspberry Pi) with the product string `Sailing Horn Controller`. The app filters
the serial port picker by VID and confirms with `IDENT`, since the CDC PID is not unique to this
project.
