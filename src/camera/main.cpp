// --------------------//
//  INCLUDES
// --------------------//

#include "capture.hpp"

#include <iostream>


// --------------------//
//  VARS
// --------------------//


// --------------------//
//  FUNCTIONS
// --------------------//

// --------------------//
//  GLOBAL FUNCTIONS
// --------------------//

int main()
{
    CameraCapture camera;

    std::cout << "Initializing camera...\n";

    if(!camera.initialize())
    {
        std::cerr << "Failed to initialize CameraManager\n";
        return 1;
    }

    std::cout << "Starting frame acquisition...\n";
    if(!camera.startCapture())
    {
        std::cerr << "Frame acquisition failed\n";
        return 1;
    }
    
    std::cout << "Camera acquisition finished successfully\n";
    return 0;
}
