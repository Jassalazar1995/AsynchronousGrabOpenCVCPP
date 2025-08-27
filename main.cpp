#include <iostream>
#include <iomanip>
#include <opencv2/opencv.hpp>
#include <VmbCPP/VmbCPP.h>
#include <chrono>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#include <json/json.h>

using namespace VmbCPP;

typedef websocketpp::server<websocketpp::config::asio> server;
typedef server::message_ptr message_ptr;

/**
 * \brief Frame observer that converts frames to OpenCV and queues them
 */
class OpenCVFrameObserver : public IFrameObserver
{
private:
    std::queue<cv::Mat> frameQueue;
    std::mutex queueMutex;
    std::condition_variable frameReady;
    static const size_t MAX_QUEUE_SIZE = 3;
    
public:
    OpenCVFrameObserver(CameraPtr camera) : IFrameObserver(camera) {}
    
    void FrameReceived(const FramePtr frame) override
    {
        VmbFrameStatusType status;
        VmbErrorType err = frame->GetReceiveStatus(status);
        
        if (err == VmbErrorSuccess && status == VmbFrameStatusComplete)
        {
            cv::Mat cvFrame;
            if (convertFrameToMat(frame, cvFrame))
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                
                while (frameQueue.size() >= MAX_QUEUE_SIZE)
                {
                    frameQueue.pop();
                }
                
                frameQueue.push(cvFrame.clone());
                frameReady.notify_one();
            }
        }
        
        m_pCamera->QueueFrame(frame);
    }
    
    bool getLatestFrame(cv::Mat& frame, int timeoutMs = 1000)
    {
        std::unique_lock<std::mutex> lock(queueMutex);
        
        if (frameReady.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] { return !frameQueue.empty(); }))
        {
            frame = frameQueue.front();
            frameQueue.pop();
            return true;
        }
        
        return false;
    }
    
private:
    bool convertFrameToMat(const FramePtr frame, cv::Mat& cvFrame)
    {
        VmbUchar_t* buffer;
        VmbErrorType err = frame->GetBuffer(buffer);
        if (err != VmbErrorSuccess) return false;
        
        VmbUint32_t width, height;
        err = frame->GetWidth(width);
        if (err != VmbErrorSuccess) return false;
        
        err = frame->GetHeight(height);
        if (err != VmbErrorSuccess) return false;
        
        VmbPixelFormatType pixelFormat;
        err = frame->GetPixelFormat(pixelFormat);
        if (err != VmbErrorSuccess) return false;
        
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

class WebRTCSignalingServer
{
private:
    server m_server;
    std::thread m_serverThread;
    std::set<websocketpp::connection_hdl, std::owner_less<websocketpp::connection_hdl>> m_connections;
    std::mutex m_connectionMutex;
    
public:
    WebRTCSignalingServer()
    {
        m_server.set_access_channels(websocketpp::log::alevel::all ^ websocketpp::log::alevel::frame_payload);
        m_server.init_asio();
        
        m_server.set_message_handler([this](websocketpp::connection_hdl hdl, message_ptr msg) {
            handleMessage(hdl, msg);
        });
        
        m_server.set_open_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lock(m_connectionMutex);
            m_connections.insert(hdl);
            std::cout << "WebRTC client connected" << std::endl;
        });
        
        m_server.set_close_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lock(m_connectionMutex);
            m_connections.erase(hdl);
            std::cout << "WebRTC client disconnected" << std::endl;
        });
    }
    
    void start(int port = 8080)
    {
        m_server.listen(port);
        m_server.start_accept();
        
        m_serverThread = std::thread([this]() {
            std::cout << "WebRTC signaling server started on port 8080" << std::endl;
            m_server.run();
        });
    }
    
    void stop()
    {
        m_server.stop();
        if (m_serverThread.joinable())
        {
            m_serverThread.join();
        }
    }
    
    void broadcastFrame(const cv::Mat& frame)
    {
        if (frame.empty()) return;
        
        // Encode frame as JPEG
        std::vector<uchar> buffer;
        std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 80};
        cv::imencode(".jpg", frame, buffer, params);
        
        // Convert to base64
        std::string encoded = base64_encode(buffer.data(), buffer.size());
        std::string dataUrl = "data:image/jpeg;base64," + encoded;
        
        // Create JSON message
        Json::Value message;
        message["type"] = "frame";
        message["data"] = dataUrl;
        
        Json::StreamWriterBuilder builder;
        std::string jsonString = Json::writeString(builder, message);
        
        // Broadcast to all connected clients
        std::lock_guard<std::mutex> lock(m_connectionMutex);
        for (auto& connection : m_connections)
        {
            try
            {
                m_server.send(connection, jsonString, websocketpp::frame::opcode::text);
            }
            catch (const std::exception& e)
            {
                std::cout << "Failed to send frame to client: " << e.what() << std::endl;
            }
        }
    }
    
