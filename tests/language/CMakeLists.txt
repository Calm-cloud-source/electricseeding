# 说明：构建 language 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(language_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Threads REQUIRED)
add_subdirectory(../../third_party/spdlog-1.17.0 ${CMAKE_CURRENT_BINARY_DIR}/spdlog EXCLUDE_FROM_ALL)
add_executable(language_test test_language.cpp
    ../../resources/resources.qrc
    ../../src/maincontentwidget.cpp ../../src/maincontentwidget.h
    ../../src/seedtrajectorywidget.cpp ../../src/seedtrajectorywidget.h
    ../../src/democontrolpanel.cpp ../../src/democontrolpanel.h
    ../../src/speeddetailpage.cpp ../../src/speeddetailpage.h
    ../../src/settingsdetailpage.cpp ../../src/settingsdetailpage.h
    ../../src/rulecard.cpp ../../src/rulecard.h
    ../../src/parameterpage.cpp ../../src/parameterpage.h
    ../../src/sidebar.cpp ../../src/infodetailpage.cpp ../../src/infodetailpage.h
    ../../src/faultdetailpage.cpp ../../src/faultdetailpage.h
    ../../src/seedfilldetailpage.cpp ../../src/seedfilldetailpage.h
    ../../src/upgradedialog.cpp ../../src/upgradedialog.h
    ../../src/controllerfirmwaredialog.cpp ../../src/controllerfirmwaredialog.h
    ../../src/controllerfirmware.cpp ../../src/controllerotasession.cpp ../../src/controllerotasession.h
    ../../src/controllerotaprotocol.cpp ../../src/firmwareimage.cpp)
target_compile_definitions(language_test PRIVATE APP_VERSION="test" ELECTRICSEEDING_UPGRADE_TEST)
target_link_libraries(language_test PRIVATE Qt5::Widgets Qt5::Network Threads::Threads spdlog::spdlog)
