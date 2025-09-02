# VimbaX Camera Streaming Suite

This project provides a complete solution for streaming video from Allied Vision VimbaX industrial cameras using a modern web interface. It includes:

- **Electron Desktop App** ([vimbax-electron](vimbax-electron/)): Desktop control panel for starting/stopping the camera server and viewing the stream.
- **React Web App** ([camera-stream-app](camera-stream-app/)): Web client for viewing the camera stream and taking snapshots.
- **C++ Camera Server** ([main.cpp](main.cpp)): Streams camera frames over WebSocket to clients.

## Quick Start

### Process Overview

1. **Run the Electron App**  
   The Electron app manages the camera server and provides a desktop UI.  
   When you start the Electron app, it will automatically start the camera server.

2. **Run the React App**  
   The React app connects to the camera server and displays the live stream.

### Commands

#### Start the Electron App

```sh
cd vimbax-electron
npm install
npm start
```

#### Start the React Web App

```sh
cd camera-stream-app
npm install
npm start
```

- Open [http://localhost:3000](http://localhost:3000) in your browser.
- The app will connect to the camera server at `ws://localhost:8080`.

## Features

- **Live Camera Streaming**: Real-time video from VimbaX cameras.
- **Snapshot Capture**: Save frames as images.
- **Auto Exposure & Gain**: Camera auto-adjusts for optimal image quality.
- **WebSocket Streaming**: Efficient frame delivery to multiple clients.
- **Electron Control Panel**: Start/stop server, view logs, and monitor status.

## Project Structure

- [`main.cpp`](main.cpp): C++ camera server (WebSocket streaming).
- [`vimbax-electron/`](vimbax-electron/): Electron desktop app.
- [`camera-stream-app/`](camera-stream-app/): React web client.

## Requirements

- Allied Vision VimbaX SDK (Linux, C++)
- OpenCV
- Electron (Node.js)
- React

## Building the Camera Server

```sh
mkdir build
cd build
cmake ..
make
```

The server binary will be at `build/VimbaXWebRTCServer`.

## Troubleshooting

- Ensure your camera is connected and recognized by the VimbaX SDK.
- If the Electron app cannot start the server, check the path to `VimbaXWebRTCServer` in [`main.js`](vimbax-electron/main.js).
- For camera issues, run the standalone app in [`vimbax-standalone/`](vimbax-standalone/) for diagnostics.

## License

MIT License

---

**Developed by Allied Vision camera streaming