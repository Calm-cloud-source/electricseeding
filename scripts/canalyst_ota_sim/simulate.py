#!/usr/bin/env python3
"""CANalyst-II 主控 OTA 台架模拟器；不连接真实控制器。"""

import argparse
import hashlib
import platform
import sys
import time
import traceback
from pathlib import Path

HEARTBEAT_ID = 0x1C3
HEARTBEAT = bytes.fromhex("80 00 00 00 00 00 00 01")
COMMAND_ID = 0x700
RESPONSE_ID = 0x7F0
DATA_ID = 0x710
MAX_IMAGE = 255 * 512


def log(message):
    print(time.strftime("%H:%M:%S"), message, flush=True)


class DriverStageError(RuntimeError):
    """保留底层异常并标明 USB/CAN 操作阶段。"""


def at_stage(stage, function, *args, **kwargs):
    try:
        return function(*args, **kwargs)
    except DriverStageError:
        raise
    except Exception as error:
        raise DriverStageError("{}：{}".format(stage, error)) from error


class MainControllerSimulator:
    """只模拟 APP 的 CAN OTA 对话，不执行擦除、写 Flash 或设备重启。"""

    def __init__(self, send, expected=None, output=log):
        self.send = send
        self.expected = expected
        self.output = output
        self.reset()

    def reset(self):
        self.phase = "idle"
        self.size = 0
        self.version = {}
        self.digest = {}
        self.image = bytearray()
        self.batch = None
        self.previous_batch = None
        self.success = False

    def reply(self, *values):
        self.send(RESPONSE_ID, bytes(values).ljust(8, b"\0"))

    def handle(self, can_id, data):
        data = bytes(data)
        if can_id == COMMAND_ID and data:
            if data[0] == 1:
                self.trigger(data)
            elif data[0] == 6:
                self.version_frame(data)
            elif data[0] == 2:
                self.digest_frame(data)
            elif data[0] == 7:
                self.header(data)
            elif data[0] == 3:
                self.end(data)
        elif DATA_ID <= can_id < DATA_ID + 64:
            self.data_frame(can_id - DATA_ID, data)

    def trigger(self, data):
        if len(data) != 8 or data[1:3] != b"\x53\x56":
            self.output("忽略非主控或格式错误的升级请求。")
            return
        size = int.from_bytes(data[3:7], "little")
        if not 0 < size <= MAX_IMAGE:
            self.output("固件长度无效：{}，不应答。".format(size))
            return
        # 触发应答丢失时，APP 会重发触发帧；不能把已收到的数据误认为新会话。
        if self.phase == "version" and self.size == size and not self.version:
            self.reply(0, 1, 0)
            return
        if self.phase not in ("idle", "done", "failed"):
            self.output("收到新的触发请求，重置此前的模拟会话。")
        self.reset()
        self.size = size
        self.phase = "version"
        self.output("收到主控升级请求，固件长度 {} 字节。".format(size))
        self.reply(0, 1, 0)

    def version_frame(self, data):
        if self.phase != "version" or len(data) != 8 or data[1] not in (0, 1, 2):
            return
        self.version[data[1]] = data[2:8]
        if len(self.version) == 3:
            version = b"".join(self.version[i] for i in range(3)).rstrip(b"\0")
            self.output("收到版本标识：{}".format(version.decode("ascii", "replace")))
            self.phase = "digest"
            self.reply(0, 6, 0)

    def digest_frame(self, data):
        if self.phase not in ("digest", "header") or len(data) < 2:
            return
        index = data[1]
        if index not in (1, 2, 3) or len(data) != (6 if index == 3 else 8):
            self.output("MD5 报文长度或序号错误，不应答。")
            return
        self.digest[index] = data[2:]
        if len(self.digest) == 3 and index == 3:
            self.phase = "header"
            self.output("收到固件 MD5：{}".format(self.md5_expected().hex()))
            self.reply(0, 2, 0)

    def md5_expected(self):
        return b"".join(self.digest.get(i, b"") for i in (1, 2, 3))

    def header(self, data):
        if self.phase not in ("header", "data", "end") or len(data) != 8:
            return
        sequence, batch_number, count = data[1:4]
        # 丢失进度应答后，APP 会重发上一批的批头及数据。
        replay = (self.previous_batch is not None and
                  (sequence, batch_number) == self.previous_batch[:2])
        if replay:
            expected_bytes = len(self.previous_batch[2])
        else:
            expected_seq = len(self.image) // 512 + 1
            if sequence != expected_seq or batch_number != expected_seq or len(self.image) >= self.size:
                self.output("批次号不匹配：序号 {}，批次 {}，期望 {}。".format(
                    sequence, batch_number, expected_seq))
                return
            expected_bytes = min(512, self.size - len(self.image))
        if count != (expected_bytes + 7) // 8:
            self.output("批次帧数不匹配，不应答。")
            return
        self.batch = {"sequence": sequence, "number": batch_number, "count": count,
                      "length": expected_bytes, "frames": [], "replay": replay}
        self.phase = "data"
        self.reply(sequence, 7, 0, sequence, count)

    def data_frame(self, index, data):
        if self.phase != "data" or self.batch is None:
            return
        batch = self.batch
        next_index = len(batch["frames"])
        if index < next_index and batch["frames"][index] == data:
            return
        if index != next_index or index >= batch["count"]:
            self.output("数据帧顺序异常，等待 APP 重发本批。")
            return
        expected_len = min(8, batch["length"] - index * 8)
        if len(data) != expected_len:
            self.output("数据帧长度错误：收到 {}，期望 {}。".format(len(data), expected_len))
            return
        batch["frames"].append(data)
        if len(batch["frames"]) != batch["count"]:
            return
        content = b"".join(batch["frames"])
        if batch["replay"]:
            if content != self.previous_batch[2]:
                self.output("重发批次与之前收到的内容不一致，不发送进度。")
                return
        else:
            self.image.extend(content)
            self.previous_batch = (batch["sequence"], batch["number"], content)
        written = len(self.image)
        self.phase = "end" if written == self.size else "header"
        self.send(RESPONSE_ID, b"\x23" + written.to_bytes(4, "little") + self.size.to_bytes(3, "little"))
        self.output("模拟接收：{}/{} 字节（{}%）".format(written, self.size, written * 100 // self.size))

    def end(self, data):
        if self.phase not in ("end", "done", "failed") or len(data) != 1:
            return
        if self.phase == "done":
            self.reply(0, 3, 0)
            return
        actual_md5 = hashlib.md5(self.image).digest()
        valid = len(self.image) == self.size and actual_md5 == self.md5_expected()
        expected_valid = self.expected is None or self.image == self.expected
        if not valid or not expected_valid:
            self.phase = "failed"
            self.reply(0, 3, 5)
            self.output("校验失败：长度、MD5 或指定 BIN 文件不匹配。")
            return
        self.phase = "done"
        self.success = True
        self.reply(0, 3, 0)
        self.output("模拟传输完成，长度和 MD5 校验通过；没有真实主控被烧录。")
        self.output("收到 BIN 的 SHA-256：{}".format(hashlib.sha256(self.image).hexdigest()))
        if self.expected is not None:
            self.output("收到的内容与指定 BIN 完全一致。")


def dependencies():
    try:
        import canalystii
        import usb.core
        import libusb_package
    except ImportError as error:
        raise RuntimeError("缺少依赖，请运行 start.bat 自动安装。详细信息：{}".format(error)) from error
    backend = libusb_package.get_libusb1_backend()
    if backend is None:
        raise RuntimeError("无法加载 libusb，请检查 Python 位数与离线依赖是否匹配。")
    return canalystii, usb.core, libusb_package, backend


def find_devices(libusb_package, backend):
    return list(libusb_package.find(find_all=True, backend=backend, idVendor=0x04D8, idProduct=0x0053))


def open_device(canalystii, usb_core, backend, index, channel):
    # 第三方驱动内部未传入 backend，临时绑定打包的 libusb DLL，避免依赖系统 PATH。
    original_find = usb_core.find
    def find_with_backend(*args, **kwargs):
        kwargs.setdefault("backend", backend)
        return original_find(*args, **kwargs)
    usb_core.find = find_with_backend
    try:
        log("正在打开 USB 设备并读取配置……")
        device = at_stage("打开 USB 设备", canalystii.CanalystDevice, device_index=index)
    finally:
        usb_core.find = original_find
    log("正在初始化 CAN{}，波特率 500 kbps……".format(channel + 1))
    at_stage("初始化 CAN{}".format(channel + 1), device.init, channel, bitrate=500000)
    return device


def run(args):
    canalystii, usb_core, libusb_package, backend = at_stage("加载 USB 驱动", dependencies)
    devices = at_stage("查找 USB 设备", find_devices, libusb_package, backend)
    if args.list:
        print("找到 {} 个 CANalyst-II (VID 04D8 / PID 0053)：".format(len(devices)))
        for index, device in enumerate(devices):
            try:
                name = device.product or "无法读取产品名称"
            except Exception:
                name = "无法读取产品名称"
            print("  设备编号 {}：{}".format(index, name))
        if not devices:
            print("未找到匹配设备；请检查 USB 连接、WinUSB 驱动和设备硬件 ID。")
        return 0 if devices else 1
    if len(devices) <= args.device:
        raise RuntimeError("没有找到设备编号 {}；请运行 list_devices.bat 检查。".format(args.device))
    log("找到 {} 个匹配 USB 设备（VID 04D8 / PID 0053）。".format(len(devices)))
    expected = Path(args.bin).read_bytes() if args.bin else None
    print("仅用于 CAN 盒与平板单独连接的测试台架；请断开真实控制器和车辆。")
    if input("确认已断开真实设备？输入 YES 开始：").strip().upper() != "YES":
        print("已取消。")
        return 1
    device = open_device(canalystii, usb_core, backend, args.device, args.channel)
    try:
        def send(can_id, data):
            msg = canalystii.Message()
            msg.can_id = can_id
            msg.time_flag = 1
            msg.data_len = len(data)
            for index, byte in enumerate(data):
                msg.data[index] = byte
            at_stage("发送 CAN 报文 ID 0x{:03X}".format(can_id), device.send, args.channel, msg)

        simulator = MainControllerSimulator(send, expected)
        log("CANalyst-II 已打开：设备 {}，CAN{}，500 kbps。".format(args.device, args.channel + 1))
        log("开始发送 200 ms 待机心跳，等待平板主控升级请求。按 Ctrl+C 退出。")
        heartbeat_due = 0.0
        while True:
            now = time.monotonic()
            if now >= heartbeat_due:
                send(HEARTBEAT_ID, HEARTBEAT)
                heartbeat_due = now + 0.2
            for frame in at_stage("读取 CAN 盒接收缓冲区", device.receive, args.channel):
                if frame.remote or frame.extended or not 0 < frame.data_len <= 8:
                    continue
                simulator.handle(frame.can_id, bytes(frame.data[:frame.data_len]))
            # CANalyst-II 通过 USB 轮询；10 ms 足以接收本测试的数据，并减少 USB 查询次数。
            time.sleep(0.01)
    except KeyboardInterrupt:
        print("\n已停止模拟。")
    finally:
        try:
            device.stop(args.channel)
        except Exception:
            pass
    return 0


def main():
    parser = argparse.ArgumentParser(description="CANalyst-II 主控 OTA 模拟器，仅用于隔离台架")
    parser.add_argument("--list", action="store_true", help="列出匹配的 USB 设备")
    parser.add_argument("--device", type=int, default=0, help="USB 设备编号，默认 0")
    parser.add_argument("--channel", type=int, choices=(0, 1), default=0,
                        help="CAN 通道：0 对应 CAN1，1 对应 CAN2；默认 0")
    parser.add_argument("--bin", help="可选：与此 BIN 文件逐字节比对")
    args = parser.parse_args()
    if args.device < 0:
        parser.error("设备编号不能小于 0")
    try:
        return run(args)
    except Exception as error:
        print("\n启动或通信失败：{}".format(error), file=sys.stderr)
        print("请先关闭其他 CAN 上位机，拔插 CAN 盒后重试。", file=sys.stderr)
        path = Path(__file__).resolve().with_name("can_ota_error.log")
        try:
            details = ("系统: {}\nPython: {}\n设备编号: {}  CAN{}\n\n{}".format(
                platform.platform(), sys.version, args.device, args.channel + 1, traceback.format_exc()))
            path.write_text(details, encoding="utf-8")
            print("详细错误已保存到：{}".format(path), file=sys.stderr)
        except OSError:
            print("无法写入错误日志，请记录窗口中的完整错误。", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
