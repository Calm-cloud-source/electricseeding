// 模块说明：CAN 命令入队、收发线程、应答匹配与超时处理。
#include "socket_can.h"

#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cerrno>
#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>
#include <spdlog/spdlog.h>



socket_can::~socket_can() {
    close();
}


// 注册收到 CAN 帧时执行的回调。
void socket_can::set_receive_callback(std::function<void(uint32_t, const std::array<uint8_t, 8>&, uint8_t)> handler) {
    receive_callback_ = handler;
}

// 注册命令失败或超时的回调。
void socket_can::set_error_callback(std::function<void(uint8_t, uint8_t, CommandError)> callback) {
    error_callback_ = callback;
}

// 注册主控心跳超时回调。
void socket_can::set_heartbeat_timeout_callback(std::function<void()> callback) {
    heartbeat_timeout_callback_ = callback;
}


// 停止工作线程、清理队列并关闭 CAN 通道。
void socket_can::close() {
    if (closing_.exchange(true)) return;
    {
        std::lock_guard<std::mutex> lock(command_mtx_);
        tx_running_ = false;
    }
    command_cv_.notify_all();
    // 发完已入队的指令后结束发送线程，不在通信层生成业务指令。
    if (tx_thread_.joinable()) tx_thread_.join();
    rx_running_ = false;
    if (rx_thread_.joinable()) rx_thread_.join();
    pending_acks_.clear();
    if (fd >= 0) { ::close(fd); fd = -1; }
}

// 打开并配置 SocketCAN 通道，再启动收发线程。
bool socket_can::open(const char* ifname) {
    fd = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        spdlog::error("CAN socket failed: {}", std::strerror(errno));
        return false;
    }

    struct ifreq ifr {};
    std::strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);

    if (::ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
        spdlog::error("CAN interface {} failed: {}", ifname, std::strerror(errno));
        ::close(fd);
        fd = -1;
        return false;
    }

    struct sockaddr_can addr {};
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        spdlog::error("CAN bind failed: {}", std::strerror(errno));
        ::close(fd);
        fd = -1;
        return false;
    }

    // read最多等待100ms，便于检查退出标志和应答超时。
    const timeval receiveTimeout = {0, 100000};
    if (::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &receiveTimeout, sizeof(receiveTimeout)) < 0) {
        spdlog::error("CAN receive timeout setup failed: {}", std::strerror(errno));
        ::close(fd);
        fd = -1;
        return false;
    }

    start_threads();
    return true;
}

// 启动负责接收和发送的后台线程。
void socket_can::start_threads() {
    closing_ = false;
    rx_running_ = true;
    tx_running_ = true;
    rx_thread_ = std::thread(&socket_can::rx, this);
    tx_thread_ = std::thread(&socket_can::tx, this);
}

// 为命令分配序号并异步入队；入队成功不等于设备已执行。
int socket_can::post_cmd(uint32_t id, uint8_t cmd, const uint8_t payload6[6]) {
    // 标准帧ID只能使用低11位；拒绝旧29位ID，不截断后发送，避免变成其他指令。
    if (id > CAN_SFF_MASK) {
        spdlog::error("CAN command rejected: id=0x{:X} exceeds the 11-bit standard frame range", id);
        return -1;
    }
    command r;
    r.id = id;
    r.cmd = cmd;
    std::memcpy(r.payload, payload6, 6);
    bool queued = false;
    {
        std::lock_guard<std::mutex> lock(command_mtx_);
        if (!closing_ && tx_running_) {
            std::lock_guard<std::mutex> ackLock(ack_mutex_);
            for (int attempts = 0; attempts < 256; ++attempts) {
                r.seq = ++seq_;
                if (!pending_acks_.count(r.seq)) break;
            }
            if (pending_acks_.count(r.seq)) {
                spdlog::warn("CAN command not queued: all 256 sequence numbers are in use");
                return -1;
            }
            pending_acks_.emplace(r.seq, pending_ack{cmd, std::chrono::steady_clock::time_point::max()});
            command_queue_.push(r);
            queued = true;
        }
    }
    if (!queued) {
        spdlog::warn("CAN command not queued: channel closed, id=0x{:08X} cmd=0x{:02X}", id, cmd);
        return -1;
    }
    command_cv_.notify_one(); // 唤醒发送线程；界面调用到这里就返回，不等待设备应答。
    return r.seq;
}

