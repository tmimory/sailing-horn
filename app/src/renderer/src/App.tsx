import { useCallback, useEffect, useMemo, useState, type JSX } from 'react'

import {
  configCrc,
  LED_PATTERNS,
  normalizeConfig,
  sequenceDurationMs,
  validateConfig,
  type DeviceConfig,
  type DeviceIdent,
  type DeviceStatus,
  type LedPattern,
  type SequenceConfig,
  type SequenceId
} from '@shared/protocol'

import { BlastTable } from './components/BlastTable'
import { HornSettings } from './components/HornSettings'
import { Timeline } from './components/Timeline'
import { formatOffset } from './format'
import { HornDevice } from './serial/device'

const SEQUENCE_TABS: { id: SequenceId; label: string }[] = [
  { id: '3min', label: 'White Pattern' },
  { id: '5min', label: 'Blue Pattern' }
]

export function App(): JSX.Element {
  const [device, setDevice] = useState<HornDevice | null>(null)
  const [ident, setIdent] = useState<DeviceIdent | null>(null)
  const [saved, setSaved] = useState<DeviceConfig | null>(null)
  const [draft, setDraft] = useState<DeviceConfig | null>(null)
  const [status, setStatus] = useState<DeviceStatus | null>(null)

  const [selectedSequence, setSelectedSequence] = useState<SequenceId>('3min')
  const [selectedBlast, setSelectedBlast] = useState<number | null>(null)

  const [busy, setBusy] = useState<string | null>(null)
  const [error, setError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)

  const issues = useMemo(() => (draft ? validateConfig(draft) : []), [draft])
  const sequenceIssues = issues.filter((issue) => issue.sequence === selectedSequence)

  const dirty = useMemo(() => {
    if (!draft || !saved) return false
    return configCrc(normalizeConfig(draft)) !== configCrc(normalizeConfig(saved))
  }, [draft, saved])

  const report = useCallback((action: string, error: unknown): void => {
    setError(`${action}: ${error instanceof Error ? error.message : String(error)}`)
  }, [])

  // Poll status so the panel reflects the physical buttons, including a hard
  // stop the operator presses while the app is open.
  useEffect(() => {
    if (!device) return
    let cancelled = false

    const poll = async (): Promise<void> => {
      try {
        const next = await device.status()
        if (!cancelled) setStatus(next)
      } catch {
        // A dropped device surfaces on the next explicit action.
      }
    }

    void poll()
    const timer = setInterval(() => void poll(), 500)
    return () => {
      cancelled = true
      clearInterval(timer)
    }
  }, [device])

  const connect = async (): Promise<void> => {
    setError(null)
    setBusy('Connecting')
    try {
      const connected = await HornDevice.connect()
      const config = await connected.readConfig()
      setDevice(connected)
      setIdent(connected.ident)
      setSaved(config)
      setDraft(config)
      setNotice(
        connected.ident.source === 'defaults'
          ? 'The device is running built-in defaults — nothing valid was stored in flash.'
          : null
      )
    } catch (error) {
      report('Could not connect', error)
    } finally {
      setBusy(null)
    }
  }

  const disconnect = async (): Promise<void> => {
    await device?.disconnect().catch(() => undefined)
    setDevice(null)
    setIdent(null)
    setSaved(null)
    setDraft(null)
    setStatus(null)
    setNotice(null)
  }

  const reload = async (): Promise<void> => {
    if (!device) return
    setBusy('Reading')
    setError(null)
    try {
      const config = await device.readConfig()
      setSaved(config)
      setDraft(config)
      setNotice('Reloaded from the device.')
    } catch (error) {
      report('Could not read the configuration', error)
    } finally {
      setBusy(null)
    }
  }

  const deploy = async (): Promise<void> => {
    if (!device || !draft) return
    if (issues.length > 0) {
      setError('Fix the highlighted problems before deploying.')
      return
    }

    setError(null)
    setNotice(null)
    const normalized = normalizeConfig(draft)

    try {
      await device.writeConfig(normalized, ({ sent, total }) =>
        setBusy(`Deploying ${sent}/${total}`)
      )
      // Read back what the device actually stored, rather than assuming the
      // write landed exactly as sent.
      const stored = await device.readConfig()
      setSaved(stored)
      setDraft(stored)
      setNotice('Deployed and verified on the device.')
    } catch (error) {
      report('Deploy failed — the device kept its previous configuration', error)
    } finally {
      setBusy(null)
    }
  }

  const test = async (): Promise<void> => {
    if (!device) return
    try {
      if (status?.sequence) {
        await device.stop()
      } else {
        await device.run(selectedSequence)
      }
    } catch (error) {
      report('Could not control the sequence', error)
    }
  }

  const updateSequence = (id: SequenceId, patch: Partial<SequenceConfig>): void => {
    setDraft((current) =>
      current
        ? { ...current, sequences: { ...current.sequences, [id]: { ...current.sequences[id], ...patch } } }
        : current
    )
  }

  return (
    <div className="app">
      <header className="titlebar">
        <div className="brand">
          <span className="dot" data-on={status?.horn ? 'true' : 'false'} />
          <h1>Sailing Horn</h1>
        </div>

        <div className="device-info">
          {ident ? (
            <>
              <span>
                firmware {ident.fw} · schema {ident.schema}
              </span>
              <span className="device-id">{ident.id}</span>
            </>
          ) : (
            <span>No device connected</span>
          )}
        </div>

        <div className="titlebar-actions">
          {device ? (
            <>
              <button type="button" className="ghost" onClick={() => void reload()} disabled={busy !== null}>
                Reload
              </button>
              <button type="button" className="ghost" onClick={() => void disconnect()}>
                Disconnect
              </button>
            </>
          ) : (
            <button type="button" className="primary" onClick={() => void connect()} disabled={busy !== null}>
              Connect device
            </button>
          )}
        </div>
      </header>

      {status?.stop && (
        <div className="banner stop">Hard stop is held. The horn is silenced and everything is cancelled.</div>
      )}
      {error && (
        <div className="banner error" role="alert">
          {error}
        </div>
      )}
      {notice && !error && <div className="banner notice">{notice}</div>}

      {!draft ? (
        <EmptyState connecting={busy !== null} />
      ) : (
        <main className="layout">
          <div className="column-main">
            <nav className="tabs">
              {SEQUENCE_TABS.map(({ id, label }) => (
                <button
                  key={id}
                  type="button"
                  className={id === selectedSequence ? 'tab active' : 'tab'}
                  onClick={() => {
                    setSelectedSequence(id)
                    setSelectedBlast(null)
                  }}
                >
                  {label}
                  {status?.sequence === id && <span className="running-pip" aria-label="running" />}
                </button>
              ))}
            </nav>

            <SequenceEditor
              sequence={draft.sequences[selectedSequence]}
              issues={sequenceIssues}
              selectedBlast={selectedBlast}
              onSelectBlast={setSelectedBlast}
              onChange={(patch) => updateSequence(selectedSequence, patch)}
              elapsedMs={status?.sequence === selectedSequence ? status.elapsedMs : null}
            />
          </div>

          <aside className="column-side">
            <HornSettings
              value={draft.hornButton}
              onChange={(hornButton) => setDraft({ ...draft, hornButton })}
            />

            <section className="panel">
              <h2>Deploy</h2>
              <p className="hint">
                Changes are staged on the device and only become active after it has written them to
                flash and read them back.
              </p>
              <button
                type="button"
                className="primary wide"
                onClick={() => void deploy()}
                disabled={!device || !dirty || busy !== null || issues.length > 0}
              >
                {busy?.startsWith('Deploying') ? busy : dirty ? 'Deploy to device' : 'No changes'}
              </button>

              <button
                type="button"
                className="ghost wide"
                onClick={() => void test()}
                disabled={!device || dirty}
              >
                {status?.sequence ? 'Stop sequence' : `Test ${draft.sequences[selectedSequence].name}`}
              </button>
              {dirty && <p className="hint">Deploy before testing — the device runs what is stored on it.</p>}

              {issues.length > 0 && (
                <ul className="issues">
                  {issues.map((issue, index) => (
                    <li key={index}>
                      {issue.sequence ? `${draft.sequences[issue.sequence].name}: ` : ''}
                      {issue.message}
                    </li>
                  ))}
                </ul>
              )}
            </section>
          </aside>
        </main>
      )}
    </div>
  )
}

