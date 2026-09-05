import { contextBridge } from 'electron'

/**
 * The device is reached through the Web Serial API in the renderer, not
 * through IPC, so this bridge stays deliberately small. Keeping serial in the
 * renderer is what lets the same UI run as a plain page in Chrome.
 */
const api = {
  platform: process.platform,
  versions: {
    electron: process.versions.electron,
    chrome: process.versions.chrome
  }
}

export type PreloadApi = typeof api

contextBridge.exposeInMainWorld('api', api)
