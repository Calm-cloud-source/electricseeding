# 说明：构建 speed_page 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(speed_page_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Test)
add_executable(speed_page_test test_speed_page.cpp ../../src/speeddetailpage.cpp ../../src/speeddetailpage.h)
target_link_libraries(speed_page_test PRIVATE Qt5::Widgets Qt5::Test)
