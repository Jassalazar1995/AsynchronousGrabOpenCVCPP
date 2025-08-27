#include <iostream>
#include <iomanip>
#include <opencv2/opencv.hpp>
#include <VmbCPP/VmbCPP.h>
#include <chrono>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>

using namespace VmbCPP;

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
                
                // Remove old frames if queue is full
                while (frameQueue.size() >= MAX_QUEUE_SIZE)
                {
                    frameQueue.pop();
                }
                
                frameQueue.push(cvFrame.clone());
                frameReady.notify_one();
            }
        }
        else
        {
            std::cout << "Incomplete frame, status: " << status << std::endl;
        }
        
        // Re-queue the frame for continuous acquisition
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
        
        return false; // timeout
    }
    
private:
    bool convertFrameToMat(const FramePtr frame, cv::Mat& cvFrame)
    {
        VmbUchar_t* buffer;
        VmbErrorType err = frame->GetBuffer(buffer);
        if (err != VmbErrorSuccess)
        {
            std::cerr << "Failed to get frame buffer" << std::endl;
            return false;
        }
        
        VmbUint32_t width, height;
        err = frame->GetWidth(width);
        if (err != VmbErrorSuccess) return false;
        
        err = frame->GetHeight(height);
        if (err != VmbErrorSuccess) return false;
        
        VmbPixelFormatType pixelFormat;
        err = frame->GetPixelFormat(pixelFormat);
        if (err != VmbErrorSuccess) return false;
        
        // Convert based on pixel format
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
                std::cout << "Unsupported pixel format: " << std::hex << pixelFormat << std::dec << std::endl;
                // Try to handle as Mono8
                cvFrame = cv::Mat(height, width, CV_8UC1, buffer);
                break;
        }
        
        return !cvFrame.empty();
    }
};

class VimbaOpenCVCamera
{
private:
    VmbSystem& m_vmbSystem;
    CameraPtr m_camera;
    std::shared_ptr<OpenCVFrameObserver> m_frameObserver;
    
