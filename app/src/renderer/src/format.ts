/** Formats an offset as m:ss, or m:ss.s when it is not a whole second. */
export function formatOffset(ms: number): string {
  const totalSeconds = ms / 1000
  const minutes = Math.floor(totalSeconds / 60)
  const seconds = totalSeconds - minutes * 60
  const whole = Number.isInteger(seconds)
  return `${minutes}:${(whole ? seconds : Math.floor(seconds)).toString().padStart(2, '0')}${
    whole ? '' : `.${Math.round((seconds % 1) * 10)}`
  }`
}

/** Parses `m:ss`, `m:ss.s`, or a bare number of seconds, into milliseconds. */
export function parseOffset(text: string): number | null {
  const trimmed = text.trim()
  if (trimmed === '') return null

  const colon = trimmed.indexOf(':')
  if (colon === -1) {
    const seconds = Number(trimmed)
    return Number.isFinite(seconds) && seconds >= 0 ? Math.round(seconds * 1000) : null
  }

  const minutes = Number(trimmed.slice(0, colon))
  const seconds = Number(trimmed.slice(colon + 1))
  if (!Number.isFinite(minutes) || !Number.isFinite(seconds)) return null
  if (minutes < 0 || seconds < 0 || seconds >= 60) return null
  return Math.round((minutes * 60 + seconds) * 1000)
}

export function formatDuration(ms: number): string {
  return ms % 1000 === 0 ? `${ms / 1000}s` : `${ms}ms`
}
