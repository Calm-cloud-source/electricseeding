# 说明：构建 upgrade_dialog 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(upgrade_dialog_test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Threads REQUIRED)

add_executable(upgrade_dialog_test
    test_upgrade_dialog.cpp
    ../../src/upgradedialog.cpp
    ../../src/upgradedialog.h
    ../../src/controllerfirmwaredialog.cpp
    ../../src/controllerfirmwaredialog.h
    ../../src/controllerfirmware.cpp
    ../../src/controllerfirmware.h
    ../../src/controllerotasession.cpp
    ../../src/controllerotasession.h
    ../../src/controllerotaprotocol.cpp
    ../../src/firmwareimage.cpp
    ../../src/firmwareimage.h
    ../../src/updatenotifier.cpp
    ../../src/updatenotifier.h)
target_compile_definitions(upgrade_dialog_test PRIVATE APP_VERSION="test" ELECTRICSEEDING_UPGRADE_TEST)
target_link_libraries(upgrade_dialog_test PRIVATE Qt5::Widgets Qt5::Network Threads::Threads)