    void adjustPacketSize()
    {
        StreamPtrVector streams;
        VmbErrorType err = m_camera->GetStreams(streams);
        if (err != VmbErrorSuccess || streams.empty())
        {
            std::cout << "Could not get stream modules for packet size adjustment" << std::endl;
            return;
        }
        
        FeaturePtr feature;
        err = streams[0]->GetFeatureByName("GVSPAdjustPacketSize", feature);
        if (err == VmbErrorSuccess)
        {
            std::cout << "Adjusting packet size..." << std::endl;
            err = feature->RunCommand();
            if (err == VmbErrorSuccess)
            {
                bool commandDone = false;
                do
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    if (feature->IsCommandDone(commandDone) != VmbErrorSuccess)
                    {
                        break;
                    }
                } while (!commandDone);
                std::cout << "Packet size adjustment completed" << std::endl;
            }
            else
            {
                std::cout << "Error while executing GVSPAdjustPacketSize: " << err << std::endl;
            }
        }
    }
    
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
        
        if (cameraId != nullptr)
        {
            err = m_vmbSystem.GetCameraByID(cameraId, m_camera);
            if (err != VmbErrorSuccess)
            {
                m_vmbSystem.Shutdown();
                throw std::runtime_error("Camera with ID '" + std::string(cameraId) + "' not found, err=" + std::to_string(err));
            }
        }
        else
        {
            m_camera = cameras[0];
        }
        
        err = m_camera->Open(VmbAccessModeFull);
        if (err != VmbErrorSuccess)
        {
            m_vmbSystem.Shutdown();
            throw std::runtime_error("Could not open camera, err=" + std::to_string(err));
        }
        
        std::string cameraName;
        if (m_camera->GetName(cameraName) == VmbErrorSuccess)
        {
            std::cout << "Opened camera: " << cameraName << std::endl;
        }
        
        // Try to adjust packet size for GigE cameras
        adjustPacketSize();
        
        // Configure pixel format
        configureCamera();
        
        // Create frame observer
        m_frameObserver = std::make_shared<OpenCVFrameObserver>(m_camera);
    }
    
    ~VimbaOpenCVCamera()
    {
        try
        {
            stop();
        }
        catch (const std::exception& e)
        {
            std::cout << "Error during cleanup: " << e.what() << std::endl;
        }
        
        if (m_camera)
        {
            m_camera->Close();
        }
        m_vmbSystem.Shutdown();
    }
    
    void configureCamera()
    {
        FeaturePtr feature;
        
        // Enable auto exposure
        if (m_camera->GetFeatureByName("ExposureAuto", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("Continuous") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto exposure (Continuous)" << std::endl;
            }
            else if (feature->SetValue("Once") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto exposure (Once)" << std::endl;
            }
            else
            {
                std::cout << "Auto exposure not supported, using manual" << std::endl;
            }
        }
        
        // Enable auto gain
        if (m_camera->GetFeatureByName("GainAuto", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("Continuous") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto gain (Continuous)" << std::endl;
            }
            else if (feature->SetValue("Once") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto gain (Once)" << std::endl;
            }
            else
            {
                std::cout << "Auto gain not supported, using manual" << std::endl;
            }
        }
        
        // Set auto white balance if available
        if (m_camera->GetFeatureByName("BalanceWhiteAuto", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("Continuous") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto white balance" << std::endl;
            }
            else if (feature->SetValue("Once") == VmbErrorSuccess)
            {
                std::cout << "Enabled auto white balance (Once)" << std::endl;
            }
        }
        
        // Try to set pixel format to RGB8, fallback to others
        if (m_camera->GetFeatureByName("PixelFormat", feature) == VmbErrorSuccess)
        {
            if (feature->SetValue("RGB8") == VmbErrorSuccess)
            {
                std::cout << "Set pixel format to RGB8" << std::endl;
            }
            else if (feature->SetValue("BGR8") == VmbErrorSuccess)
            {
                std::cout << "Set pixel format to BGR8" << std::endl;
            }
            else if (feature->SetValue("Mono8") == VmbErrorSuccess)
            {
                std::cout << "Set pixel format to Mono8" << std::endl;
            }
            else
            {
                std::cout << "Using default pixel format" << std::endl;
            }
        }
        
        // Get image dimensions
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
        
        // Display current exposure and gain values after auto setup
        std::this_thread::sleep_for(std::chrono::milliseconds(500)); // Give auto features time to adjust
        
        if (m_camera->GetFeatureByName("ExposureTime", feature) == VmbErrorSuccess)
        {
            double exposureTime;
            if (feature->GetValue(exposureTime) == VmbErrorSuccess)
            {
                std::cout << "Current exposure time: " << std::fixed << std::setprecision(2) << exposureTime << " μs" << std::endl;
            }
        }
        else if (m_camera->GetFeatureByName("ExposureTimeAbs", feature) == VmbErrorSuccess)
        {
            double exposureTime;
            if (feature->GetValue(exposureTime) == VmbErrorSuccess)
            {
                std::cout << "Current exposure time: " << std::fixed << std::setprecision(2) << exposureTime << " μs" << std::endl;
            }
        }
        
        if (m_camera->GetFeatureByName("Gain", feature) == VmbErrorSuccess)
        {
            double gain;
            if (feature->GetValue(gain) == VmbErrorSuccess)
            {
                std::cout << "Current gain: " << std::fixed << std::setprecision(2) << gain << " dB" << std::endl;
            }
        }
        else if (m_camera->GetFeatureByName("GainRaw", feature) == VmbErrorSuccess)
        {
            VmbInt64_t gain;
            if (feature->GetValue(gain) == VmbErrorSuccess)
            {
                std::cout << "Current gain (raw): " << gain << std::endl;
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
        std::cout << "Started continuous image acquisition" << std::endl;
    }
    
    void stop()
    {
        if (m_camera)
        {
            VmbErrorType err = m_camera->StopContinuousImageAcquisition();
            if (err != VmbErrorSuccess)
            {
                std::cout << "Warning: Could not stop acquisition cleanly, err=" << err << std::endl;
            }
            else
            {
                std::cout << "Stopped image acquisition" << std::endl;
            }
        }
    }
    
    bool getFrame(cv::Mat& frame, int timeoutMs = 1000)
    {
        return m_frameObserver->getLatestFrame(frame, timeoutMs);
    }
};

int main(int argc, char* argv[])
{
    std::cout << "////////////////////////////////////////////////////\n";
    std::cout << "/// VimbaX Async Grab with OpenCV Example ///\n";
    std::cout << "////////////////////////////////////////////////////\n\n";
    
    try
    {
        // Initialize camera (use first available or specify ID)
        const char* cameraId = (argc > 1) ? argv[1] : nullptr;
        VimbaOpenCVCamera camera(cameraId);
        
        // Start acquisition
        camera.start();
        
        // Create OpenCV window
        const std::string windowName = "VimbaX Camera Stream - Press ESC to exit, S to save";
        cv::namedWindow(windowName, cv::WINDOW_AUTOSIZE);
        
        cv::Mat frame;
        bool running = true;
        int frameCount = 0;
        auto startTime = std::chrono::steady_clock::now();
        
        std::cout << "Starting video display. Press ESC to exit, S to save frame." << std::endl;
        
        while (running)
        {
            if (camera.getFrame(frame, 1000))
            {
                // Resize for display if image is too large
                cv::Mat displayFrame;
                if (frame.cols > 1280)
                {
                    double scale = 1280.0 / frame.cols;
                    cv::resize(frame, displayFrame, cv::Size(), scale, scale);
                }
                else
                {
                    displayFrame = frame;
                }
                
                cv::imshow(windowName, displayFrame);
                frameCount++;
                
                // Show FPS every 30 frames
                if (frameCount % 30 == 0)
                {
                    auto currentTime = std::chrono::steady_clock::now();
                    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - startTime);
                    if (elapsed.count() > 0)
                    {
                        double fps = 30000.0 / elapsed.count();
                        std::cout << "Frame " << frameCount << ", FPS: " << std::fixed << std::setprecision(1) << fps << std::endl;
                    }
                    startTime = currentTime;
                }
            }
            else
            {
                std::cout << "Frame timeout" << std::endl;
            }
            
            // Handle key presses
            int key = cv::waitKey(1);
            if (key == 27) // ESC
            {
                running = false;
            }
            else if (key == 's' || key == 'S')
            {
                if (!frame.empty())
                {
                    std::string filename = "vimba_frame_" + std::to_string(frameCount) + ".jpg";
                    cv::imwrite(filename, frame);
                    std::cout << "Saved frame as: " << filename << std::endl;
                }
            }
        }
        
        cv::destroyAllWindows();
        std::cout << "Application finished successfully." << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}