// 将原始 CAN 帧异步入队，并在发送后调用完成回调。
bool socket_can::post_raw(uint32_t id, const uint8_t *data, uint8_t dlc,
                          std::function<void(bool)> completion) {
    if (id > CAN_SFF_MASK || !data || dlc == 0 || dlc > 8) return false;
    command r{};
    r.id = id;
    r.raw = true;
    r.dlc = dlc;
    std::memcpy(r.data.data(), data, dlc);
    r.completion = std::move(completion);
    r.queuedAt = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lock(command_mtx_);
        if (closing_ || !tx_running_) return false;
        command_queue_.push(std::move(r));
    }
    command_cv_.notify_one();
    return true;
}

// 通过 SocketCAN 发送一帧。
bool socket_can::send(uint32_t id, const uint8_t data[8], uint8_t dlc) {
    struct can_frame frame{};
    // 不加CAN_EFF_FLAG，发送标准帧；CAN-ID属于帧头，不占8字节业务数据。
    frame.can_id = id;
    frame.can_dlc = dlc;
    std::memcpy(frame.data, data, dlc);
    if (write(fd, &frame, sizeof(frame)) == sizeof(frame)) return true;
    spdlog::error("SocketCAN write failed: {}", std::strerror(errno));
    return false;
}

// 从 SocketCAN 接收一帧。
bool socket_can::recv(uint32_t& id, uint8_t data[8], uint8_t &dlc) {
    struct can_frame frame{};
    int n = read(fd, &frame, sizeof(frame));
    if (n != sizeof(frame)) return false;

    if ((frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG))
        || frame.can_dlc > 8 || frame.can_dlc == 0
        || (frame.can_dlc != 8 && (frame.can_id & CAN_SFF_MASK) != 0x200 &&
            (frame.can_id & CAN_SFF_MASK) != 0x7F0)) {
        return false;
    }

    id = frame.can_id & CAN_SFF_MASK;
    dlc = frame.can_dlc;
    std::memcpy(data, frame.data, dlc);
    return true;
}

// 循环接收报文，处理应答匹配、心跳和上层回调。
void socket_can::rx() {
    auto lastHeartbeat = std::chrono::steady_clock::now();
    bool heartbeatLost = false;

    while (rx_running_) {
        uint32_t id = 0;
        uint8_t d[8] = {};
        uint8_t dlc = 0;
        const bool received = recv(id, d, dlc);
        if (!rx_running_) break;

        // 主控心跳每200ms上报；1秒未收到时通知上层，一次失联只通知一次。
        const auto now = std::chrono::steady_clock::now();
        if (received && id == 0x1C3 && d[0] == 0x80) {
            lastHeartbeat = now;
            if (heartbeatLost) spdlog::info("Controller heartbeat restored");
            heartbeatLost = false;
        } else if (!heartbeatLost && now - lastHeartbeat >= std::chrono::seconds(1)) {
            heartbeatLost = true;
            spdlog::warn("Controller heartbeat lost: no heartbeat for 1000ms");
            if (heartbeat_timeout_callback_) heartbeat_timeout_callback_();
        }

        // 没有收到报文时也检查超时；通知放在锁外，避免上层回调占用锁。
        std::vector<std::pair<uint8_t, uint8_t>> expired;
        {
            std::lock_guard<std::mutex> lock(ack_mutex_);
            const auto now = std::chrono::steady_clock::now();
            for (auto ack = pending_acks_.begin(); ack != pending_acks_.end();) {
                if (now >= ack->second.deadline) {
                    expired.emplace_back(ack->first, ack->second.cmd);
                    ack = pending_acks_.erase(ack);
                } else {
                    ++ack;
                }
            }
        }
        for (const auto &ack : expired) {
            spdlog::warn("CAN ACK timeout: seq={} cmd=0x{:02X}", ack.first, ack.second);
            if (error_callback_) error_callback_(ack.first, ack.second, CommandError::AckTimeout);
        }

        if (!received) continue;

        if (id == 0x142) {
            std::lock_guard<std::mutex> lock(ack_mutex_);
            const auto ack = pending_acks_.find(d[0]); // Data0是原指令序号。
            if (ack == pending_acks_.end()) continue; // 未知、重复或已超时的应答。
            if (ack->second.deadline == std::chrono::steady_clock::time_point::max()) continue;
            if (ack->second.cmd != d[1]) continue;    // Data1必须与原CMD相同。
            pending_acks_.erase(ack);
        }
        // 匹配的应答和其他状态报文，都交给上层处理。
        if (receive_callback_) {
            std::array<uint8_t, 8> frame_data;
            std::memcpy(frame_data.data(), d, 8);
            receive_callback_(id, frame_data, dlc);
        }
    }
}