interface SequenceEditorProps {
  sequence: SequenceConfig
  issues: ReturnType<typeof validateConfig>
  selectedBlast: number | null
  onSelectBlast: (index: number | null) => void
  onChange: (patch: Partial<SequenceConfig>) => void
  elapsedMs: number | null
}

function SequenceEditor({
  sequence,
  issues,
  selectedBlast,
  onSelectBlast,
  onChange,
  elapsedMs
}: SequenceEditorProps): JSX.Element {
  return (
    <section className="panel sequence">
      <div className="sequence-header">
        <label className="field inline">
          <span>Name</span>
          <input
            type="text"
            value={sequence.name}
            onChange={(event) => onChange({ name: event.target.value })}
          />
        </label>

        <label className="field inline">
          <span>Button LED</span>
          <select
            value={sequence.ledPattern}
            onChange={(event) => onChange({ ledPattern: event.target.value as LedPattern })}
          >
            {LED_PATTERNS.map((pattern) => (
              <option key={pattern} value={pattern}>
                {pattern}
              </option>
            ))}
          </select>
        </label>

        {(sequence.ledPattern === 'blink' || sequence.ledPattern === 'pulse') && (
          <label className="field inline">
            <span>Period</span>
            <div className="length-cell">
              <input
                type="number"
                min={50}
                max={10_000}
                step={50}
                value={sequence.ledPeriodMs}
                onChange={(event) => onChange({ ledPeriodMs: Number(event.target.value) })}
              />
              <span className="unit">ms</span>
            </div>
          </label>
        )}

        <span className="duration">Total {formatOffset(sequenceDurationMs(sequence))}</span>
      </div>

      <Timeline
        sequence={sequence}
        selectedIndex={selectedBlast}
        onSelect={onSelectBlast}
        elapsedMs={elapsedMs}
      />

      <BlastTable
        sequence={sequence}
        issues={issues}
        selectedIndex={selectedBlast}
        onSelect={onSelectBlast}
        onChange={(blasts) => onChange({ blasts })}
      />
    </section>
  )
}

function EmptyState({ connecting }: { connecting: boolean }): JSX.Element {
  return (
    <div className="empty-state">
      <h2>{connecting ? 'Looking for the controller…' : 'Connect the horn controller'}</h2>
      <p>
        Plug the controller in over USB and choose <strong>Connect device</strong>. The app reads back
        the sequences currently stored on it.
      </p>
    </div>
  )
}
