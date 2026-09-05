/**
 * Wire protocol for the sailing-horn controller.
 *
 * This file is the app-side counterpart to `firmware/src/protocol.c` and
 * `firmware/src/config.h`. The specification both implement lives in
 * `protocol/PROTOCOL.md` — change all three together.
 */

export const PROTO_VERSION = 1
export const SCHEMA_VERSION = 1

export const SEQ_MAX_BLASTS = 32
/** `char name[24]` in the firmware, including the NUL. */
export const SEQ_NAME_MAX = 24
export const BLAST_LEN_MS_MAX = 30_000

export const SEQUENCE_IDS = ['5min', '3min'] as const
export type SequenceId = (typeof SEQUENCE_IDS)[number]

export const LED_PATTERNS = ['off', 'solid', 'blink', 'pulse'] as const
export type LedPattern = (typeof LED_PATTERNS)[number]

export const HORN_MODES = ['while_held', 'toggle', 'fixed'] as const
export type HornMode = (typeof HORN_MODES)[number]

export interface Blast {
  atMs: number
  lenMs: number
}

export interface SequenceConfig {
  id: SequenceId
  name: string
  ledPattern: LedPattern
  ledPeriodMs: number
  ledDutyPct: number
  blasts: Blast[]
}

export interface HornButtonConfig {
  mode: HornMode
  abortSequence: boolean
  fixedMs: number
  maxMs: number
}

export interface DeviceConfig {
  schemaVersion: number
  hornButton: HornButtonConfig
  sequences: Record<SequenceId, SequenceConfig>
}

export interface DeviceIdent {
  device: string
  fw: string
  proto: number
  schema: number
  id: string
  /** `flash` when the device booted its stored config, `defaults` otherwise. */
  source: 'flash' | 'defaults'
}

export interface DeviceStatus {
  horn: boolean
  stop: boolean
  sequence: SequenceId | null
  elapsedMs: number
}

// ---------------------------------------------------------------------------
// Packed binary layout
//
// The device CRCs the packed `config_t` from `firmware/src/config.h`, and
// CONFIG COMMIT will reject anything else. These offsets mirror that struct
// byte for byte; the explicit padding fields on the firmware side are what
// make the layout predictable enough to reproduce here.
// ---------------------------------------------------------------------------

const SEQ_OFF_NAME = 0
const SEQ_OFF_LED_PATTERN = 24
const SEQ_OFF_LED_DUTY = 25
const SEQ_OFF_LED_PERIOD = 28
const SEQ_OFF_BLAST_COUNT = 32
const SEQ_OFF_BLASTS = 36
const SEQ_SIZE = SEQ_OFF_BLASTS + SEQ_MAX_BLASTS * 8 // 292

const CFG_OFF_SCHEMA = 0
const CFG_OFF_HORN_MODE = 4
const CFG_OFF_HORN_ABORT = 5
const CFG_OFF_HORN_FIXED = 8
const CFG_OFF_HORN_MAX = 12
const CFG_OFF_SEQ = 16
export const CONFIG_PACKED_SIZE = CFG_OFF_SEQ + SEQUENCE_IDS.length * SEQ_SIZE // 600

