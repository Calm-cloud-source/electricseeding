// 说明：检查 CAN 原始帧和普通命令的异步发送及边界。
#include "socket_can.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

struct Frame { uint32_t id; uint8_t length; std::array<uint8_t, 8> data; };
class FakeCan : public socket_can {
public:
    void start() { start_threads(); }
    std::vector<Frame> frames() { std::lock_guard<std::mutex> lock(mutex); return sent; }
    void inject(const Frame &frame) { std::lock_guard<std::mutex> lock(mutex); incoming.push_back(frame); }
protected:
    bool send(uint32_t id, const uint8_t data[8], uint8_t dlc) override {
        Frame f{}; f.id = id; f.length = dlc;
        for (int i = 0; i < dlc; ++i) f.data[i] = data[i];
        std::lock_guard<std::mutex> lock(mutex); sent.push_back(f); return true;
    }
    bool recv(uint32_t &id, uint8_t data[8], uint8_t &dlc) override {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!incoming.empty()) {
                const Frame frame = incoming.front(); incoming.erase(incoming.begin());
                id = frame.id; dlc = frame.length;
                for (int i = 0; i < dlc; ++i) data[i] = frame.data[i];
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5)); return false;
    }
private:
    std::mutex mutex;
    std::vector<Frame> sent;
    std::vector<Frame> incoming;
};
int main() {
    int failures = 0;
    auto check = [&](const char *s, bool ok) { std::printf("%s: %s\n", ok ? "PASS" : "FAIL", s); if (!ok) ++failures; };
    FakeCan can;
    const uint8_t raw6[] = {2, 3, 4, 5, 6, 7};
    const uint8_t raw1[] = {3};
    check("closed channel refuses raw frames", !can.post_raw(0x700, raw1, 1));
    std::atomic<bool> shortReceived{false};
    std::atomic<bool> mainShortReceived{false};
    can.set_receive_callback([&](uint32_t id, const std::array<uint8_t, 8> &data, uint8_t dlc) {
        if (id == 0x200 && dlc == 1 && data[0] == 0x20) shortReceived = true;
        if (id == 0x7F0 && dlc == 1 && data[0] == 0x00) mainShortReceived = true;
    });
    can.start();
    Frame shortReply{}; shortReply.id = 0x200; shortReply.length = 1; shortReply.data[0] = 0x20;
    can.inject(shortReply);
    Frame mainShortReply{}; mainShortReply.id = 0x7F0; mainShortReply.length = 1;
    can.inject(mainShortReply);
    check("invalid CAN ID rejected", !can.post_raw(0x800, raw1, 1));
    check("invalid DLC rejected", !can.post_raw(0x700, raw1, 0) && !can.post_raw(0x700, raw1, 9));
    check("null payload rejected", !can.post_raw(0x700, nullptr, 1));
    std::atomic<int> completed{0};
    auto callback = [&](bool ok) { if (ok) ++completed; };
    check("raw frames accepted", can.post_raw(0x700, raw6, 6, callback) && can.post_raw(0x700, raw1, 1, callback));
    const uint8_t payload[] = {1, 2, 3, 4, 5, 6};
    const int seq = can.post_cmd(0x081, 0x10, payload);
    for (int i = 0; i < 200 && (completed.load() != 2 || can.frames().size() < 3); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    for (int i = 0; i < 200 && (!shortReceived.load() || !mainShortReceived.load()); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    can.close();
    check("short OTA reply retains ID and actual DLC", shortReceived.load());
    check("short main OTA reply retains ID and actual DLC", mainShortReceived.load());
    const auto sent = can.frames();
    check("sender confirms both raw frames", completed.load() == 2);
    check("DLC 6 preserved", sent.size() >= 1 && sent[0].id == 0x700 && sent[0].length == 6 && sent[0].data[5] == 7);
    check("DLC 1 preserved", sent.size() >= 2 && sent[1].id == 0x700 && sent[1].length == 1 && sent[1].data[0] == 3);
    check("legacy command remains eight bytes", sent.size() >= 3 && seq >= 0 && sent[2].id == 0x081
        && sent[2].length == 8 && sent[2].data[0] == seq && sent[2].data[1] == 0x10 && sent[2].data[7] == 6);
    return failures ? 1 : 0;
}