private:
    void handleMessage(websocketpp::connection_hdl hdl, message_ptr msg)
    {
        try
        {
            Json::Value root;
            Json::Reader reader;
            
            if (reader.parse(msg->get_payload(), root))
            {
                std::string type = root["type"].asString();
                
                if (type == "offer" || type == "answer" || type == "ice-candidate")
                {
                    // Forward WebRTC signaling messages to other clients
                    std::lock_guard<std::mutex> lock(m_connectionMutex);
                    for (auto& connection : m_connections)
                    {
                        if (connection.lock() != hdl.lock())
                        {
                            m_server.send(connection, msg->get_payload(), websocketpp::frame::opcode::text);
                        }
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            std::cout << "Error handling message: " << e.what() << std::endl;
        }
    }
    
    std::string base64_encode(unsigned char const* bytes_to_encode, unsigned int in_len)
    {
        std::string ret;
        int i = 0;
        int j = 0;
        unsigned char char_array_3[3];
        unsigned char char_array_4[4];
        
        const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        
        while (in_len--)
        {
            char_array_3[i++] = *(bytes_to_encode++);
            if (i == 3)
            {
                char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
                char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
                char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
                char_array_4[3] = char_array_3[2] & 0x3f;
                
                for(i = 0; (i <4) ; i++)
                    ret += chars[char_array_4[i]];
                i = 0;
            }
        }
        
        if (i)
        {
            for(j = i; j < 3; j++)
                char_array_3[j] = '\0';
                
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;
            
            for (j = 0; (j < i + 1); j++)
                ret += chars[char_array_4[j]];
                
            while((i++ < 3))
                ret += '=';
        }
        
        return ret;
    }
};

class VimbaOpenCVCamera
{
private:
    VmbSystem& m_vmbSystem;
    CameraPtr m_camera;
    std::shared_ptr<OpenCVFrameObserver> m_frameObserver;
    
public:
    VimbaOpenCVCamera(const char* cameraId = nullptr) : m_vmbSystem(VmbSystem::GetInstance())
    {
        VmbErrorType err = m_vmbSystem.Startup();
        if (err != VmbErrorSuccess)
        {
            throw std::runtime_error("Could not start VmbCPP API, err=" + std::to_string(err));
        }
        
        CameraPtrVector cameras;
        err = m_vmbSystem.GetCameras(cameras);
        if (err != VmbErrorSuccess)
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("Could not get cameras, err=" + std::to_string(err));
        }
        
        if (cameras.empty())
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("No cameras found");
        }
        
        m_camera = cameraId ? getCameraById(cameras, cameraId) : cameras[0];
        
        err = m_camera->Open(VmbAccessModeFull);
        if (err != VmbErrorSuccess)
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("Could not open camera, err=" + std::to_string(err));
        }
        
        configureCamera();
        m_frameObserver = std::make_shared<OpenCVFrameObserver>(m_camera);
    }
    
    ~VimbaOpenCVCamera()
    {
        stop();
        if (m_camera) m_camera->Close();
        m_vmbSystem.Shutdown();
    }
    
    void configureCamera()
    {
        FeaturePtr feature;
        
        if (m_camera->GetFeatureByName("PixelFormat", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("RGB8") == VmbErrorSuccess)
            {
                std::cout << "Set pixel format to RGB8" << std::endl;
            }
            else if (feature->SetValue("Mono8") == VmbErrorSuccess)
            {
                std::cout << "Set pixel format to Mono8" << std::endl;
            }
        }
        
        VmbInt64_t width, height;
        if (m_camera->GetFeatureByName("Width", feature) == VmbErrorSuccess &&
            feature->GetValue(width) == VmbErrorSuccess)
        {
            if (m_camera->GetFeatureByName("Height", feature) == VmbErrorSuccess &&
                feature->GetValue(height) == VmbErrorSuccess)
            {
                std::cout << "Image size: " << width << "x" << height << std::endl;
            }
        }
    }
    
    void start()
    {
        VmbErrorType err = m_camera->StartContinuousImageAcquisition(5, m_frameObserver);
        if (err != VmbErrorSuccess)
        {
            throw std::runtime_error("Could not start acquisition, err=" + std::to_string(err));
        }
        std::cout << "Started camera acquisition" << std::endl;
    }
    
    void stop()
    {
        if (m_camera)
        {
            m_camera->StopContinuousImageAcquisition();
        }
    }
    
    bool getFrame(cv::Mat& frame, int timeoutMs = 1000)
    {
        return m_frameObserver->getLatestFrame(frame, timeoutMs);
    }
    
private:
    CameraPtr getCameraById(const CameraPtrVector& cameras, const char* cameraId)
    {
        for (auto& camera : cameras)
        {
            std::string id;
            if (camera->GetID(id) == VmbErrorSuccess && id == cameraId)
            {
                return camera;
            }
        }
        throw std::runtime_error("Camera with ID '" + std::string(cameraId) + "' not found");
    }
};

int main(int argc, char* argv[])
{
    std::cout << "////////////////////////////////////////////////////\n";
    std::cout << "/// VimbaX WebRTC Streaming Server ///\n";
    std::cout << "////////////////////////////////////////////////////\n\n";
    
    try
    {
        const char* cameraId = (argc > 1) ? argv[1] : nullptr;
        VimbaOpenCVCamera camera(cameraId);
        WebRTCSignalingServer server;
        
        camera.start();
        server.start();
        
        cv::Mat frame;
        int frameCount = 0;
        auto startTime = std::chrono::steady_clock::now();
        
        std::cout << "Streaming started. Connect your React app to ws://localhost:8080" << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl;
        
        while (true)
        {
            if (camera.getFrame(frame, 1000))
            {
                // Resize if too large for streaming
                cv::Mat streamFrame;
                if (frame.cols > 1280)
                {
                    double scale = 1280.0 / frame.cols;
                    cv::resize(frame, streamFrame, cv::Size(), scale, scale);
                }
                else
                {
                    streamFrame = frame;
                }
                
                server.broadcastFrame(streamFrame);
                frameCount++;
                
                if (frameCount % 60 == 0)
                {
                    auto currentTime = std::chrono::steady_clock::now();
                    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - startTime);
                    if (elapsed.count() > 0)
                    {
                        double fps = 60000.0 / elapsed.count();
                        std::cout << "Streaming FPS: " << std::fixed << std::setprecision(1) << fps << std::endl;
                    }
                    startTime = currentTime;
                }
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(33)); // ~30 FPS
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}