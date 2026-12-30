# 说明：ARM64 Linux 交叉编译器与目标系统查找路径配置。
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER /home/user/cpdevice-cross/bin/aarch64-none-linux-gnu-gcc CACHE FILEPATH "C compiler")
set(CMAKE_CXX_COMPILER /home/user/cpdevice-cross/bin/aarch64-none-linux-gnu-g++ CACHE FILEPATH "C++ compiler")
set(CMAKE_SYSROOT /home/user/cpdevice-cross/sysroot CACHE PATH "Target sysroot")

set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}" ${CMAKE_PREFIX_PATH})

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
