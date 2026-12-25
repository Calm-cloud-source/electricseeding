cmake_minimum_required(VERSION 3.16)
project(upgrade_dialog_test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)

add_executable(upgrade_dialog_test
    test_upgrade_dialog.cpp
    ../../src/upgradedialog.cpp
    ../../src/upgradedialog.h
    ../../src/updatenotifier.cpp
    ../../src/updatenotifier.h)
target_compile_definitions(upgrade_dialog_test PRIVATE APP_VERSION="test")
target_link_libraries(upgrade_dialog_test PRIVATE Qt5::Widgets Qt5::Network)
