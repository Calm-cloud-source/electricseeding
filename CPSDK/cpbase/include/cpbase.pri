CONFIG += c++11

QMAKE_CXXFLAGS += -fno-rtti
QMAKE_CFLAGS += -fno-rtti

# 开启GDB调试参数
# QMAKE_CXXFLAGS += -p
# QMAKE_CFLAGS += -p

# QMAKE_LFLAGS += -Wl,--unresolved-symbols=ignore-all

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS
DEFINES += __USE_ANDROID_LOG__

# include($$PWD/private/properties/properties.pri)

# SDK_APP_PATH = $${PWD}/../../../../

contains(QT_ARCH, arm64) {
SDK_BIT = "64bit"
SDK_ARCH = arm64-v8a
} else {
SDK_BIT = "32bit"
SDK_ARCH = armeabi-v7a
}
message("make $${SDK_BIT} lib....")

CPBASE_PATH = $${PWD}/../

QMAKE_RPATHDIR += /usr/lib/libcpbase.so.2
LIBS += -lcutils -lutils -llog -lpthread
LIBS += -L$${CPBASE_PATH}/linux/$${SDK_BIT} -lcpbase

INCLUDEPATH += $${CPBASE_PATH}/include