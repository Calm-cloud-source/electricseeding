cmake_minimum_required(VERSION 3.16)
project(demo_warnings_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets)
add_executable(demo_warnings_test
    test_demo_warnings.cpp
    ../../src/demowarnings.cpp
    ../../src/infodetailpage.cpp ../../src/infodetailpage.h
    ../../src/faultdetailpage.cpp ../../src/faultdetailpage.h)
target_compile_definitions(demo_warnings_test PRIVATE ELECTRICSEEDING_DEMO_WARNINGS)
target_link_libraries(demo_warnings_test PRIVATE Qt5::Widgets)
