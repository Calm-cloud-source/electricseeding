// 模块说明：CAN 命令入队、收发线程、应答匹配与超时处理。
#pragma once

#include <atomic>
#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>

#include <condition_variable>
#include <chrono>
#include <map>
#include <utility>
#include <thread>


class socket_can {

    // 待发送的操作：payload对应Data2~7。
    struct command {
        uint32_t id;
        uint8_t cmd;
        uint8_t payload[6];
        uint8_t seq;
        bool raw = false;
        uint8_t dlc = 8;
        std::array<uint8_t, 8> data{};
        std::function<void(bool)> completion;
        std::chrono::steady_clock::time_point queuedAt;
    };

    struct pending_ack {
        uint8_t cmd;
        // max表示已占用序号、尚未开始等待应答。
        std::chrono::steady_clock::time_point deadline;
    };

public:
    enum class CommandError { SendFailed, AckTimeout };

    socket_can() = default;
    virtual ~socket_can();

    virtual bool open(const char* ifname);
    virtual void close();
    // 返回入队指令的序号(0~255)，失败返回-1；不等待应答。
    int post_cmd(uint32_t id, uint8_t cmd, const uint8_t payload6[6]);
    // Completion runs on the sender thread and only confirms transport submission.
    // 完成回调在发送线程执行，只表示底层发送结果，并非设备执行成功。
    bool post_raw(uint32_t id, const uint8_t *data, uint8_t dlc,
                  std::function<void(bool)> completion = {});
    void set_receive_callback(std::function<void(uint32_t, const std::array<uint8_t, 8>&, uint8_t)> handler);
    void set_error_callback(std::function<void(uint8_t, uint8_t, CommandError)> callback);
    void set_heartbeat_timeout_callback(std::function<void()> callback);

protected:
    // 两种设备共用队列、应答和心跳处理，只替换底层收发。
    void start_threads();
    virtual bool send(uint32_t id, const uint8_t data[8], uint8_t dlc);
    virtual bool recv(uint32_t& id, uint8_t data[8], uint8_t &dlc);

private:
    void rx();
    void tx();

    int fd = -1;
    std::thread rx_thread_;
    std::thread tx_thread_;
    std::atomic<bool> rx_running_{false};
    std::atomic<bool> tx_running_{false};
    std::condition_variable command_cv_;

    uint8_t seq_ = 0; // 由command_mtx_保护。
    std::atomic<bool> closing_{false};
    std::queue<command> command_queue_;
    std::mutex command_mtx_;
    std::function<void(uint32_t, const std::array<uint8_t, 8>&, uint8_t)> receive_callback_;
    std::function<void(uint8_t, uint8_t, CommandError)> error_callback_;
    std::function<void()> heartbeat_timeout_callback_;
    std::mutex ack_mutex_; // 收发线程共同访问下面的应答记录。
    // 入队即占用序号；发送成功后，仅参数／查询保留到应答或超时。
    std::map<uint8_t, pending_ack> pending_acks_;
};
