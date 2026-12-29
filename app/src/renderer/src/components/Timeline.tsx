import type { JSX } from 'react'

import { sequenceDurationMs, type SequenceConfig } from '@shared/protocol'

import { formatOffset } from '../format'

interface TimelineProps {
  sequence: SequenceConfig
  selectedIndex: number | null
  onSelect: (index: number) => void
  /** Progress of a live run, in ms from the sequence start. */
  elapsedMs?: number | null
}

const HEIGHT = 96
const TRACK_TOP = 30
const TRACK_HEIGHT = 34

/**
 * The sequence as a horizontal track of blasts. A one-second blast inside a
 * five-minute window is well under a pixel wide, so every blast is drawn at a
 * readable minimum width — this is a schematic, not a proportional chart.
 */
export function Timeline({ sequence, selectedIndex, onSelect, elapsedMs }: TimelineProps): JSX.Element {
  const duration = Math.max(sequenceDurationMs(sequence), 1000)
  const minuteCount = Math.floor(duration / 60_000)

  const ticks: number[] = []
  for (let minute = 0; minute <= minuteCount; minute++) ticks.push(minute * 60_000)

  const percent = (ms: number): number => (ms / duration) * 100

  return (
    <div className="timeline">
      <svg
        viewBox={`0 0 100 ${HEIGHT}`}
        preserveAspectRatio="none"
        className="timeline-svg"
        role="img"
        aria-label={`${sequence.name} timeline`}
      >
        <rect x="0" y={TRACK_TOP} width="100" height={TRACK_HEIGHT} className="timeline-track" />

        {ticks.map((ms) => (
          <line
            key={ms}
            x1={percent(ms)}
            x2={percent(ms)}
            y1={TRACK_TOP - 8}
            y2={TRACK_TOP + TRACK_HEIGHT + 8}
            className="timeline-tick"
            vectorEffect="non-scaling-stroke"
          />
        ))}

        {sequence.blasts.map((blast, index) => {
          const width = Math.max(percent(blast.lenMs), 0.9)
          return (
            <rect
              key={`${blast.atMs}-${index}`}
              x={Math.min(percent(blast.atMs), 100 - width)}
              y={TRACK_TOP}
              width={width}
              height={TRACK_HEIGHT}
              className={index === selectedIndex ? 'timeline-blast selected' : 'timeline-blast'}
              onClick={() => onSelect(index)}
            />
          )
        })}

        {elapsedMs != null && (
          <line
            x1={percent(Math.min(elapsedMs, duration))}
            x2={percent(Math.min(elapsedMs, duration))}
            y1="0"
            y2={HEIGHT}
            className="timeline-playhead"
            vectorEffect="non-scaling-stroke"
          />
        )}
      </svg>

      <div className="timeline-labels">
        {ticks.map((ms) => (
          <span key={ms} style={{ left: `${percent(ms)}%` }}>
            {formatOffset(ms)}
          </span>
        ))}
      </div>
    </div>
  )
}
