#!/usr/bin/env python3
"""仅检查厂家 DLL 能否打开 USB 设备，不启动 CAN 通道或发送 CAN 报文。"""

import platform
import struct
import sys
import traceback
from pathlib import Path

from controlcan_vendor import DEVICE_TYPE_CANALYST_II, DWORD, load_vendor_dll


def check_open(dll):
    """打开后立即关闭；返回厂家接口的原始返回值。"""
    dll.VCI_OpenDevice.argtypes = [DWORD, DWORD, DWORD]
    dll.VCI_OpenDevice.restype = DWORD
    dll.VCI_CloseDevice.argtypes = [DWORD, DWORD]
    dll.VCI_CloseDevice.restype = DWORD
    result = dll.VCI_OpenDevice(DEVICE_TYPE_CANALYST_II, 0, 0)
    if result == 1:
        close_result = dll.VCI_CloseDevice(DEVICE_TYPE_CANALYST_II, 0)
        return result, close_result
    return result, None


def main():
    lines = ["系统: {}".format(platform.platform()),
             "Python: {} 位 {}".format(struct.calcsize("P") * 8, sys.version),
             "仅检查打开和关闭设备，不启动 CAN，不发送 CAN 报文。"]
    success = False
    try:
        result, close_result = check_open(load_vendor_dll())
        lines.append("VCI_OpenDevice(4, 0, 0): {}".format(result))
        if close_result is not None:
            lines.append("VCI_CloseDevice(4, 0): {}".format(close_result))
        success = result == 1 and close_result == 1
        lines.append("结果：设备打开并关闭成功。" if success else "结果：厂家接口打开或关闭设备失败。")
    except Exception:
        lines.append("结果：检查失败。\n{}".format(traceback.format_exc()))
    text = "\n".join(lines) + "\n"
    print(text)
    try:
        path = Path(__file__).resolve().with_name("can_open_check.log")
        path.write_text(text, encoding="utf-8-sig")
        print("诊断日志：{}".format(path))
    except OSError as error:
        print("无法保存日志：{}".format(error))
    return 0 if success else 1


if __name__ == "__main__":
    sys.exit(main())
