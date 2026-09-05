import type { JSX } from 'react'

import { HORN_MODES, type HornButtonConfig, type HornMode } from '@shared/protocol'

interface HornSettingsProps {
  value: HornButtonConfig
  onChange: (horn: HornButtonConfig) => void
}

const MODE_LABELS: Record<HornMode, string> = {
  while_held: 'Sound while held',
  toggle: 'Press to start, press again to stop',
  fixed: 'One fixed-length blast per press'
}

export function HornSettings({ value, onChange }: HornSettingsProps): JSX.Element {
  const patch = (changes: Partial<HornButtonConfig>): void => onChange({ ...value, ...changes })

  return (
    <section className="panel">
      <h2>Horn button</h2>

      <label className="field">
        <span>Behavior</span>
        <select
          value={value.mode}
          onChange={(event) => patch({ mode: event.target.value as HornMode })}
        >
          {HORN_MODES.map((mode) => (
            <option key={mode} value={mode}>
              {MODE_LABELS[mode]}
            </option>
          ))}
        </select>
      </label>

      <label className="field checkbox">
        <input
          type="checkbox"
          checked={value.abortSequence}
          onChange={(event) => patch({ abortSequence: event.target.checked })}
        />
        <span>Pressing the horn aborts a running sequence</span>
      </label>

      {value.mode === 'fixed' && (
        <label className="field">
          <span>Blast length</span>
          <div className="length-cell">
            <input
              type="number"
              min={1}
              step={100}
              value={value.fixedMs}
              onChange={(event) => patch({ fixedMs: Number(event.target.value) })}
            />
            <span className="unit">ms</span>
          </div>
        </label>
      )}

      <label className="field">
        <span>Safety cap on one blast</span>
        <div className="length-cell">
          <input
            type="number"
            min={0}
            step={500}
            value={value.maxMs}
            onChange={(event) => patch({ maxMs: Number(event.target.value) })}
          />
          <span className="unit">ms</span>
        </div>
      </label>
      <p className="hint">0 means uncapped.</p>

      <p className="hint locked">
        Hard stop is not configurable. It silences the horn and cancels everything for as long as it
        is held, and no setting here can change that.
      </p>
    </section>
  )
}
