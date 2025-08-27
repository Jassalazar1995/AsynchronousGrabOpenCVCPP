import React, { useState, useEffect, useRef } from 'react';

const CameraStream = () => {
  const [isConnected, setIsConnected] = useState(false);
  const [error, setError] = useState(null);
  const [fps, setFps] = useState(0);
  const wsRef = useRef(null);
  const imgRef = useRef(null);
  const fpsCounterRef = useRef({ lastTime: Date.now(), frames: 0 });

  useEffect(() => {
    connectToServer();
    return () => {
      if (wsRef.current) {
        wsRef.current.close();
      }
    };
  }, []);

  const connectToServer = () => {
    try {
      const ws = new WebSocket('ws://localhost:8080');
      wsRef.current = ws;

      ws.onopen = () => {
        setIsConnected(true);
        setError(null);
        console.log('Connected to WebRTC signaling server');
      };

      ws.onmessage = (event) => {
        try {
          const message = JSON.parse(event.data);
          
          if (message.type === 'frame') {
            if (imgRef.current) {
              imgRef.current.src = message.data;
              updateFPS();
            }
          }
        } catch (err) {
          console.error('Error parsing message:', err);
        }
      };

      ws.onclose = () => {
        setIsConnected(false);
        setTimeout(() => {
          if (!wsRef.current || wsRef.current.readyState === WebSocket.CLOSED) {
            connectToServer();
          }
        }, 3000);
      };

      ws.onerror = (err) => {
        setError('WebSocket connection error');
        console.error('WebSocket error:', err);
      };

    } catch (err) {
      setError('Failed to connect to camera server');
      console.error('Connection error:', err);
    }
  };

  const updateFPS = () => {
    const now = Date.now();
    const counter = fpsCounterRef.current;
    counter.frames++;

    if (now - counter.lastTime >= 1000) {
      setFps(counter.frames);
      counter.frames = 0;
      counter.lastTime = now;
    }
  };

  const takeSnapshot = () => {
    if (imgRef.current) {
      const canvas = document.createElement('canvas');
      const ctx = canvas.getContext('2d');
      
      canvas.width = imgRef.current.naturalWidth;
      canvas.height = imgRef.current.naturalHeight;
      
      ctx.drawImage(imgRef.current, 0, 0);
      
      const link = document.createElement('a');
      link.download = `snapshot_${Date.now()}.png`;
      link.href = canvas.toDataURL('image/png');
      link.click();
    }
  };

  return (
    <div style={{ padding: '20px', fontFamily: 'Arial, sans-serif' }}>
      <h1>VimbaX Camera Stream</h1>
      
      <div style={{ marginBottom: '20px' }}>
        Status: <span style={{ color: isConnected ? 'green' : 'red' }}>
          {isConnected ? 'Connected' : 'Disconnected'}
        </span>
        {isConnected && <span style={{ marginLeft: '20px' }}>FPS: {fps}</span>}
      </div>

      {error ? (
        <div style={{ color: 'red', marginBottom: '20px' }}>
          <p>{error}</p>
          <button onClick={connectToServer}>Retry Connection</button>
        </div>
      ) : !isConnected ? (
        <p>Connecting to camera server...</p>
      ) : (
        <div>
          <img
            ref={imgRef}
            alt="Camera Stream"
            style={{ maxWidth: '100%', maxHeight: '80vh', border: '1px solid #ccc' }}
          />
          <div style={{ marginTop: '10px' }}>
            <button onClick={takeSnapshot} style={{ marginRight: '10px' }}>
              Take Snapshot
            </button>
            <button onClick={connectToServer}>
              Reconnect
            </button>
          </div>
        </div>
      )}
    </div>
  );
};

export default CameraStream;