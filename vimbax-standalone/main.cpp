#include <iostream>
#include <iomanip>
#include <opencv2/opencv.hpp>
#include <VmbCPP/VmbCPP.h>
#include <chrono>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <crow.h>

using namespace VmbCPP;

// Embedded HTML page
const char* HTML_PAGE = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>VimbaX Camera Stream</title>
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body { 
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            color: white;
            min-height: 100vh;
            display: flex;
            flex-direction: column;
        }
        .header {
            background: rgba(0,0,0,0.2);
            padding: 20px;
            text-align: center;
            backdrop-filter: blur(10px);
            border-bottom: 1px solid rgba(255,255,255,0.1);
        }
        .main-content {
            flex: 1;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            padding: 20px;
        }
        .status-bar {
            background: rgba(0,0,0,0.3);
            padding: 15px 20px;
            display: flex;
            justify-content: space-between;
            align-items: center;
            backdrop-filter: blur(10px);
        }
        .status-item {
            display: flex;
            align-items: center;
            gap: 8px;
        }
        .status-dot {
            width: 12px;
            height: 12px;
            border-radius: 50%;
            background: #ef4444;
            animation: pulse 2s infinite;
        }
        .status-dot.connected {
            background: #10b981;
        }
        @keyframes pulse {
            0%, 100% { opacity: 1; }
            50% { opacity: 0.5; }
        }
        .camera-container {
            max-width: 95%;
            max-height: 70vh;
            background: rgba(255,255,255,0.1);
            border-radius: 15px;
            padding: 20px;
            box-shadow: 0 8px 32px rgba(0,0,0,0.3);
        }
        .camera-stream {
            width: 100%;
            height: auto;
            border-radius: 10px;
            box-shadow: 0 4px 20px rgba(0,0,0,0.3);
        }
        .controls {
            margin-top: 20px;
            display: flex;
            gap: 15px;
            justify-content: center;
        }
        .btn {
            background: linear-gradient(45deg, #667eea, #764ba2);
            border: none;
            color: white;
            padding: 12px 24px;
            border-radius: 25px;
            cursor: pointer;
            font-size: 14px;
            font-weight: 600;
            transition: all 0.3s ease;
            box-shadow: 0 4px 15px rgba(0,0,0,0.2);
        }
        .btn:hover {
            transform: translateY(-2px);
            box-shadow: 0 6px 20px rgba(0,0,0,0.3);
        }
        .btn:active {
            transform: translateY(0);
        }
        .loading {
            text-align: center;
            opacity: 0.8;
        }
        .loading-spinner {
            border: 3px solid rgba(255,255,255,0.3);
            border-top: 3px solid #fff;
            border-radius: 50%;
            width: 40px;
            height: 40px;
            animation: spin 1s linear infinite;
            margin: 20px auto;
        }
        @keyframes spin {
            0% { transform: rotate(0deg); }
            100% { transform: rotate(360deg); }
        }
        .error {
            background: rgba(239, 68, 68, 0.2);
            border: 1px solid rgba(239, 68, 68, 0.5);
            padding: 20px;
            border-radius: 10px;
            text-align: center;
            margin: 20px;
        }
    </style>
</head>
<body>
    <div class="header">
        <h1>🎥 VimbaX Camera Stream</h1>
        <p>Professional Industrial Camera Interface</p>
    </div>
    
    <div class="status-bar">
        <div class="status-item">
            <div class="status-dot" id="connectionStatus"></div>
            <span>Connection: <span id="connectionText">Disconnected</span></span>
        </div>
        <div class="status-item">
            <span>FPS: <span id="fpsCounter">0</span></span>
        </div>
        <div class="status-item">
            <span>Frames: <span id="frameCounter">0</span></span>
        </div>
    </div>

    <div class="main-content">
        <div class="camera-container" id="cameraContainer" style="display: none;">
            <img id="cameraStream" class="camera-stream" alt="Camera Stream">
            <div class="controls">
                <button class="btn" onclick="takeSnapshot()">📸 Capture Image</button>
                <button class="btn" onclick="reconnect()">🔄 Reconnect</button>
                <button class="btn" onclick="toggleFullscreen()">⛶ Fullscreen</button>
            </div>
        </div>
        
        <div class="loading" id="loadingIndicator">
            <div class="loading-spinner"></div>
            <p>Connecting to camera...</p>
        </div>
        
        <div class="error" id="errorIndicator" style="display: none;">
            <h3>Connection Error</h3>
            <p id="errorMessage">Unable to connect to camera</p>
            <button class="btn" onclick="reconnect()" style="margin-top: 15px;">Try Again</button>
        </div>
    </div>

    <script>
        let frameCount = 0;
        let fpsCount = 0;
        let lastFpsTime = Date.now();
        
        // Update FPS counter
        function updateFPS() {
            fpsCount++;
            const now = Date.now();
            if (now - lastFpsTime >= 1000) {
                document.getElementById('fpsCounter').textContent = fpsCount;
                document.getElementById('frameCounter').textContent = frameCount.toLocaleString();
                fpsCount = 0;
                lastFpsTime = now;
            }
        }

        // Update UI status
        function setConnectionStatus(connected) {
            const dot = document.getElementById('connectionStatus');
            const text = document.getElementById('connectionText');
            
            if (connected) {
                dot.classList.add('connected');
                text.textContent = 'Connected';
            } else {
                dot.classList.remove('connected');
                text.textContent = 'Disconnected';
            }
        }

        // Show/hide UI elements
        function showElement(id, show = true) {
            document.getElementById(id).style.display = show ? 'block' : 'none';
        }

        // Start streaming
        function startStream() {
            fetch('/stream')
                .then(response => {
                    if (response.ok) {
                        setConnectionStatus(true);
                        showElement('loadingIndicator', false);
                        showElement('errorIndicator', false);
                        showElement('cameraContainer', true);
                        
                        // Start image updates
                        updateImage();
                    } else {
                        throw new Error('Stream not available');
                    }
                })
                .catch(error => {
                    console.error('Stream error:', error);
                    showError('Camera stream not available. Make sure camera is connected.');
                });
        }

        // Update camera image
        function updateImage() {
            const img = document.getElementById('cameraStream');
            const timestamp = new Date().getTime();
            img.src = '/frame?' + timestamp;
            img.onload = function() {
                frameCount++;
                updateFPS();
                // Continue updating if connected
                if (document.getElementById('connectionStatus').classList.contains('connected')) {
                    setTimeout(updateImage, 33); // ~30 FPS
                }
            };
            img.onerror = function() {
                console.error('Failed to load frame');
                setConnectionStatus(false);
                showError('Lost connection to camera');
            };
        }

        // Show error message
        function showError(message) {
            document.getElementById('errorMessage').textContent = message;
            showElement('loadingIndicator', false);
            showElement('cameraContainer', false);
            showElement('errorIndicator', true);
            setConnectionStatus(false);
        }

        // Take snapshot
        function takeSnapshot() {
            const img = document.getElementById('cameraStream');
            if (!img.src) return;
            
            const canvas = document.createElement('canvas');
            const ctx = canvas.getContext('2d');
            canvas.width = img.naturalWidth;
            canvas.height = img.naturalHeight;
            ctx.drawImage(img, 0, 0);
            
            const link = document.createElement('a');
            link.download = `vimba_snapshot_${new Date().toISOString().replace(/[:.]/g, '-')}.png`;
            link.href = canvas.toDataURL('image/png');
            link.click();
        }

        // Reconnect to camera
        function reconnect() {
            showElement('loadingIndicator', true);
            showElement('errorIndicator', false);
            showElement('cameraContainer', false);
            setConnectionStatus(false);
            frameCount = 0;
            fpsCount = 0;
            setTimeout(startStream, 1000);
        }

        // Toggle fullscreen
        function toggleFullscreen() {
            const container = document.getElementById('cameraContainer');
            if (document.fullscreenElement) {
                document.exitFullscreen();
            } else {
                container.requestFullscreen();
            }
        }

        // Start when page loads
        window.onload = function() {
            setTimeout(startStream, 500);
        };
    </script>
</body>
</html>
)HTML";

