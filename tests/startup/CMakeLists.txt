# 说明：构建 startup 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(startup_tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Qt5 REQUIRED COMPONENTS Widgets Network)

add_executable(instance_test instance_test.cpp ../../src/applicationinstance.cpp)
target_include_directories(instance_test PRIVATE ../../src)
target_link_libraries(instance_test PRIVATE Qt5::Network)

add_executable(update_waiter_test ../../src/updatewaiter.cpp)
target_compile_definitions(update_waiter_test PRIVATE ELECTRICSEEDING_STARTUP_TEST)
target_link_libraries(update_waiter_test PRIVATE Qt5::Widgets)