/** Serialises a configuration into the exact bytes the firmware CRCs. */
export function packConfig(config: DeviceConfig): Uint8Array {
  const bytes = new Uint8Array(CONFIG_PACKED_SIZE)
  const view = new DataView(bytes.buffer)

  view.setUint32(CFG_OFF_SCHEMA, config.schemaVersion, true)
  view.setUint8(CFG_OFF_HORN_MODE, HORN_MODES.indexOf(config.hornButton.mode))
  view.setUint8(CFG_OFF_HORN_ABORT, config.hornButton.abortSequence ? 1 : 0)
  view.setUint32(CFG_OFF_HORN_FIXED, config.hornButton.fixedMs, true)
  view.setUint32(CFG_OFF_HORN_MAX, config.hornButton.maxMs, true)

  SEQUENCE_IDS.forEach((id, index) => {
    const seq = config.sequences[id]
    const base = CFG_OFF_SEQ + index * SEQ_SIZE

    // The firmware zeroes the whole name array before copying, so trailing
    // bytes are NUL and the CRC is reproducible.
    const name = new TextEncoder().encode(seq.name).slice(0, SEQ_NAME_MAX - 1)
    bytes.set(name, base + SEQ_OFF_NAME)

    view.setUint8(base + SEQ_OFF_LED_PATTERN, LED_PATTERNS.indexOf(seq.ledPattern))
    view.setUint8(base + SEQ_OFF_LED_DUTY, seq.ledDutyPct)
    view.setUint32(base + SEQ_OFF_LED_PERIOD, seq.ledPeriodMs, true)
    view.setUint32(base + SEQ_OFF_BLAST_COUNT, seq.blasts.length, true)

    seq.blasts.forEach((blast, i) => {
      const at = base + SEQ_OFF_BLASTS + i * 8
      view.setUint32(at, blast.atMs, true)
      view.setUint32(at + 4, blast.lenMs, true)
    })
    // Blasts past blast_count stay zero, matching the firmware's staging buffer.
  })

  return bytes
}

/** CRC-32 (IEEE 802.3), matching `firmware/src/crc32.c`. */
export function crc32(data: Uint8Array): number {
  let crc = 0xffffffff
  for (const byte of data) {
    crc ^= byte
    for (let bit = 0; bit < 8; bit++) {
      crc = crc & 1 ? (crc >>> 1) ^ 0xedb88320 : crc >>> 1
    }
  }
  return (~crc >>> 0) >>> 0
}

/** The value to send with `CONFIG COMMIT`, as eight uppercase hex digits. */
export function configCrc(config: DeviceConfig): string {
  return crc32(packConfig(config)).toString(16).toUpperCase().padStart(8, '0')
}

// ---------------------------------------------------------------------------
// Validation
//
// Mirrors `config_validate()` in the firmware. Running it here lets the app
// explain a problem in the editor rather than surfacing an ERR from the device
// after the user has already pressed Deploy.
// ---------------------------------------------------------------------------

export interface ValidationIssue {
  sequence?: SequenceId
  blastIndex?: number
  message: string
}

export function validateConfig(config: DeviceConfig): ValidationIssue[] {
  const issues: ValidationIssue[] = []

  if (config.schemaVersion !== SCHEMA_VERSION) {
    issues.push({ message: `Unsupported schema version ${config.schemaVersion}.` })
  }

  const horn = config.hornButton
  if (horn.mode === 'fixed' && (horn.fixedMs < 1 || horn.fixedMs > BLAST_LEN_MS_MAX)) {
    issues.push({ message: `Fixed blast length must be 1–${BLAST_LEN_MS_MAX} ms.` })
  }
  if (horn.maxMs > BLAST_LEN_MS_MAX) {
    issues.push({ message: `Manual blast cap must be 0 (uncapped) or at most ${BLAST_LEN_MS_MAX} ms.` })
  }

  for (const id of SEQUENCE_IDS) {
    const seq = config.sequences[id]

    if (new TextEncoder().encode(seq.name).length > SEQ_NAME_MAX - 1) {
      issues.push({ sequence: id, message: `Name must be at most ${SEQ_NAME_MAX - 1} characters.` })
    }
    if (seq.blasts.length > SEQ_MAX_BLASTS) {
      issues.push({ sequence: id, message: `At most ${SEQ_MAX_BLASTS} blasts per sequence.` })
    }
    if (seq.ledPattern === 'blink' || seq.ledPattern === 'pulse') {
      if (seq.ledPeriodMs < 50 || seq.ledPeriodMs > 10_000) {
        issues.push({ sequence: id, message: 'LED period must be 50–10000 ms.' })
      }
      if (seq.ledDutyPct < 1 || seq.ledDutyPct > 99) {
        issues.push({ sequence: id, message: 'LED duty cycle must be 1–99%.' })
      }
    }

    let previousEnd = 0
    seq.blasts.forEach((blast, i) => {
      if (!Number.isInteger(blast.atMs) || blast.atMs < 0) {
        issues.push({ sequence: id, blastIndex: i, message: 'Offset must be a whole number of milliseconds.' })
      }
      if (!Number.isInteger(blast.lenMs) || blast.lenMs < 1 || blast.lenMs > BLAST_LEN_MS_MAX) {
        issues.push({ sequence: id, blastIndex: i, message: `Length must be 1–${BLAST_LEN_MS_MAX} ms.` })
      }
      // The firmware requires sorted, non-overlapping blasts: its runner scans
      // the list linearly and an overlap would make "is the horn on" ambiguous.
      if (i > 0 && blast.atMs < previousEnd) {
        issues.push({ sequence: id, blastIndex: i, message: 'Overlaps the previous blast.' })
      }
      previousEnd = blast.atMs + blast.lenMs
    })
  }

  return issues
}