/**
 * Frame observer for VimbaX camera
 */
class CameraFrameObserver : public IFrameObserver
{
private:
    cv::Mat latestFrame;
    std::mutex frameMutex;
    std::atomic<bool> newFrameAvailable{false};
    
public:
    CameraFrameObserver(CameraPtr camera) : IFrameObserver(camera) {}
    
    void FrameReceived(const FramePtr frame) override
    {
        VmbFrameStatusType status;
        if (frame->GetReceiveStatus(status) == VmbErrorSuccess && status == VmbFrameStatusComplete)
        {
            cv::Mat newFrame;
            if (convertFrameToMat(frame, newFrame))
            {
                std::lock_guard<std::mutex> lock(frameMutex);
                latestFrame = newFrame.clone();
                newFrameAvailable = true;
            }
        }
        
        m_pCamera->QueueFrame(frame);
    }
    
    bool getLatestFrame(cv::Mat& frame)
    {
        if (!newFrameAvailable) return false;
        
        std::lock_guard<std::mutex> lock(frameMutex);
        if (!latestFrame.empty())
        {
            frame = latestFrame.clone();
            newFrameAvailable = false;
            return true;
        }
        return false;
    }
    
private:
    bool convertFrameToMat(const FramePtr frame, cv::Mat& cvFrame)
    {
        VmbUchar_t* buffer;
        if (frame->GetBuffer(buffer) != VmbErrorSuccess) return false;
        
        VmbUint32_t width, height;
        if (frame->GetWidth(width) != VmbErrorSuccess) return false;
        if (frame->GetHeight(height) != VmbErrorSuccess) return false;
        
        VmbPixelFormatType pixelFormat;
        if (frame->GetPixelFormat(pixelFormat) != VmbErrorSuccess) return false;
        
        switch (pixelFormat)
        {
            case VmbPixelFormatMono8:
                cvFrame = cv::Mat(height, width, CV_8UC1, buffer);
                break;
            case VmbPixelFormatRgb8:
                cvFrame = cv::Mat(height, width, CV_8UC3, buffer);
                cv::cvtColor(cvFrame, cvFrame, cv::COLOR_RGB2BGR);
                break;
            case VmbPixelFormatBgr8:
                cvFrame = cv::Mat(height, width, CV_8UC3, buffer);
                break;
            default:
                cvFrame = cv::Mat(height, width, CV_8UC1, buffer);
                break;
        }
        
        return !cvFrame.empty();
    }
};

