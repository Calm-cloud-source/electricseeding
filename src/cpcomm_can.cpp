// 模块说明：通过厂商 CPComm 接口收发 CAN 帧，并复用公共 CAN 处理逻辑。
#include "cpcomm_can.h"

#include "datalink/CPV3DataLink.h"
#include "exception/CPBusException.h"
#include "port/SpiPort.h"
#include "proto/CPV3Protocol.h"
#include <cstring>
#include <spdlog/spdlog.h>

using namespace cpdevice;

cpcomm_can::cpcomm_can() = default;

cpcomm_can::~cpcomm_can() {
    close();
}

// 初始化厂商 CAN 通道，并启动继承的公共收发线程。
bool cpcomm_can::open(const char* ifname) {
    if (protocol_) return protocol_->isReady();
    // 保持原调用方式：can0 使用设备 CAN1，can1 使用 CAN2。
    if (std::strcmp(ifname, "can0") == 0) channel_ = 1;
    else if (std::strcmp(ifname, "can1") == 0) channel_ = 2;
    else {
        spdlog::error("CPComm interface must be can0 or can1: {}", ifname);
        return false;
    }

    try {
        port_.reset(new SpiPort("/dev/spidev2.0",
                                "/sys/class/gpio/gpio104/value", true));
        link_.reset(new CPV3DataLink());
        protocol_.reset(new CPV3Protocol());
        protocol_->setCANBaudrate(Protocol::CAN_BAUD_500K,
                                  Protocol::CAN_BAUD_500K);
        protocol_->setCanFrameRxCallback([this](CPCanFrameStruct* frame) {
            // SDK 回调的数据只在回调期间有效，复制后交给原接收线程处理。
            if (!frame || frame->channel != channel_ || frame->idType ||
                frame->remote || frame->dlc == 0 || frame->dlc > 8 ||
                (frame->dlc != 8 && frame->stdId != 0x200 && frame->stdId != 0x7F0)) return;
            received_frame received;
            received.id = frame->stdId;
            received.dlc = frame->dlc;
            std::memcpy(received.data.data(), frame->data, frame->dlc);
            {
                std::lock_guard<std::mutex> lock(receive_mutex_);
                // 限制缓存，接收积压时丢弃最旧一帧，避免内存持续增长。
                if (received_frames_.size() >= 1024) received_frames_.pop();
                received_frames_.push(received);
            }
            receive_cv_.notify_one();
        });
        protocol_->connect(link_.get(), port_.get());

        // 沿用设备示例的握手等待；准备好后才允许上层发送查询。
        const auto deadline = std::chrono::steady_clock::now()
                            + std::chrono::seconds(10);
        while (!protocol_->isReady()) {
            if (std::chrono::steady_clock::now() >= deadline) {
                spdlog::error("CPComm MCU ready timeout");
                close();
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        start_threads();
        spdlog::info("CPComm CAN{} ready, bitrate=500000", channel_);
        return true;
    } catch (const CPBusException& error) {
        spdlog::error("CPComm initialization failed: {}", error.what());
        close();
        return false;
    }
}

// 停止收发并释放厂商 CAN 通道。
void cpcomm_can::close() {
    // 先发完队列并停止 APP 收发线程，再断开 SDK；disconnect 会停止 SDK 回调线程。
    socket_can::close();
    if (protocol_) protocol_->disconnect();
    protocol_.reset();
    link_.reset();
    port_.reset();
    std::lock_guard<std::mutex> lock(receive_mutex_);
    std::queue<received_frame>().swap(received_frames_);
}

// 将 CAN 帧交给厂商接口发送。
bool cpcomm_can::send(uint32_t id, const uint8_t data[8], uint8_t dlc) {
    if (!protocol_ || !protocol_->isReady()) return false;
    try {
        // 11位标准帧、数据帧；SDK 调用成功不等于主控执行成功。
        protocol_->sendCanFrame(static_cast<ICPCanFrame::Channel>(channel_),
                                id, false, false, dlc, data);
        return true;
    } catch (const CPBusException& error) {
        spdlog::error("CPComm send failed: {}", error.what());
        return false;
    }
}

// 从厂商接口读取一帧 CAN 数据。
bool cpcomm_can::recv(uint32_t& id, uint8_t data[8], uint8_t &dlc) {
    std::unique_lock<std::mutex> lock(receive_mutex_);
    // 与 SocketCAN 相同，最多等100ms，供公共接收逻辑检查应答超时和退出。
    if (!receive_cv_.wait_for(lock, std::chrono::milliseconds(100),
                             [this] { return !received_frames_.empty(); })) {
        return false;
    }
    const auto frame = received_frames_.front();
    received_frames_.pop();
    id = frame.id;
    dlc = frame.dlc;
    std::memcpy(data, frame.data.data(), dlc);
    return true;
}
