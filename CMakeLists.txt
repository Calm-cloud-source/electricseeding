# 说明：主程序、设备 SDK、安装资源与 Debian 打包配置。
cmake_minimum_required(VERSION 3.16)

project(electricseeding VERSION 1.0.4 LANGUAGES C CXX)


set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets Network)

option(USE_CPCOMM "Use the device CPComm SPI CAN instead of SocketCAN" ON)
option(ELECTRICSEEDING_DEMO_WARNINGS "Show simulated bin warnings for demonstrations" OFF)
set(CPCOMM_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/CPSDK" CACHE PATH "CPComm SDK directory")

add_subdirectory(third_party/spdlog-1.17.0 EXCLUDE_FROM_ALL)

add_executable(electricseeding 
    resources/resources.qrc
    src/applicationinstance.cpp
    src/applicationinstance.h
    src/buttonsound.cpp
    src/buttonsound.h
    src/controllerfirmware.cpp
    src/controllerfirmware.h
    src/controllerfirmwaredialog.cpp
    src/controllerfirmwaredialog.h
    src/controllerotaprotocol.cpp
    src/controllerotaprotocol.h
    src/controllerotasession.cpp
    src/controllerotasession.h
    src/profile.cpp
    src/profile.h
    src/democontrolpanel.cpp
    src/democontrolpanel.h
    src/faultdetailpage.cpp
    src/faultdetailpage.h
    src/firmwareimage.cpp
    src/firmwareimage.h
    src/infodetailpage.cpp
    src/infodetailpage.h
    src/main.cpp
    src/maincontentwidget.cpp
    src/maincontentwidget.h
    src/mainwindow.cpp
    src/mainwindow.h
    src/modedetailpage.cpp
    src/modedetailpage.h
    src/parameterpage.cpp
    src/parameterpage.h
    src/plantspacingdetailpage.cpp
    src/plantspacingdetailpage.h
    src/rulecard.cpp
    src/rulecard.h
    src/seedfilldetailpage.cpp
    src/seedfilldetailpage.h
    src/seedtrajectorywidget.cpp
    src/seedtrajectorywidget.h
    src/settingsdetailpage.cpp
    src/settingsdetailpage.h
    src/sidebar.cpp
    src/sidebar.h
    src/socket_can.cpp
    src/socket_can.h
    src/sidedetailpanel.cpp
    src/sidedetailpanel.h
    src/speeddetailpage.cpp
    src/speeddetailpage.h
    src/titlebar.cpp
    src/titlebar.h
    src/upgradedialog.cpp
    src/upgradedialog.h
    src/updatenotifier.cpp
    src/updatenotifier.h
)

target_compile_definitions(electricseeding PRIVATE APP_VERSION="${PROJECT_VERSION}")
if(ELECTRICSEEDING_DEMO_WARNINGS)
    target_sources(electricseeding PRIVATE src/demowarnings.cpp src/demowarnings.h)
    target_compile_definitions(electricseeding PRIVATE ELECTRICSEEDING_DEMO_WARNINGS)
endif()

target_link_libraries(electricseeding PRIVATE
    spdlog::spdlog
    Qt5::Widgets
    Qt5::Network
)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # 动态加载设备上的 ALSA；缺少运行库时不影响程序启动。
    find_path(ALSA_INCLUDE_DIR alsa/asoundlib.h)
    if(ALSA_INCLUDE_DIR)
        target_include_directories(electricseeding PRIVATE "${ALSA_INCLUDE_DIR}")
        target_compile_definitions(electricseeding PRIVATE HAVE_ALSA_SOUND)
    else()
        message(WARNING "ALSA headers not found; button sound will be disabled")
    endif()
endif()
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(electricseeding PRIVATE Threads::Threads)
endif()

if(USE_CPCOMM)
    # 设备使用 ARM64 SDK，不能用于桌面 x86 或32位 Kit。
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
       NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$" OR
       NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "CPSDK requires ARM64 Linux; use the device kit or disable USE_CPCOMM")
    endif()
    # SDK 库路径已确定，直接引用，避免交叉编译时被重定向到 sysroot 查找。
    set(CPCOMM_LIBRARY "${CPCOMM_SDK_ROOT}/cpcomm/linux/64bit/libcpcomm.so")
    set(CPBASE_LIBRARY "${CPCOMM_SDK_ROOT}/cpbase/linux/64bit/libcpbase.so")
    foreach(SDK_FILE IN ITEMS
        "${CPCOMM_SDK_ROOT}/cpcomm/include/proto/CPV3Protocol.h"
        "${CPCOMM_SDK_ROOT}/cpbase/include/CppBase.h"
        "${CPCOMM_LIBRARY}" "${CPBASE_LIBRARY}")
        if(NOT EXISTS "${SDK_FILE}")
            message(FATAL_ERROR "CPComm SDK file not found: ${SDK_FILE}")
        endif()
    endforeach()
    target_sources(electricseeding PRIVATE src/cpcomm_can.cpp src/cpcomm_can.h)
    target_compile_definitions(electricseeding PRIVATE USE_CPCOMM)
    target_include_directories(electricseeding SYSTEM PRIVATE
        "${CPCOMM_SDK_ROOT}/cpcomm/include"
        "${CPCOMM_SDK_ROOT}/cpbase/include")
    target_link_libraries(electricseeding PRIVATE ${CPCOMM_LIBRARY} ${CPBASE_LIBRARY})
