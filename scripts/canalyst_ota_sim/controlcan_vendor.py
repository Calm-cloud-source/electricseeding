"""创芯 ControlCAN.dll 适配层，只用于平板和 CAN 盒隔离台架。"""

import ctypes
import struct
from pathlib import Path

DWORD = ctypes.c_uint32
BYTE = ctypes.c_uint8
INT = ctypes.c_int32
DEVICE_TYPE_CANALYST_II = 4
DEVICE_LOST = 0xFFFFFFFF
BUFFER_SIZE = 2500  # 厂商建议接收数组大于 2000 帧。


class InitConfig(ctypes.Structure):
    _fields_ = [("AccCode", DWORD), ("AccMask", DWORD), ("Reserved", DWORD),
                ("Filter", BYTE), ("Timing0", BYTE), ("Timing1", BYTE), ("Mode", BYTE)]


class CanFrame(ctypes.Structure):
    _fields_ = [("ID", DWORD), ("TimeStamp", DWORD), ("TimeFlag", BYTE), ("SendType", BYTE),
                ("RemoteFlag", BYTE), ("ExternFlag", BYTE), ("DataLen", BYTE),
                ("Data", BYTE * 8), ("Reserved", BYTE * 3)]


assert ctypes.sizeof(InitConfig) == 16
assert ctypes.sizeof(CanFrame) == 24


def load_vendor_dll(path=None):
    path = Path(path) if path else Path(__file__).resolve().with_name("ControlCAN.dll")
    if not path.is_file():
        raise RuntimeError("找不到厂家 ControlCAN.dll：{}".format(path))
    try:
        return ctypes.WinDLL(str(path))
    except (OSError, AttributeError) as error:
        raise RuntimeError("无法加载厂家 DLL；请确认 DLL 与 Python 位数一致（当前 {} 位），"
                           "并检查所需运行库：{}".format(struct.calcsize("P") * 8, error)) from error


class VendorCan:
    def __init__(self, index=0, channel=0, dll=None):
        self.index = index
        self.channel = channel
        self.dll = dll if dll is not None else load_vendor_dll()
        self.opened = False
        self.started = False
        self.rx_buffer = (CanFrame * BUFFER_SIZE)()
        self.configure_abi()

    def configure_abi(self):
        signatures = {
            "VCI_OpenDevice": ([DWORD, DWORD, DWORD], DWORD),
            "VCI_CloseDevice": ([DWORD, DWORD], DWORD),
            "VCI_InitCAN": ([DWORD, DWORD, DWORD, ctypes.POINTER(InitConfig)], DWORD),
            "VCI_StartCAN": ([DWORD, DWORD, DWORD], DWORD),
            "VCI_Transmit": ([DWORD, DWORD, DWORD, ctypes.POINTER(CanFrame), DWORD], DWORD),
            "VCI_Receive": ([DWORD, DWORD, DWORD, ctypes.POINTER(CanFrame), DWORD, INT], DWORD),
        }
        for name, (arguments, result) in signatures.items():
            function = getattr(self.dll, name)
            function.argtypes = arguments
            function.restype = result

    @staticmethod
    def check(name, result):
        if result != 1:
            detail = "设备不存在或已断开" if result == DEVICE_LOST else "返回值 {}".format(result)
            raise RuntimeError("{} 失败：{}".format(name, detail))

    def open(self):
        self.check("打开设备", self.dll.VCI_OpenDevice(DEVICE_TYPE_CANALYST_II, self.index, 0))
        self.opened = True
        try:
            # 厂商文档：接收所有帧、500 kbps、正常工作模式。
            config = InitConfig(0, 0xFFFFFFFF, 0, 1, 0x00, 0x1C, 0)
            self.check("初始化 CAN{}".format(self.channel + 1),
                       self.dll.VCI_InitCAN(DEVICE_TYPE_CANALYST_II, self.index, self.channel, ctypes.byref(config)))
            self.check("启动 CAN{}".format(self.channel + 1),
                       self.dll.VCI_StartCAN(DEVICE_TYPE_CANALYST_II, self.index, self.channel))
            self.started = True
        except Exception:
            self.close()
            raise

    def send(self, can_id, data):
        if not self.started:
            raise RuntimeError("CAN 通道未启动")
        data = bytes(data)
        if can_id < 0 or can_id > 0x7FF or not 0 < len(data) <= 8:
            raise ValueError("CAN 帧 ID 或长度无效")
        frame = CanFrame()
        frame.ID = can_id
        frame.SendType = 0  # 正常发送，设备会对失败的帧重发。
        frame.DataLen = len(data)
        for i, value in enumerate(data):
            frame.Data[i] = value
        result = self.dll.VCI_Transmit(DEVICE_TYPE_CANALYST_II, self.index, self.channel,
                                       ctypes.byref(frame), 1)
        self.check("发送 CAN 帧 0x{:03X}".format(can_id), result)

    def receive(self):
        if not self.started:
            raise RuntimeError("CAN 通道未启动")
        count = self.dll.VCI_Receive(DEVICE_TYPE_CANALYST_II, self.index, self.channel,
                                    self.rx_buffer, BUFFER_SIZE, 0)
        if count == DEVICE_LOST:
            raise RuntimeError("CAN 盒不存在或 USB 已断开")
        if count > BUFFER_SIZE:
            raise RuntimeError("厂家库返回的接收帧数无效：{}".format(count))
        return [(frame.ID, bytes(frame.Data[:frame.DataLen])) for frame in self.rx_buffer[:count]
                if not frame.RemoteFlag and not frame.ExternFlag and 0 < frame.DataLen <= 8]

    def close(self):
        if self.opened:
            self.opened = False
            self.started = False
            self.dll.VCI_CloseDevice(DEVICE_TYPE_CANALYST_II, self.index)
