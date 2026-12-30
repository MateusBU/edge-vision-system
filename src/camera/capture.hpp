#ifndef CAPTURE_HPP
#define CAPTURE_HPP

#include <libcamera/libcamera.h>
#include <libcamera/framebuffer_allocator.h>

#include <memory>
#include <vector>
#include <mutex>
#include <condition_variable>

class CameraCapture
{
    public:
    CameraCapture();
    ~CameraCapture();

    bool initialize();

    bool startCapture();

    void stopCapture();

    unsigned int getFrameCount() const;

    private:
    std::shared_ptr<libcamera::Camera> camera;
    
    libcamera::CameraManager cameraManager;

    std::unique_ptr<libcamera::CameraConfiguration> config;

    std::unique_ptr<libcamera::FrameBufferAllocator> allocator;

    std::vector<std::unique_ptr<libcamera::Request>> requests;

    libcamera::Stream *stream = nullptr;

    mutable std::mutex mutex;
    std::condition_variable condition;

    unsigned int frameCount = 0;

    bool captureError = false;
    bool initialized = false;
    bool capturing = false;


    bool managerStarted = false;
    bool cameraAcquired = false;
    bool callbackConnected = false;
    
    void requestComplete(libcamera::Request *request);
};

#endif
