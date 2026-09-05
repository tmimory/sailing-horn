import type { JSX } from 'react'

import { BLAST_LEN_MS_MAX, type Blast, type SequenceConfig, type ValidationIssue } from '@shared/protocol'

import { formatOffset, parseOffset } from '../format'

interface BlastTableProps {
  sequence: SequenceConfig
  issues: ValidationIssue[]
  selectedIndex: number | null
  onSelect: (index: number | null) => void
  onChange: (blasts: Blast[]) => void
}

export function BlastTable({
  sequence,
  issues,
  selectedIndex,
  onSelect,
  onChange
}: BlastTableProps): JSX.Element {
  const update = (index: number, patch: Partial<Blast>): void => {
    onChange(sequence.blasts.map((blast, i) => (i === index ? { ...blast, ...patch } : blast)))
  }

  const remove = (index: number): void => {
    onChange(sequence.blasts.filter((_, i) => i !== index))
    onSelect(null)
  }

  const add = (): void => {
    // Land the new blast after the current last one so it does not start out
    // overlapping, which the device would reject.
    const last = sequence.blasts[sequence.blasts.length - 1]
    const atMs = last ? last.atMs + Math.max(last.lenMs, 60_000) : 0
    onChange([...sequence.blasts, { atMs, lenMs: 1000 }])
    onSelect(sequence.blasts.length)
  }

  const issueFor = (index: number): string | null =>
    issues.find((issue) => issue.blastIndex === index)?.message ?? null

  return (
    <div className="blast-table">
      <table>
        <thead>
          <tr>
            <th className="col-num">#</th>
            <th>Offset from start</th>
            <th>Length</th>
            <th aria-label="Actions" />
          </tr>
        </thead>
        <tbody>
          {sequence.blasts.map((blast, index) => {
            const issue = issueFor(index)
            return (
              <tr
                key={index}
                className={index === selectedIndex ? 'selected' : undefined}
                onFocus={() => onSelect(index)}
              >
                <td className="col-num">{index + 1}</td>
                <td>
                  <OffsetInput
                    valueMs={blast.atMs}
                    onCommit={(atMs) => update(index, { atMs })}
                    invalid={issue !== null}
                  />
                </td>
                <td>
                  <div className="length-cell">
                    <input
                      type="number"
                      min={1}
                      max={BLAST_LEN_MS_MAX}
                      step={100}
                      value={blast.lenMs}
                      onChange={(event) => update(index, { lenMs: Number(event.target.value) })}
                    />
                    <span className="unit">ms</span>
                  </div>
                </td>
                <td className="col-actions">
                  <button type="button" className="ghost" onClick={() => remove(index)}>
                    Remove
                  </button>
                </td>
                {issue && (
                  <td className="row-issue" colSpan={4}>
                    {issue}
                  </td>
                )}
              </tr>
            )
          })}
          {sequence.blasts.length === 0 && (
            <tr>
              <td colSpan={4} className="empty">
                No blasts. This sequence would run silently.
              </td>
            </tr>
          )}
        </tbody>
      </table>

      <button type="button" className="ghost add" onClick={add}>
        Add blast
      </button>
    </div>
  )
}

interface OffsetInputProps {
  valueMs: number
  onCommit: (ms: number) => void
  invalid: boolean
}

/** Accepts `m:ss`, `m:ss.s`, or bare seconds, and normalises on blur. */
function OffsetInput({ valueMs, onCommit, invalid }: OffsetInputProps): JSX.Element {
  return (
    <input
      type="text"
      inputMode="numeric"
      className={invalid ? 'invalid' : undefined}
      defaultValue={formatOffset(valueMs)}
      key={valueMs}
      onBlur={(event) => {
        const parsed = parseOffset(event.target.value)
        if (parsed === null) {
          event.target.value = formatOffset(valueMs)
          return
        }
        onCommit(parsed)
      }}
      onKeyDown={(event) => {
        if (event.key === 'Enter') event.currentTarget.blur()
      }}
    />
  )
}
