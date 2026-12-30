#!/usr/bin/env python3
"""用用户提供的创芯 ControlCAN.dll 模拟主控 OTA。"""

import argparse
import platform
import sys
import time
import traceback
from pathlib import Path

from controlcan_vendor import VendorCan
from simulate import HEARTBEAT, HEARTBEAT_ID, MainControllerSimulator, log


def run(args):
    expected = Path(args.bin).read_bytes() if args.bin else None
    print("仅用于 CAN 盒与平板单独连接的测试台架；请断开真实控制器和车辆。")
    if input("确认已断开真实设备？输入 YES 开始：").strip().upper() != "YES":
        print("已取消。")
        return 1
    log("正在加载创芯原厂 ControlCAN.dll……")
    adapter = VendorCan(index=args.device, channel=args.channel)
    try:
        log("正在打开设备 {} 的 CAN{}……".format(args.device, args.channel + 1))
        adapter.open()
        log("原厂接口已打开：CAN{}，500 kbps。".format(args.channel + 1))
        simulator = MainControllerSimulator(adapter.send, expected)
        log("开始发送 200 ms 待机心跳，等待平板升级请求。按 Ctrl+C 退出。")
        deadline = 0.0
        heartbeat_logged = False
        receive_logged = False
        while True:
            now = time.monotonic()
            if now >= deadline:
                adapter.send(HEARTBEAT_ID, HEARTBEAT)
                deadline = now + 0.2
                if not heartbeat_logged:
                    log("首条心跳已交给 CAN 盒；请确认平板是否显示待机、零车速。")
                    heartbeat_logged = True
            frames = adapter.receive()
            if not receive_logged:
                log("厂家接口读取接收缓存正常，等待升级请求。")
                receive_logged = True
            for can_id, data in frames:
                simulator.handle(can_id, data)
            time.sleep(0.03)
    except KeyboardInterrupt:
        print("\n已停止模拟。")
    finally:
        adapter.close()
    return 0


def main():
    parser = argparse.ArgumentParser(description="创芯原厂接口主控 OTA 模拟器，仅用于隔离台架")
    parser.add_argument("--device", type=int, default=0, help="USB 设备编号，默认 0")
    parser.add_argument("--channel", type=int, choices=(0, 1), default=0,
                        help="0 对应 CAN1，1 对应 CAN2；默认 0")
    parser.add_argument("--bin", help="可选：与此 BIN 文件逐字节比对")
    args = parser.parse_args()
    if args.device < 0:
        parser.error("设备编号不能小于 0")
    try:
        return run(args)
    except Exception as error:
        print("\n启动或通信失败：{}".format(error), file=sys.stderr)
        print("请关闭其他 CAN 上位机，检查驱动、设备连接，以及 Python 和 DLL 的位数是否一致。", file=sys.stderr)
        path = Path(__file__).resolve().with_name("can_ota_vendor_error.log")
        try:
            text = "系统: {}\nPython: {}\n设备编号: {}  CAN{}\n\n{}".format(
                platform.platform(), sys.version, args.device, args.channel + 1, traceback.format_exc())
            path.write_text(text, encoding="utf-8")
            print("详细错误已保存到：{}".format(path), file=sys.stderr)
        except OSError:
            print("无法写入错误日志，请记录窗口中的完整错误。", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
