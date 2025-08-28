const { contextBridge, ipcRenderer } = require('electron');

// Expose protected methods to the renderer process
contextBridge.exposeInMainWorld('electronAPI', {
  // Camera server control
  startCameraServer: () => ipcRenderer.invoke('start-camera-server'),
  stopCameraServer: () => ipcRenderer.invoke('stop-camera-server'),
  getServerStatus: () => ipcRenderer.invoke('get-server-status'),
  
  // File operations
  showSaveDialog: () => ipcRenderer.invoke('show-save-dialog'),
  
  // Event listeners
  onServerStatus: (callback) => {
    ipcRenderer.on('server-status', (event, status) => callback(status));
  },
  
  onServerLog: (callback) => {
    ipcRenderer.on('server-log', (event, log) => callback(log));
  },
  
  // Cleanup
  removeAllListeners: (channel) => {
    ipcRenderer.removeAllListeners(channel);
  }
});