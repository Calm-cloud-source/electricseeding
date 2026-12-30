# 说明：构建 controller_ota 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(controller_ota_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Core Widgets)
find_package(Threads REQUIRED)
add_executable(controller_ota_test test_controller_ota.cpp ../../src/controllerotaprotocol.cpp)
target_include_directories(controller_ota_test PRIVATE ../../src)
target_link_libraries(controller_ota_test PRIVATE Qt5::Core)
add_executable(controller_ota_session_test test_controller_ota_session.cpp
    ../../src/controllerotaprotocol.cpp ../../src/controllerotasession.cpp ../../src/controllerotasession.h)
target_include_directories(controller_ota_session_test PRIVATE ../../src)
target_link_libraries(controller_ota_session_test PRIVATE Qt5::Core Threads::Threads)
add_executable(controller_firmware_dialog_test test_controller_firmware_dialog.cpp
    ../../src/controllerfirmwaredialog.cpp ../../src/controllerfirmware.cpp ../../src/firmwareimage.cpp
    ../../src/controllerotasession.cpp ../../src/controllerotasession.h ../../src/controllerotaprotocol.cpp)
target_include_directories(controller_firmware_dialog_test PRIVATE ../../src)
target_link_libraries(controller_firmware_dialog_test PRIVATE Qt5::Widgets Threads::Threads)
add_executable(controller_firmware_test test_controller_firmware.cpp
    ../../src/controllerfirmware.cpp ../../src/firmwareimage.cpp)
target_include_directories(controller_firmware_test PRIVATE ../../src)
target_link_libraries(controller_firmware_test PRIVATE Qt5::Core)
