import React, { useState, useEffect, useRef } from 'react';
import { Camera, Wifi, WifiOff, Download, RotateCcw, Activity } from 'lucide-react';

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

  const containerStyle = {
    minHeight: '100vh',
    background: 'linear-gradient(135deg, #1e293b 0%, #334155 50%, #1e293b 100%)',
    fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif',
    color: '#f1f5f9',
    padding: '32px 24px',
  };

  const headerStyle = {
    display: 'flex',
    alignItems: 'center',
    gap: '12px',
    marginBottom: '32px',
    fontSize: '28px',
    fontWeight: 'bold',
    color: '#ffffff',
  };

  const statusBarStyle = {
    background: 'rgba(30, 41, 59, 0.6)',
    backdropFilter: 'blur(12px)',
    border: '1px solid rgba(71, 85, 105, 0.3)',
    borderRadius: '12px',
    padding: '24px',
    marginBottom: '32px',
  };

  const statusItemStyle = {
    display: 'flex',
    alignItems: 'center',
    gap: '8px',
    marginRight: '24px',
  };

  const statusBadgeStyle = (connected) => ({
    padding: '4px 12px',
    borderRadius: '20px',
    fontSize: '14px',
    fontWeight: '500',
    backgroundColor: connected ? 'rgba(34, 197, 94, 0.2)' : 'rgba(239, 68, 68, 0.2)',
    color: connected ? '#4ade80' : '#f87171',
    border: `1px solid ${connected ? 'rgba(34, 197, 94, 0.3)' : 'rgba(239, 68, 68, 0.3)'}`,
  });

  const fpsBadgeStyle = {
    padding: '4px 12px',
    borderRadius: '20px',
    fontSize: '14px',
    fontWeight: '500',
    backgroundColor: 'rgba(59, 130, 246, 0.2)',
    color: '#60a5fa',
    border: '1px solid rgba(59, 130, 246, 0.3)',
  };

  const mainCardStyle = {
    background: 'rgba(30, 41, 59, 0.4)',
    backdropFilter: 'blur(12px)',
    border: '1px solid rgba(71, 85, 105, 0.3)',
    borderRadius: '12px',
    overflow: 'hidden',
  };

  const errorContainerStyle = {
    padding: '64px 32px',
    textAlign: 'center',
  };

  const errorCardStyle = {
    background: 'rgba(239, 68, 68, 0.1)',
    border: '1px solid rgba(239, 68, 68, 0.2)',
    borderRadius: '12px',
    padding: '32px',
  };

  const loadingContainerStyle = {
    padding: '64px 32px',
    textAlign: 'center',
  };

  const buttonStyle = (variant = 'primary') => {
    const baseStyle = {
      display: 'flex',
      alignItems: 'center',
      gap: '8px',
      padding: '12px 24px',
      borderRadius: '8px',
      border: 'none',
      fontSize: '14px',
      fontWeight: '500',
      cursor: 'pointer',
      transition: 'all 0.2s ease',
      textDecoration: 'none',
    };

    if (variant === 'primary') {
      return {
        ...baseStyle,
        backgroundColor: '#3b82f6',
        color: '#ffffff',
        boxShadow: '0 4px 6px -1px rgba(59, 130, 246, 0.25)',
      };
    } else if (variant === 'danger') {
      return {
        ...baseStyle,
        backgroundColor: '#ef4444',
        color: '#ffffff',
      };
    } else {
      return {
        ...baseStyle,
        backgroundColor: '#475569',
        color: '#ffffff',
      };
    }
  };

  const videoContainerStyle = {
    position: 'relative',
    background: 'rgba(0, 0, 0, 0.2)',
    display: 'flex',
    alignItems: 'center',
    justifyContent: 'center',
    minHeight: '60vh',
  };

  const videoStyle = {
    maxWidth: '100%',
    maxHeight: '80vh',
    objectFit: 'contain',
    borderRadius: '8px',
    boxShadow: '0 25px 50px -12px rgba(0, 0, 0, 0.8)',
  };

  const fpsOverlayStyle = {
    position: 'absolute',
    top: '16px',
    right: '16px',
    background: 'rgba(0, 0, 0, 0.7)',
    backdropFilter: 'blur(8px)',
    color: '#4ade80',
    padding: '4px 12px',
    borderRadius: '8px',
    fontSize: '14px',
    fontFamily: 'monospace',
    border: '1px solid rgba(34, 197, 94, 0.3)',
  };

  const controlsStyle = {
    padding: '24px',
    background: 'rgba(30, 41, 59, 0.6)',
    borderTop: '1px solid rgba(71, 85, 105, 0.3)',
    display: 'flex',
    gap: '16px',
    justifyContent: 'center',
  };

  const spinnerStyle = {
    width: '32px',
    height: '32px',
    border: '3px solid rgba(59, 130, 246, 0.3)',
    borderTop: '3px solid #3b82f6',
    borderRadius: '50%',
    animation: 'spin 1s linear infinite',
    margin: '16px auto',
  };

  return (
    <div style={containerStyle}>
      <style>
        {`
          @keyframes spin {
            0% { transform: rotate(0deg); }
            100% { transform: rotate(360deg); }
          }
          
          button:hover {
            transform: translateY(-1px);
          }
          
          .primary-button:hover {
            background-color: #2563eb !important;
          }
          
          .danger-button:hover {
            background-color: #dc2626 !important;
          }
          
          .secondary-button:hover {
            background-color: #374151 !important;
          }
        `}
      </style>
      
      {/* Header */}
      <div style={headerStyle}>
        <Camera size={32} color="#60a5fa" />
        VimbaX Camera Stream
      </div>

      {/* Status Bar */}
      <div style={statusBarStyle}>
        <div style={{ display: 'flex', alignItems: 'center', flexWrap: 'wrap', gap: '16px' }}>
          <div style={statusItemStyle}>
            {isConnected ? <Wifi size={20} color="#4ade80" /> : <WifiOff size={20} color="#f87171" />}
            <span style={{ fontSize: '14px', fontWeight: '500', color: '#cbd5e1' }}>Status:</span>
            <span style={statusBadgeStyle(isConnected)}>
              {isConnected ? 'Connected' : 'Disconnected'}
            </span>
          </div>
          
          {isConnected && (
            <div style={statusItemStyle}>
              <Activity size={20} color="#60a5fa" />
              <span style={{ fontSize: '14px', fontWeight: '500', color: '#cbd5e1' }}>FPS:</span>
              <span style={fpsBadgeStyle}>{fps}</span>
            </div>
          )}
        </div>
      </div>

      {/* Main Content */}
      <div style={mainCardStyle}>
        {error ? (
          <div style={errorContainerStyle}>
            <div style={errorCardStyle}>
              <WifiOff size={48} color="#f87171" style={{ margin: '0 auto 16px' }} />
              <p style={{ color: '#f87171', fontSize: '18px', fontWeight: '500', marginBottom: '16px' }}>
                {error}
              </p>
              <button 
                onClick={connectToServer}
                style={buttonStyle('danger')}
                className="danger-button"
              >
                <RotateCcw size={20} />
                Retry Connection
              </button>
            </div>
          </div>
        ) : !isConnected ? (
          <div style={loadingContainerStyle}>
            <Camera size={64} color="#64748b" style={{ margin: '0 auto 16px' }} />
            <p style={{ color: '#94a3b8', fontSize: '18px', marginBottom: '16px' }}>
              Connecting to camera server...
            </p>
            <div style={spinnerStyle}></div>
          </div>
        ) : (
          <div>
            {/* Video Stream */}
            <div style={videoContainerStyle}>
              <img
                ref={imgRef}
                alt="Camera Stream"
                style={videoStyle}
              />
              
              {/* FPS Overlay */}
              {fps > 0 && (
                <div style={fpsOverlayStyle}>
                  {fps} FPS
                </div>
              )}
            </div>
            
            {/* Controls */}
            <div style={controlsStyle}>
              <button 
                onClick={takeSnapshot}
                style={buttonStyle('primary')}
                className="primary-button"
              >
                <Download size={20} />
                Take Snapshot
              </button>
              
              <button 
                onClick={connectToServer}
                style={buttonStyle('secondary')}
                className="secondary-button"
              >
                <RotateCcw size={20} />
                Reconnect
              </button>
            </div>
          </div>
        )}
      </div>
    </div>
  );
};

export default CameraStream;