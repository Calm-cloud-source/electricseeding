# 说明：构建 seed_fill 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(seed_fill_test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Test)

add_executable(seed_fill_test
    test_seed_fill.cpp
    ../../src/seedfilldetailpage.cpp
    ../../src/seedfilldetailpage.h)
target_link_libraries(seed_fill_test PRIVATE Qt5::Widgets Qt5::Test)
