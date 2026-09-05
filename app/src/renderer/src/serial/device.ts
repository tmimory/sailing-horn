import {
  configWriteCommands,
  parseConfig,
  parseIdent,
  parseStatus,
  PROTO_VERSION,
  type DeviceConfig,
  type DeviceIdent,
  type DeviceStatus,
  type SequenceId
} from '@shared/protocol'

import { COMMIT_TIMEOUT_MS, SerialTransport } from './transport'

/** Raspberry Pi's USB vendor id — see the picker filter in the main process. */
const RASPBERRY_PI_VENDOR_ID = 0x2e8a

export interface DeployProgress {
  sent: number
  total: number
}

export class HornDevice {
  private constructor(
    private readonly transport: SerialTransport,
    readonly ident: DeviceIdent
  ) {}

  /**
   * Prompts for a port, opens it, and confirms it really is a horn controller.
   * Rejects if the user cancels the picker or the port does not answer IDENT.
   */
  static async connect(): Promise<HornDevice> {
    if (!('serial' in navigator)) {
      throw new Error('This browser has no Web Serial support. Use the Electron app or Chrome.')
    }

    const port = await navigator.serial.requestPort({
      filters: [{ usbVendorId: RASPBERRY_PI_VENDOR_ID }]
    })

    const transport = new SerialTransport(port)
    await transport.open()

    try {
      const response = await transport.request('IDENT')
      const ident = parseIdent(response.data)

      if (ident.device !== 'sailing-horn') {
        throw new Error('That serial port is not a sailing-horn controller.')
      }
      if (ident.proto !== PROTO_VERSION) {
        throw new Error(
          `Device speaks protocol ${ident.proto}, this app speaks ${PROTO_VERSION}. Update whichever is older.`
        )
      }
      return new HornDevice(transport, ident)
    } catch (error) {
      await transport.close()
      throw error
    }
  }

  async disconnect(): Promise<void> {
    await this.transport.close()
  }

  async readConfig(): Promise<DeviceConfig> {
    const response = await this.transport.request('CONFIG GET')
    return parseConfig(response.data)
  }

  async status(): Promise<DeviceStatus> {
    const response = await this.transport.request('STATUS')
    return parseStatus(response.data)
  }

  /**
   * Deploys a configuration. Every line before the final COMMIT only touches
   * the device's staging buffer, so a failure part way through leaves the
   * running configuration untouched.
   */
  async writeConfig(
    config: DeviceConfig,
    onProgress?: (progress: DeployProgress) => void
  ): Promise<void> {
    const commands = configWriteCommands(config)

    try {
      for (const [index, command] of commands.entries()) {
        const isCommit = command.startsWith('CONFIG COMMIT')
        await this.transport.request(command, isCommit ? COMMIT_TIMEOUT_MS : undefined)
        onProgress?.({ sent: index + 1, total: commands.length })
      }
    } catch (error) {
      // Drop the staging buffer so a later attempt starts from a clean slate.
      await this.transport.request('CONFIG ABORT').catch(() => undefined)
      throw error
    }
  }

  async run(sequence: SequenceId): Promise<void> {
    await this.transport.request(`RUN ${sequence}`)
  }

  async stop(): Promise<void> {
    await this.transport.request('STOP')
  }
}