endif()

if(MSVC)
    target_compile_options(electricseeding PRIVATE /utf-8)
endif()

if(WIN32)
    find_package(Qt5 REQUIRED COMPONENTS SerialBus)
    target_link_libraries(electricseeding PRIVATE Qt5::SerialBus)
endif()

target_sources(electricseeding PRIVATE scripts/simulator.py)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # 服务和资源路径固定在/usr，覆盖已有构建目录中缓存的/usr/local等旧值。
    set(CMAKE_INSTALL_PREFIX /usr CACHE PATH "Install prefix" FORCE)
    set(CMAKE_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
        OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    # 私有SDK库不写入系统库目录；RPATH也用于查找SDK的间接依赖。
    set_target_properties(electricseeding PROPERTIES INSTALL_RPATH "$ORIGIN/../lib/electricseeding")
    target_link_options(electricseeding PRIVATE "-Wl,--disable-new-dtags")
    install(TARGETS electricseeding RUNTIME DESTINATION bin
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    add_executable(electricseeding-update-wait src/updatewaiter.cpp)
    target_link_libraries(electricseeding-update-wait PRIVATE Qt5::Widgets)
    install(TARGETS electricseeding-update-wait RUNTIME DESTINATION lib/electricseeding
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    install(DIRECTORY resources/fonts/ DESTINATION share/electricseeding/fonts
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ
        DIRECTORY_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
        FILES_MATCHING PATTERN "*.ttf")
    install(FILES services/electricseeding.service services/electricseeding-ota.socket
        services/electricseeding-ota@.service services/electricseeding-time-sync.service
        services/electricseeding-time-sync.timer services/electricseeding-dns-check.service
        services/electricseeding-dns-check.timer DESTINATION /lib/systemd/system)
    install(PROGRAMS desktop/electricseeding-launch desktop/electricseeding-desktop-shortcut
        DESTINATION lib/electricseeding)
    install(PROGRAMS scripts/ota-updater.py scripts/time-sync.py scripts/dns-check.py DESTINATION lib/electricseeding)
    install(PROGRAMS scripts/electricseeding-nm-dispatcher
        DESTINATION /etc/NetworkManager/dispatcher.d)
    install(FILES packaging/ota-public-key.pem DESTINATION share/electricseeding)
    install(FILES desktop/electricseeding.desktop DESTINATION share/applications
        PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    install(FILES desktop/electricseeding.svg DESTINATION share/icons/hicolor/scalable/apps
        PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    if(USE_CPCOMM)
        install(FILES
            "${CPCOMM_SDK_ROOT}/cpcomm/linux/64bit/libcpcomm.so.2"
            "${CPCOMM_SDK_ROOT}/cpbase/linux/64bit/libcpbase.so.2"
            DESTINATION lib/electricseeding)
    endif()

    set(CPACK_GENERATOR DEB)
    set(CPACK_SET_DESTDIR ON)
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_PACKAGE_NAME electricseeding)
    # 与演示版互斥，安装真机版时替换演示版。
    set(CPACK_DEBIAN_PACKAGE_CONFLICTS electricseedingd)
    set(CPACK_DEBIAN_PACKAGE_REPLACES electricseedingd)
    set(CPACK_PACKAGE_VENDOR YISU)
    set(CPACK_PACKAGE_CONTACT "YISU")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "YISU electric seeding application")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_COMPRESSION_TYPE xz)
    set(ELECTRICSEEDING_DEBIAN_RELEASE "33" CACHE STRING "Debian package release number")
    set(CPACK_DEBIAN_PACKAGE_RELEASE "${ELECTRICSEEDING_DEBIAN_RELEASE}")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "python3 (>= 3.6), openssl")
    set(CPACK_DEBIAN_PACKAGE_SECTION utils)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE arm64)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE amd64)
    endif()
    # 厂商SDK依赖由设备镜像提供，不使用dpkg-shlibdeps扫描这些私有库。
    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/postinst"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/prerm"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/postrm")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)
    include(CPack)
endif()