/**
 * VimbaX Camera Controller
 */
class VimbaCameraController
{
private:
    VmbSystem& m_vmbSystem;
    CameraPtr m_camera;
    std::shared_ptr<CameraFrameObserver> m_frameObserver;
    cv::Mat currentFrame;
    std::mutex frameMutex;
    
public:
    VimbaCameraController() : m_vmbSystem(VmbSystem::GetInstance())
    {
        if (m_vmbSystem.Startup() != VmbErrorSuccess)
        {
            throw std::runtime_error("Failed to start VimbaX system");
        }
        
        CameraPtrVector cameras;
        if (m_vmbSystem.GetCameras(cameras) != VmbErrorSuccess || cameras.empty())
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("No cameras found");
        }
        
        m_camera = cameras[0];
        if (m_camera->Open(VmbAccessModeFull) != VmbErrorSuccess)
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("Failed to open camera");
        }
        
        configureCamera();
        m_frameObserver = std::make_shared<CameraFrameObserver>(m_camera);
    }
    
    ~VimbaCameraController()
    {
        stop();
        if (m_camera) m_camera->Close();
        m_vmbSystem.Shutdown();
    }
    
    void configureCamera()
    {
        FeaturePtr feature;
        
        // Set pixel format
        if (m_camera->GetFeatureByName("PixelFormat", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("RGB8") != VmbErrorSuccess)
            {
                feature->SetValue("Mono8");
            }
        }
        
        // Enable auto exposure and gain
        if (m_camera->GetFeatureByName("ExposureAuto", feature) == VmbErrorSuccess)
        {
            feature->SetValue("Continuous");
        }
        
        if (m_camera->GetFeatureByName("GainAuto", feature) == VmbErrorSuccess)
        {
            feature->SetValue("Continuous");
        }
        
        std::cout << "Camera configured successfully" << std::endl;
    }
    
    bool start()
    {
        VmbErrorType err = m_camera->StartContinuousImageAcquisition(5, m_frameObserver);
        if (err != VmbErrorSuccess)
        {
            std::cerr << "Failed to start acquisition: " << err << std::endl;
            return false;
        }
        
        std::cout << "Camera acquisition started" << std::endl;
        return true;
    }
    
    void stop()
    {
        if (m_camera)
        {
            m_camera->StopContinuousImageAcquisition();
        }
    }
    
    bool getCurrentFrame(cv::Mat& frame)
    {
        return m_frameObserver->getLatestFrame(frame);
    }
};

int main()
{
    std::cout << "=== VimbaX Standalone Camera Application ===" << std::endl;
    
    try
    {
        // Initialize camera
        VimbaCameraController camera;
        if (!camera.start())
        {
            return 1;
        }
        
        // Setup HTTP server
        crow::SimpleApp app;
        
        // Serve main page
        CROW_ROUTE(app, "/")([](){
            return crow::response(200, "text/html", HTML_PAGE);
        });
        
        // Stream endpoint
        CROW_ROUTE(app, "/stream")([](){
            return crow::response(200, "text/plain", "OK");
        });
        
        // Frame endpoint
        CROW_ROUTE(app, "/frame")([&camera](){
            cv::Mat frame;
            if (camera.getCurrentFrame(frame))
            {
                // Resize if too large
                if (frame.cols > 1280)
                {
                    double scale = 1280.0 / frame.cols;
                    cv::resize(frame, frame, cv::Size(), scale, scale);
                }
                
                // Encode as JPEG
                std::vector<uchar> buffer;
                std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 85};
                if (cv::imencode(".jpg", frame, buffer, params))
                {
                    std::string image_data(buffer.begin(), buffer.end());
                    crow::response response(200, "image/jpeg", image_data);
                    response.add_header("Cache-Control", "no-cache, no-store, must-revalidate");
                    response.add_header("Pragma", "no-cache");
                    response.add_header("Expires", "0");
                    return response;
                }
            }
            
            return crow::response(404, "No frame available");
        });
        
        // Start server
        std::cout << "Starting web server on http://localhost:8080" << std::endl;
        std::cout << "Open your browser and navigate to: http://localhost:8080" << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl;
        
        app.port(8080).multithreaded().run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
