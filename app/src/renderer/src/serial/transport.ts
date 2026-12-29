/**
 * Line-oriented Web Serial transport.
 *
 * The device answers every command with zero or more `+ ` data lines followed
 * by exactly one `OK`/`ERR` terminator, and never sends anything unsolicited,
 * so a single in-flight request at a time is enough. Requests are queued so
 * concurrent callers cannot interleave their lines.
 */

export const BAUD_RATE = 115200
export const DEFAULT_TIMEOUT_MS = 3000
/** Committing erases and programs a flash sector, which takes a moment. */
export const COMMIT_TIMEOUT_MS = 10_000

export class ProtocolError extends Error {
  constructor(
    readonly code: string,
    readonly detail: string,
    readonly command: string
  ) {
    super(`${command} failed: ${code}${detail ? ` (${detail})` : ''}`)
    this.name = 'ProtocolError'
  }
}

export interface Response {
  /** Data lines with their `+ ` prefix removed. */
  data: string[]
  /** Trailing text on the `OK` line, e.g. `crc=1A2B3C4D`. */
  ok: string
}

export class SerialTransport {
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null
  private buffer = ''
  private lines: string[] = []
  private waiter: (() => void) | null = null
  private queue: Promise<unknown> = Promise.resolve()
  private readLoop: Promise<void> | null = null
  private closed = false

  constructor(private readonly port: SerialPort) {}

  async open(): Promise<void> {
    await this.port.open({ baudRate: BAUD_RATE })
    if (!this.port.readable || !this.port.writable) {
      throw new Error('Serial port opened without a readable/writable stream.')
    }
    this.reader = this.port.readable.getReader()
    this.writer = this.port.writable.getWriter()
    this.readLoop = this.pump()
  }

  async close(): Promise<void> {
    this.closed = true
    try {
      await this.reader?.cancel()
    } catch {
      // The port may already be gone; closing is best effort.
    }
    this.reader?.releaseLock()
    try {
      await this.writer?.close()
    } catch {
      // Same.
    }
    await this.readLoop?.catch(() => undefined)
    try {
      await this.port.close()
    } catch {
      // Same.
    }
  }

  /** Accumulates incoming bytes and splits them into lines. */
  private async pump(): Promise<void> {
    const decoder = new TextDecoder()
    while (!this.closed && this.reader) {
      const { value, done } = await this.reader.read()
      if (done) break
      if (!value) continue

      this.buffer += decoder.decode(value, { stream: true })
      let newline: number
      while ((newline = this.buffer.indexOf('\n')) !== -1) {
        this.lines.push(this.buffer.slice(0, newline).replace(/\r$/, ''))
        this.buffer = this.buffer.slice(newline + 1)
      }
      this.waiter?.()
    }
  }

  private async nextLine(deadline: number): Promise<string> {
    for (;;) {
      const line = this.lines.shift()
      if (line !== undefined) return line

      const remaining = deadline - Date.now()
      if (remaining <= 0) throw new Error('Timed out waiting for the device to respond.')

      await new Promise<void>((resolve) => {
        const timer = setTimeout(finish, remaining)
        this.waiter = finish
        function finish(): void {
          clearTimeout(timer)
          resolve()
        }
      })
      this.waiter = null
    }
  }

  /** Sends one command and collects its response. Serialised against others. */
  request(command: string, timeoutMs = DEFAULT_TIMEOUT_MS): Promise<Response> {
    const run = this.queue.then(
      () => this.exchange(command, timeoutMs),
      () => this.exchange(command, timeoutMs)
    )
    // Keep the chain alive even when a request rejects.
    this.queue = run.catch(() => undefined)
    return run
  }

  private async exchange(command: string, timeoutMs: number): Promise<Response> {
    if (!this.writer) throw new Error('Serial port is not open.')

    // Anything left from an earlier timeout would desynchronise this exchange.
    this.lines = []
    await this.writer.write(new TextEncoder().encode(`${command}\n`))

    const deadline = Date.now() + timeoutMs
    const data: string[] = []

    for (;;) {
      const line = await this.nextLine(deadline)

      if (line.startsWith('+ ')) {
        data.push(line.slice(2))
        continue
      }
      if (line === 'OK' || line.startsWith('OK ')) {
        return { data, ok: line.slice(2).trim() }
      }
      if (line.startsWith('ERR ')) {
        const [code, ...rest] = line.slice(4).split(' ')
        throw new ProtocolError(code, rest.join(' '), command)
      }
      // Anything else is noise from a device that was mid-line when we
      // connected; ignore it and keep reading for a terminator.
    }
  }
}
