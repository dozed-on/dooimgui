cmake_minimum_required(VERSION 3.10)
project(dooimgui)

set(CMAKE_CXX_STANDARD 20)

add_executable(dooimgui main.cpp
        utils/screen_capture.cpp
        utils/screen_capture.h)

target_link_libraries(dooimgui dxgi d3d11)
