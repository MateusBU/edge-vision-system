#include <libcamera/libcamera.h>
#include <iostream>

int main()
{
    libcamera::CameraManager cameraManager;

    int ret = cameraManager.start();

    if(ret)
    {
        std::cerr << "Failed to start CameraManager\n";
        return 1;
    }

    const auto cameras = cameraManager.cameras();

    if(cameras.empty())
    {
        std::cerr << "No cameras detected!\n";

        cameraManager.stop();
        return 1;
    }

    std::cout << "Detected cameras: " << cameras.size() << "\n";

    for(const auto &camera : cameras)
    {
        std::cout << "Camera ID: " << camera->id() << "\n";
    }

    cameraManager.stop();
    return 0;
}