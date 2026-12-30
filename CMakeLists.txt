cmake_minimum_required(VERSION 3.16)

project(EdgeVisionSystem
    VERSION 1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)

pkg_check_modules(LIBCAMERA REQUIRED
    IMPORTED_TARGET libcamera
)

add_executable(camera_capture
    src/camera/main.cpp
    src/camera/capture.cpp
)

target_link_libraries(camera_capture
    PRIVATE
    PkgConfig::LIBCAMERA
)