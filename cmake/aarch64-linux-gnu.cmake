# 指定交叉编译的目标平台为 64 位 ARM（AArch64）Linux。
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# 指定 C 和 C++ 交叉编译器，路径保存为 CMake 缓存项。
set(CMAKE_C_COMPILER /home/user/cpdevice-cross/bin/aarch64-none-linux-gnu-gcc CACHE FILEPATH "C compiler")
set(CMAKE_CXX_COMPILER /home/user/cpdevice-cross/bin/aarch64-none-linux-gnu-g++ CACHE FILEPATH "C++ compiler")
# 指定目标系统的根目录，供编译器查找目标平台的头文件和库。
set(CMAKE_SYSROOT /home/user/cpdevice-cross/sysroot CACHE PATH "Target sysroot")

# 将目标系统根目录和 CMAKE_PREFIX_PATH 中的安装前缀加入 CMake 的搜索根目录列表。
set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}" ${CMAKE_PREFIX_PATH})

# find_program() 忽略目标搜索根目录，以便查找在构建主机上运行的工具。
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
# 库、头文件和软件包仅在目标搜索根目录下查找，避免混用主机依赖。
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