export function sequenceDurationMs(seq: SequenceConfig): number {
  if (seq.blasts.length === 0) return 0
  const last = seq.blasts[seq.blasts.length - 1]
  return last.atMs + last.lenMs
}

/** Blasts sorted by offset — the order the firmware requires on the wire. */
export function sortedBlasts(seq: SequenceConfig): Blast[] {
  return [...seq.blasts].sort((a, b) => a.atMs - b.atMs)
}

// ---------------------------------------------------------------------------
// Tokenising
//
// Same rules as the firmware's next_token(): whitespace delimited, with a
// double-quoted run treated as one token so names may contain spaces.
// ---------------------------------------------------------------------------

export function tokenize(line: string): string[] {
  const tokens: string[] = []
  let i = 0

  while (i < line.length) {
    while (i < line.length && (line[i] === ' ' || line[i] === '\t')) i++
    if (i >= line.length) break

    let token = ''
    let inQuotes = false
    while (i < line.length && (inQuotes || (line[i] !== ' ' && line[i] !== '\t'))) {
      if (line[i] === '"') {
        inQuotes = !inQuotes
        i++
        continue
      }
      token += line[i++]
    }
    i++
    tokens.push(token)
  }
  return tokens
}

function keyValues(tokens: string[]): Map<string, string> {
  const map = new Map<string, string>()
  for (const token of tokens) {
    const eq = token.indexOf('=')
    if (eq > 0) map.set(token.slice(0, eq).toLowerCase(), token.slice(eq + 1))
  }
  return map
}

// ---------------------------------------------------------------------------
// Parsing device responses
// ---------------------------------------------------------------------------

export function parseIdent(dataLines: string[]): DeviceIdent {
  const fields = keyValues(dataLines)
  const source = fields.get('source')
  return {
    device: fields.get('device') ?? '',
    fw: fields.get('fw') ?? '',
    proto: Number(fields.get('proto') ?? 0),
    schema: Number(fields.get('schema') ?? 0),
    id: fields.get('id') ?? '',
    source: source === 'flash' ? 'flash' : 'defaults'
  }
}

export function parseStatus(dataLines: string[]): DeviceStatus {
  const status: DeviceStatus = { horn: false, stop: false, sequence: null, elapsedMs: 0 }

  for (const line of dataLines) {
    const tokens = tokenize(line)
    const fields = keyValues(tokens)

    if (fields.has('horn')) status.horn = fields.get('horn') === '1'
    if (fields.has('stop')) status.stop = fields.get('stop') === '1'
    if (fields.has('sequence')) {
      const value = fields.get('sequence')
      status.sequence = isSequenceId(value) ? value : null
      status.elapsedMs = Number(fields.get('elapsed_ms') ?? 0)
    }
  }
  return status
}

function isSequenceId(value: unknown): value is SequenceId {
  return SEQUENCE_IDS.includes(value as SequenceId)
}

function isLedPattern(value: unknown): value is LedPattern {
  return LED_PATTERNS.includes(value as LedPattern)
}

function isHornMode(value: unknown): value is HornMode {
  return HORN_MODES.includes(value as HornMode)
}

function emptySequence(id: SequenceId): SequenceConfig {
  return { id, name: id, ledPattern: 'blink', ledPeriodMs: 1000, ledDutyPct: 50, blasts: [] }
}

