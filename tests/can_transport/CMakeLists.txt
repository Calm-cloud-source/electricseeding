# 说明：构建 can_transport 相关的独立测试程序。
cmake_minimum_required(VERSION 3.16)
project(can_transport_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)
add_executable(can_transport_test test_can_transport.cpp ../../src/socket_can.cpp)
target_include_directories(can_transport_test PRIVATE ../../src ../../third_party/spdlog-1.17.0/include)
target_compile_definitions(can_transport_test PRIVATE SPDLOG_COMPILED_LIB)
target_link_libraries(can_transport_test PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../build/device/third_party/spdlog-1.17.0/libspdlog.a" Threads::Threads)