// 按队列发送命令，并为需要应答的指令设置等待截止时间。
void socket_can::tx() {
    // 汇总延时而非逐帧写日志，区分发送排队与厂商接口调用开销。
    uint64_t otaCount = 0, queueTotalUs = 0, sendTotalUs = 0, queueMaxUs = 0, sendMaxUs = 0;
    auto logOtaTiming = [&] {
        if (!otaCount) return;
        spdlog::info("CONTROLLER_OTA CAN timing data_frames={} queue_avg_us={} queue_max_us={} send_call_avg_us={} send_call_max_us={}",
                     otaCount, queueTotalUs / otaCount, queueMaxUs, sendTotalUs / otaCount, sendMaxUs);
        otaCount = queueTotalUs = sendTotalUs = queueMaxUs = sendMaxUs = 0;
    };
    while (true) {
        command r;
        {
            std::unique_lock<std::mutex> lock(command_mtx_);
            // 没有待发指令时休眠，有指令入队就唤醒；这里不等待CAN应答。
            command_cv_.wait(lock,
                [this] { return !command_queue_.empty() || !tx_running_; });

            if (command_queue_.empty()) break;

            r = command_queue_.front();
            command_queue_.pop();
        }

        // Raw OTA frames retain their payload and DLC and do not use the
        // application's seq/CMD acknowledgement mechanism.
        if (r.raw) {
            const auto sendStart = std::chrono::steady_clock::now();
            const bool sent = send(r.id, r.data.data(), r.dlc);
            const auto sendEnd = std::chrono::steady_clock::now();
            if (r.id >= 0x710 && r.id < 0x750) {
                const auto queueUs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(sendStart - r.queuedAt).count());
                const auto sendUs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(sendEnd - sendStart).count());
                ++otaCount; queueTotalUs += queueUs; sendTotalUs += sendUs;
                queueMaxUs = std::max(queueMaxUs, queueUs); sendMaxUs = std::max(sendMaxUs, sendUs);
                if (otaCount >= 1024) logOtaTiming();
            } else if (r.id == 0x700 && r.dlc && r.data[0] == 0x03) {
                logOtaTiming();
            }
            if (!sent) spdlog::error("CAN raw frame send failed: id=0x{:03X}", r.id);
            if (r.completion) r.completion(sent);
            continue;
        }

        // 出队后释放队列锁，发完立即处理下一条，不等待主控。
        uint8_t data[8] = {r.seq, r.cmd, 0, 0, 0, 0, 0, 0};
        std::memcpy(data + 2, r.payload, 6);
        bool sent;
        {
            // 发送及更新应答记录期间持锁，避免快速应答或超时检查抢先处理。
            std::lock_guard<std::mutex> lock(ack_mutex_);
            sent = send(r.id, data, 8);
            if (sent && (r.id == 0x183 || r.id == 0x184))
                pending_acks_.at(r.seq).deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            else
                pending_acks_.erase(r.seq);
        }
        if (sent)
            spdlog::debug("CAN TX: id=0x{:03X} seq={} cmd=0x{:02X}", r.id, r.seq, r.cmd);
        else {
            spdlog::error("CAN write failed: id=0x{:03X} seq={} cmd=0x{:02X}", r.id, r.seq, r.cmd);
            if (error_callback_) error_callback_(r.seq, r.cmd, CommandError::SendFailed);
        }
    }
    logOtaTiming();
}