/** Parses the data lines of a `CONFIG GET` response. */
export function parseConfig(dataLines: string[]): DeviceConfig {
  const config: DeviceConfig = {
    schemaVersion: SCHEMA_VERSION,
    hornButton: { mode: 'while_held', abortSequence: true, fixedMs: 1000, maxMs: 0 },
    sequences: { '5min': emptySequence('5min'), '3min': emptySequence('3min') }
  }

  for (const line of dataLines) {
    const tokens = tokenize(line)
    if (tokens.length === 0) continue
    const record = tokens[0].toLowerCase()

    if (record === 'schema') {
      config.schemaVersion = Number(tokens[1])
      continue
    }

    if (record === 'horn') {
      const fields = keyValues(tokens.slice(1))
      const mode = fields.get('mode')
      if (isHornMode(mode)) config.hornButton.mode = mode
      config.hornButton.abortSequence = fields.get('abort') === '1'
      config.hornButton.fixedMs = Number(fields.get('fixed_ms') ?? 0)
      config.hornButton.maxMs = Number(fields.get('max_ms') ?? 0)
      continue
    }

    if (record === 'seq') {
      const id = tokens[1]
      if (!isSequenceId(id)) continue
      const seq = config.sequences[id]
      const fields = keyValues(tokens.slice(2))

      const name = fields.get('name')
      if (name !== undefined) seq.name = name

      const led = fields.get('led')
      if (led !== undefined) {
        const [pattern, period, duty] = led.split(',')
        if (isLedPattern(pattern)) seq.ledPattern = pattern
        seq.ledPeriodMs = Number(period)
        seq.ledDutyPct = Number(duty)
      }
      // `seq` resets the blast list; the `blast` records that follow rebuild it.
      seq.blasts = []
      continue
    }

    if (record === 'blast') {
      const id = tokens[1]
      if (!isSequenceId(id)) continue
      config.sequences[id].blasts.push({ atMs: Number(tokens[2]), lenMs: Number(tokens[3]) })
    }
  }

  return config
}

// ---------------------------------------------------------------------------
// Producing a write
// ---------------------------------------------------------------------------

function quote(value: string): string {
  // The firmware's tokenizer has no escape syntax, so a name cannot contain a
  // double quote. Strip rather than produce a line the device would misparse.
  return `"${value.replace(/"/g, '')}"`
}

/**
 * The full command sequence that deploys a configuration, in order. Nothing
 * takes effect until the trailing `CONFIG COMMIT` succeeds.
 */
export function configWriteCommands(config: DeviceConfig): string[] {
  const commands = ['CONFIG BEGIN', `CONFIG SCHEMA ${config.schemaVersion}`]

  const horn = config.hornButton
  commands.push(
    `CONFIG HORN mode=${horn.mode} abort=${horn.abortSequence ? 1 : 0}` +
      ` fixed_ms=${horn.fixedMs} max_ms=${horn.maxMs}`
  )

  for (const id of SEQUENCE_IDS) {
    const seq = config.sequences[id]
    commands.push(
      `CONFIG SEQ ${id} name=${quote(seq.name)}` +
        ` led=${seq.ledPattern},${seq.ledPeriodMs},${seq.ledDutyPct}`
    )
    for (const blast of sortedBlasts(seq)) {
      commands.push(`CONFIG BLAST ${id} ${blast.atMs} ${blast.lenMs}`)
    }
  }

  // The CRC is computed over the same packed bytes the device will assemble,
  // so a mismatch means the two sides disagree and the write is rejected.
  commands.push(`CONFIG COMMIT ${configCrc(config)}`)
  return commands
}

/** A configuration normalised the way the device will store it. */
export function normalizeConfig(config: DeviceConfig): DeviceConfig {
  return {
    ...config,
    sequences: {
      '5min': { ...config.sequences['5min'], blasts: sortedBlasts(config.sequences['5min']) },
      '3min': { ...config.sequences['3min'], blasts: sortedBlasts(config.sequences['3min']) }
    }
  }
}
