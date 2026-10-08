import { join } from 'node:path'

import { app, BrowserWindow, session, shell } from 'electron'

/**
 * Raspberry Pi's USB vendor id. The CDC product id is not unique to this
 * project, so the picker filters by vendor and the renderer confirms the port
 * with an IDENT command.
 */
// Electron's SerialPort IDs are decimal strings, unlike the hexadecimal
// notation commonly used in USB documentation (and the Web Serial filter).
const RASPBERRY_PI_VENDOR_ID = String(0x2e8a)

function createWindow(): BrowserWindow {
  const window = new BrowserWindow({
    width: 1180,
    height: 820,
    minWidth: 940,
    minHeight: 640,
    title: 'Sailing Horn',
    show: false,
    backgroundColor: '#10151c',
    titleBarStyle: process.platform === 'darwin' ? 'hiddenInset' : 'default',
    webPreferences: {
      preload: join(__dirname, '../preload/index.js'),
      sandbox: false
    }
  })

  window.once('ready-to-show', () => window.show())

  window.webContents.setWindowOpenHandler(({ url }) => {
    void shell.openExternal(url)
    return { action: 'deny' }
  })

  // Without a select-serial-port handler, navigator.serial.requestPort() never
  // resolves and the picker silently hangs. Electron hands us the candidates
  // and expects exactly one portId back.
  window.webContents.session.on('select-serial-port', (event, portList, _webContents, callback) => {
    event.preventDefault()
    const match = portList.find(
      (port) => port.vendorId === RASPBERRY_PI_VENDOR_ID
    )
    // An empty string cancels the request, which surfaces in the renderer as a
    // rejected requestPort() — the same as the user dismissing a picker.
    callback(match?.portId ?? '')
  })

  void window.loadURL(
    process.env['ELECTRON_RENDERER_URL'] ??
      `file://${join(__dirname, '../renderer/index.html')}`
  )

  return window
}

function configureSerialPermissions(): void {
  const defaultSession = session.defaultSession

  defaultSession.setPermissionCheckHandler((_webContents, permission) => permission === 'serial')

  // The app is not sandboxed and is hand-delivered to a couple of people, so
  // there is no permission prompt to satisfy here — this simply tells Electron
  // that serial devices are expected.
  defaultSession.setDevicePermissionHandler((details) => details.deviceType === 'serial')
}

void app.whenReady().then(() => {
  configureSerialPermissions()
  createWindow()

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow()
  })
})

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit()
})
