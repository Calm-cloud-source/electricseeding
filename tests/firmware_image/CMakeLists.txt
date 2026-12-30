# 说明：构建 firmware_image 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(firmware_image_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt5 REQUIRED COMPONENTS Core)
add_executable(firmware_image_test test_firmware_image.cpp ../../src/firmwareimage.cpp)
target_include_directories(firmware_image_test PRIVATE ../../src)
target_link_libraries(firmware_image_test PRIVATE Qt5::Core)
