// --------------------//
//  INCLUDES
// --------------------//

#include "capture.hpp"

#include <iostream>
#include <chrono>

// --------------------//
//  INCLUDES
// --------------------//
#define WIDTH 640
#define HEIGHT 480
// --------------------//
//  VARS
// --------------------//

using namespace libcamera;
using namespace std::chrono_literals;


// --------------------//
//  FUNCTIONS
// --------------------//

static void requestComplete(Request *request);
// --------------------//
//  GLOBAL FUNCTIONS
// --------------------//
CameraCapture::CameraCapture() 
    : frameCount(0),
      initialized(false),
      capturing(false)
{

}

CameraCapture::~CameraCapture() 
{
    stopCapture();
}

bool CameraCapture::initialize()
{ 
    //1. Initialize CameraManager

    int ret = cameraManager.start();
    if(ret < 0)
    {
        std::cerr << "Failed to start CameraManager\n";
        return false;
    }

    managerStarted = true;

    // 2. Find available cameras
    auto cameras = cameraManager.cameras();
    if(cameras.empty())
    {
        std::cerr << "No cameras detected\n";
        stopCapture();
        return false;
    }
    
    // 3. Select camera
    camera = cameras[0];
    std::cout << "Selected camera: " << camera->id() << "\n";

    // 4. Acquire camera
    ret = camera->acquire();

    if(ret < 0)
    {
        std::cerr << "Failed to acquire camera\n";
        stopCapture();
        return false;
    }

    cameraAcquired = true;

    // 5. Generate camera configuration
    auto config = camera->generateConfiguration({StreamRole::Viewfinder});

    if(!config)
    {
        std::cerr << "Failed to generate configuration\n";
        stopCapture();
        return false;
    }

    StreamConfiguration &streamConfig = config->at(0);

    streamConfig.size.width = WIDTH;
    streamConfig.size.height = HEIGHT;

    // 6. Validate Configuration
    auto validationStatus = config->validate();

    if(validationStatus == CameraConfiguration::Invalid)
    {
        std :: cerr << "Invalid camera configuration\n";
        stopCapture();
        return false;
    }

    std::cout << "Camera configuration: " << streamConfig.toString() << "\n";

    // 7. Apply configuration
    ret = camera->configure(config.get());

    if(ret < 0)
    {
        std::cerr << "Failed to configure camera\n";
        stopCapture();
        return false;
    }

    // 8. Allocate frame buffers
    auto allocator = std::make_unique<FrameBufferAllocator>(camera);

    Stream *stream = streamConfig.stream();

    ret = allocator->allocate(stream);
    
    if(ret < 0)
    {
        std::cerr << "Failed to allocate buffers\n";
        stopCapture();
        return false;
    }

    const auto &buffers = allocator->buffers(stream);

    //9. Create capture requests
    std::vector<std::unique_ptr<Request>> newRequests;

    for(const auto &buffer: buffers)
    {
        auto request = camera->createRequest();

        if(!request)
        {
            std::cerr << "Failed to create request\n";
            allocator->free(stream);
            stopCapture();
            return false;
        }

        ret = request->addBuffer(stream, buffer.get());

        if(ret < 0)
        {
            std::cerr << "Failed to attach buffer\n";
            allocator->free(stream);
            stopCapture();
            return false;
        }

        newRequests.push_back(std::move(request));
    }

    // Keep resources alive during capture
    // These are stored as class members in the header
    this->config = std::move(config);
    this->stream = stream;
    this->allocator = std::move(allocator);
    this->requests = std::move(newRequests);

    initialized = true;
    
    return true;
}

bool CameraCapture::startCapture()
{
   
    if(!initialized)
    {
        std::cerr << "Camera is not initialized\n";
        return false;
    }

    constexpr unsigned int TARGET_FRAMES = 10;   
    
    frameCount = 0;
    captureError = false;

    // 1. Connect callback
    camera->requestCompleted.connect(this, &CameraCapture::requestComplete);

    callbackConnected = true;

    // 2. Start camera
    int ret = camera->start();

    if(ret < 0)
    {
        std::cerr << "Failed to start camera\n";
        stopCapture();
        return false;
    }

    capturing = true;

    //3. Queue initial request
    for(auto &request : requests)
    {
        ret = camera->queueRequest(request.get());

        if(ret < 0)
        {
            std::lock_guard<std::mutex> lock(mutex);
            std::cout << "Failed to queue request\n";
            captureError = true;
            break;
        }
    }

    //4. Wait for captured frames
    auto startTime = std::chrono::steady_clock::now();

    std::unique_lock<std::mutex> lock(mutex);

    condition.wait_for(
        lock,
        std::chrono::seconds(10),
        [this] {
            return frameCount >= TARGET_FRAMES || captureError;
        }
    );

    auto endTime = std::chrono::steady_clock::now();

    double elapsedSeconds = std::chrono::duration<double>(endTime - startTime).count();

    
    //5. Display results
    std::cout << "\n----------\nCAPTURE COMPLETED\n----------\n";
    
    lock.unlock();
    std::cout << "Frames captured: " << getFrameCount() << "\n";
    std::cout << "Elapsed captured: " << elapsedSeconds << "\n";

    if(elapsedSeconds > 0)
    {
        double fps = getFrameCount() / elapsedSeconds;
        std::cout << "Avarage FPS: " << fps << "\n";
    }
    
    //6. Stop camera and release resources
    stopCapture();
    
    bool success = !captureError && (getFrameCount() >= TARGET_FRAMES);
    
        std::cout << "success: " << success << "\n";
        std::cout << "captureError: " << captureError << "\n";
    return success;
}

// Callback executed when a request completes
void CameraCapture::requestComplete(Request *request)
{
    if(request->status() == Request::RequestCancelled)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex);

    ++frameCount;

    //REuse the request while more frames are needed
    if(frameCount < 10)
    {
        request->reuse(Request::ReuseBuffers);

        int ret = camera->queueRequest(request);

        if(ret < 0)
        {
            std::cout << "Failed: " << frameCount << "\n";
            captureError = true;
        }
    }

    condition.notify_one();
}

void CameraCapture::stopCapture()
{
    if(capturing && camera)
    {
        camera->stop();
        capturing = false;
    }

    if(callbackConnected && camera)
    {
        camera->requestCompleted.disconnect(this, &CameraCapture::requestComplete);
        callbackConnected = false;
    }

    requests.clear();

    if(allocator && stream)
    {
        allocator->free(stream);
    }

    allocator.reset();
    stream = nullptr;
    config.reset();

    if(cameraAcquired && camera)
    {
        camera->release();
        cameraAcquired = false;
    }
    camera.reset();

    if(managerStarted)
    {
        cameraManager.stop();
        managerStarted = false;
    }
    initialized = false;
}

unsigned int CameraCapture::getFrameCount() const
{
    std::lock_guard<std::mutex> lock(mutex);
    return frameCount;
    
}
// --------------------//
//  LOCAL FUNCTIONS
// --------------------//