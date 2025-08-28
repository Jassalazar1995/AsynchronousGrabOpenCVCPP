const { app, BrowserWindow, Menu, dialog, ipcMain, shell } = require('electron');
const path = require('path');
const { spawn } = require('child_process');
const isDev = require('electron-is-dev');

let mainWindow;
let cameraServerProcess = null;

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1400,
    height: 1000,
    minWidth: 1000,
    minHeight: 700,
    webPreferences: {
      nodeIntegration: false,
      contextIsolation: true,
      enableRemoteModule: false,
      preload: path.join(__dirname, 'preload.js')
    },
    icon: path.join(__dirname, 'assets/icon.png'),
    show: false,
    titleBarStyle: 'default',
    backgroundColor: '#1e3c72'
  });

  // Load the embedded HTML interface
  mainWindow.loadFile('renderer/index.html');

  mainWindow.once('ready-to-show', () => {
    mainWindow.show();
    
    if (isDev) {
      mainWindow.webContents.openDevTools();
    }
    
    // Auto-start camera server
    setTimeout(startCameraServer, 1000);
  });

  mainWindow.on('closed', () => {
    mainWindow = null;
    stopCameraServer();
  });

  // Handle external links
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    shell.openExternal(url);
    return { action: 'deny' };
  });
}

function createMenu() {
  const template = [
    {
      label: 'Camera',
      submenu: [
        {
          label: 'Start Camera Server',
          accelerator: 'CommandOrControl+S',
          click: startCameraServer,
          enabled: true
        },
        {
          label: 'Stop Camera Server',
          accelerator: 'CommandOrControl+T',
          click: stopCameraServer,
          enabled: true
        },
        { type: 'separator' },
        {
          label: 'Server Status',
          click: showServerStatus
        }
      ]
    },
    {
      label: 'View',
      submenu: [
        { role: 'reload' },
        { role: 'forceReload' },
        { role: 'toggleDevTools' },
        { type: 'separator' },
        { role: 'resetZoom' },
        { role: 'zoomIn' },
        { role: 'zoomOut' },
        { type: 'separator' },
        { role: 'togglefullscreen' }
      ]
    },
    {
      label: 'Window',
      submenu: [
        { role: 'minimize' },
        { role: 'close' }
      ]
    },
    {
      label: 'Help',
      submenu: [
        {
          label: 'About VimbaX Camera',
          click: showAbout
        }
      ]
    }
  ];

  if (process.platform === 'darwin') {
    template.unshift({
      label: app.getName(),
      submenu: [
        { role: 'about' },
        { type: 'separator' },
        { role: 'services' },
        { type: 'separator' },
        { role: 'hide' },
        { role: 'hideOthers' },
        { role: 'unhide' },
        { type: 'separator' },
        { role: 'quit' }
      ]
    });
  }

  const menu = Menu.buildFromTemplate(template);
  Menu.setApplicationMenu(menu);
}

function startCameraServer() {
  if (cameraServerProcess) {
    console.log('Camera server already running');
    updateServerStatus(true);
    return;
  }

  // Path to your C++ camera server executable
  // Adjust this path to match your WebRTC server location
  const serverPath = path.join(__dirname, '../build/VimbaXWebRTCServer');
  
  console.log('Starting camera server:', serverPath);

  try {
    cameraServerProcess = spawn(serverPath, [], {
      stdio: ['pipe', 'pipe', 'pipe']
    });

    cameraServerProcess.stdout.on('data', (data) => {
      console.log(`Camera server: ${data}`);
      if (mainWindow) {
        mainWindow.webContents.send('server-log', { type: 'stdout', data: data.toString() });
      }
    });

    cameraServerProcess.stderr.on('data', (data) => {
      console.error(`Camera server error: ${data}`);
      if (mainWindow) {
        mainWindow.webContents.send('server-log', { type: 'stderr', data: data.toString() });
      }
    });

    cameraServerProcess.on('close', (code) => {
      console.log(`Camera server exited with code ${code}`);
      cameraServerProcess = null;
      updateServerStatus(false);
    });

    cameraServerProcess.on('error', (err) => {
      console.error('Failed to start camera server:', err);
      dialog.showErrorBox('Camera Server Error', 
        `Failed to start camera server: ${err.message}\n\nMake sure the VimbaXWebRTCServer executable exists at:\n${serverPath}`);
      cameraServerProcess = null;
      updateServerStatus(false);
    });

    updateServerStatus(true);
    console.log('Camera server started successfully');

  } catch (error) {
    console.error('Error starting camera server:', error);
    dialog.showErrorBox('Camera Server Error', `Error starting camera server: ${error.message}`);
    updateServerStatus(false);
  }
}

function stopCameraServer() {
  if (cameraServerProcess) {
    cameraServerProcess.kill('SIGTERM');
    cameraServerProcess = null;
    console.log('Camera server stopped');
    updateServerStatus(false);
  }
}

function updateServerStatus(running) {
  if (mainWindow && !mainWindow.isDestroyed()) {
    mainWindow.webContents.send('server-status', { running: running });
  }
}

function showServerStatus() {
  const status = cameraServerProcess ? 'Running' : 'Stopped';
  const message = cameraServerProcess 
    ? 'Camera server is running and streaming on ws://localhost:8080'
    : 'Camera server is stopped. Use Camera → Start Camera Server to begin streaming.';

  dialog.showMessageBox(mainWindow, {
    type: 'info',
    title: 'Camera Server Status',
    message: `Server Status: ${status}`,
    detail: message,
    buttons: ['OK']
  });
}

function showAbout() {
  dialog.showMessageBox(mainWindow, {
    type: 'info',
    title: 'About VimbaX Camera',
    message: 'VimbaX Camera Stream Application',
    detail: 'Professional industrial camera interface built with VimbaX SDK and Electron.\n\nVersion 1.0\nCopyright © 2025',
    buttons: ['OK']
  });
}

// App event handlers
app.whenReady().then(() => {
  createWindow();
  createMenu();

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) {
      createWindow();
    }
  });
});

app.on('window-all-closed', () => {
  stopCameraServer();
  if (process.platform !== 'darwin') {
    app.quit();
  }
});

app.on('before-quit', () => {
  stopCameraServer();
});

// IPC handlers
ipcMain.handle('start-camera-server', () => {
  startCameraServer();
  return cameraServerProcess !== null;
});

ipcMain.handle('stop-camera-server', () => {
  stopCameraServer();
  return true;
});

ipcMain.handle('get-server-status', () => {
  return { running: cameraServerProcess !== null };
});

ipcMain.handle('show-save-dialog', async () => {
  const result = await dialog.showSaveDialog(mainWindow, {
    filters: [
      { name: 'PNG Images', extensions: ['png'] },
      { name: 'JPEG Images', extensions: ['jpg', 'jpeg'] },
      { name: 'All Files', extensions: ['*'] }
    ],
    defaultPath: `vimba_snapshot_${new Date().toISOString().slice(0, 19).replace(/[:.]/g, '-')}.png`
  });
  
  return result;
});