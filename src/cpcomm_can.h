// 模块说明：通过厂商 CPComm 接口收发 CAN 帧，并复用公共 CAN 处理逻辑。
#pragma once

#include "socket_can.h"
#include <memory>

namespace cpdevice {
class Port;
class CPV3DataLink;
class CPV3Protocol;
}

// 复用 socket_can 的指令队列和协议处理，底层改用设备的 SPI CAN。
class cpcomm_can : public socket_can {
public:
    cpcomm_can();
    ~cpcomm_can() override;
    bool open(const char* ifname) override;
    void close() override;

protected:
    bool send(uint32_t id, const uint8_t data[8], uint8_t dlc) override;
    bool recv(uint32_t& id, uint8_t data[8], uint8_t &dlc) override;

private:
    struct received_frame {
        uint32_t id;
        std::array<uint8_t, 8> data{};
        uint8_t dlc = 0;
    };

    int channel_ = 2;
    std::unique_ptr<cpdevice::Port> port_;
    std::unique_ptr<cpdevice::CPV3DataLink> link_;
    std::unique_ptr<cpdevice::CPV3Protocol> protocol_;
    std::queue<received_frame> received_frames_;
    std::mutex receive_mutex_;
    std::condition_variable receive_cv_;
};
