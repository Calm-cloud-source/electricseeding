#!/usr/bin/env python3
"""创芯 CANalyst-II 主控 OTA 台架模拟器，记录 APP 与模拟主控之间的报文。"""
import argparse
import datetime
import hashlib
import platform
import sys
import time
import traceback
from pathlib import Path

from controlcan_vendor import VendorCan
from simulate import HEARTBEAT, HEARTBEAT_ID, MainControllerSimulator


class Trace:
    def __init__(self):
        folder = Path(__file__).resolve().parent / "logs"
        folder.mkdir(parents=True, exist_ok=True)
        name = datetime.datetime.now().strftime("main_ota_%Y%m%d_%H%M%S_%f.log")
        self.path = folder / name
        self.file = self.path.open("x", encoding="utf-8", buffering=65536)
        self.start = time.monotonic()

    def write(self, message, console=False):
        timestamp = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]
        line = "{} +{:09.3f}s {}".format(timestamp, time.monotonic() - self.start, message)
        self.file.write(line + "\n")
        if console:
            print(line, flush=True)

    def frame(self, direction, can_id, data):
        self.write("{} ID=0x{:03X} DLC={} DATA={}".format(
            direction, can_id, len(data), bytes(data).hex(" ").upper()))

    def flush(self):
        self.file.flush()

    def close(self):
        self.file.close()


def run(args, trace):
    default_bin = Path(__file__).resolve().with_name("FSE100.bin")
    bin_path = Path(args.bin) if args.bin else default_bin
    expected = bin_path.read_bytes() if bin_path.is_file() else None
    if args.bin and expected is None:
        raise RuntimeError("找不到指定 BIN：{}".format(bin_path))
    trace.write("测试环境：仅平板与模拟主控，非真实主控。版本：1.0.4-37。", True)
    trace.write("设备 {}，CAN{}，500 kbps；RX=平板到CAN盒，TX=CAN盒到平板。".format(
        args.device, args.channel + 1), True)
    trace.write("主控标识 53 56；分控标识 53 55（原脚本的 53 55 为自测临时修改）。", True)
    if expected is not None:
        trace.write("比对 BIN: {}  长度={}  MD5={}  SHA256={}".format(
            bin_path, len(expected), hashlib.md5(expected).hexdigest(), hashlib.sha256(expected).hexdigest()), True)
    else:
        trace.write("未指定 BIN：仅校验 APP 声明的长度和 MD5。", True)
    print("日志路径：{}".format(trace.path), flush=True)
    print("仅用于平板 + CAN 盒隔离台架；请断开真实主控、分控、车辆和电机。")
    trace.flush()
    if input("确认已断开真实设备？输入 YES 开始：").strip().upper() != "YES":
        trace.write("用户取消测试。", True)
        return 1
    adapter = VendorCan(index=args.device, channel=args.channel)
    simulator = None
    try:
        trace.write("正在打开厂家接口……", True)
        adapter.open()
        trace.write("厂家接口已打开；开始每 200 ms 发送待机、零车速心跳。", True)
        def send(can_id, data):
            adapter.send(can_id, data)
            trace.frame("TX 模拟器->平板", can_id, data)
        def event(message):
            trace.write("EVENT " + message, True)
            trace.flush()
        simulator = MainControllerSimulator(send, expected, event)
        trace.write("等待 APP 主控升级请求。结束测试按 Ctrl+C。", True)
        deadline = 0.0
        while True:
            now = time.monotonic()
            if now >= deadline:
                send(HEARTBEAT_ID, HEARTBEAT)
                deadline = now + 0.2
            for can_id, data in adapter.receive():
                trace.frame("RX 平板->模拟器", can_id, data)
                simulator.handle(can_id, data)
            trace.flush()
            time.sleep(0.005)
    except KeyboardInterrupt:
        trace.write("用户停止模拟；最终状态：{}。".format(
            simulator.phase if simulator is not None else "尚未启动"), True)
    finally:
        adapter.close()
        trace.flush()
    return 0


def main():
    parser = argparse.ArgumentParser(description="主控 OTA 模拟器，仅用于隔离台架")
    parser.add_argument("--device", type=int, default=0, help="USB 设备编号，默认 0")
    parser.add_argument("--channel", type=int, choices=(0, 1), default=0, help="0=CAN1；1=CAN2")
    parser.add_argument("--bin", help="可选：与此 BIN 文件逐字节比对，默认同目录 FSE100.bin")
    args = parser.parse_args()
    if args.device < 0:
        parser.error("设备编号不能小于 0")
    trace = None
    try:
        trace = Trace()
        return run(args, trace)
    except Exception as error:
        details = traceback.format_exc()
        print("\n启动或通信失败：{}".format(error), file=sys.stderr)
        print("请关闭其他 CAN 上位机，检查驱动、设备连接及 DLL 位数。", file=sys.stderr)
        if trace is not None:
            try:
                trace.write("ERROR " + details, True)
                trace.flush()
                print("详细日志：{}".format(trace.path), file=sys.stderr)
            except OSError:
                print("日志写入失败，请保存窗口截图或输出。", file=sys.stderr)
        try:
            path = Path(__file__).resolve().with_name("can_ota_vendor_error.log")
            path.write_text("系统: {}\nPython: {}\n设备 {} CAN{}\n\n{}".format(
                platform.platform(), sys.version, args.device, args.channel + 1, details), encoding="utf-8")
        except OSError:
            pass
        return 1
    finally:
        if trace is not None:
            trace.close()


if __name__ == "__main__":
    sys.exit(main())
