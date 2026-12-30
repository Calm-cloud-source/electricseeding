"""检查创芯 ControlCAN 接口的数据布局、收发与错误处理。"""

import ctypes
import importlib.util
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch


path = Path(__file__).resolve().parents[1] / "scripts/canalyst_ota_sim/controlcan_vendor.py"
spec = importlib.util.spec_from_file_location("controlcan_vendor", path)
vendor = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vendor)

check_path = path.with_name("check_vendor_open.py")
check_spec = importlib.util.spec_from_file_location("check_vendor_open", check_path)
check = importlib.util.module_from_spec(check_spec)
with patch.dict("sys.modules", {"controlcan_vendor": vendor}):
    check_spec.loader.exec_module(check)


class FakeFunction:
    def __init__(self, function):
        self.function = function
        self.argtypes = self.restype = None

    def __call__(self, *args):
        return self.function(*args)


class FakeDll:
    def __init__(self):
        self.calls = []
        self.rx_frames = []
        self.result_receive = None
        self.result_init = 1
        self.result_send = 1
        for name, fn in (("VCI_OpenDevice", self.open), ("VCI_CloseDevice", self.close),
                         ("VCI_InitCAN", self.init), ("VCI_StartCAN", self.start),
                         ("VCI_Transmit", self.send), ("VCI_Receive", self.receive)):
            setattr(self, name, FakeFunction(fn))

    def open(self, *args):
        self.calls.append(("open", args))
        return 1

    def close(self, *args):
        self.calls.append(("close", args))
        return 1

    def init(self, device, index, channel, pointer):
        value = ctypes.cast(pointer, ctypes.POINTER(vendor.InitConfig)).contents
        config = tuple(getattr(value, name) for name, _ in vendor.InitConfig._fields_)
        self.calls.append(("init", (device, index, channel, config)))
        return self.result_init

    def start(self, *args):
        self.calls.append(("start", args))
        return 1

    def send(self, device, index, channel, pointer, count):
        frame = ctypes.cast(pointer, ctypes.POINTER(vendor.CanFrame)).contents
        self.calls.append(("send", (device, index, channel, count, frame.ID, frame.SendType,
                                    frame.RemoteFlag, frame.ExternFlag, bytes(frame.Data[:frame.DataLen]))))
        return self.result_send

    def receive(self, device, index, channel, buffer, capacity, wait):
        self.calls.append(("receive", (device, index, channel, capacity, wait)))
        if self.result_receive is not None:
            return self.result_receive
        for i, (can_id, data, extended, remote) in enumerate(self.rx_frames):
            buffer[i].ID, buffer[i].DataLen = can_id, len(data)
            buffer[i].ExternFlag, buffer[i].RemoteFlag = extended, remote
            for j, value in enumerate(data):
                buffer[i].Data[j] = value
        return len(self.rx_frames)


class VendorTests(unittest.TestCase):
    def setUp(self):
        self.dll = FakeDll()
        self.can = vendor.VendorCan(index=0, channel=1, dll=self.dll)

    def test_layout_and_open_sequence(self):
        self.assertEqual(ctypes.sizeof(vendor.InitConfig), 16)
        self.assertEqual(ctypes.sizeof(vendor.CanFrame), 24)
        self.assertEqual(vendor.CanFrame.Data.offset, 13)
        self.can.open()
        self.assertEqual(self.dll.calls, [
            ("open", (4, 0, 0)),
            ("init", (4, 0, 1, (0, 0xFFFFFFFF, 0, 1, 0, 0x1C, 0))),
            ("start", (4, 0, 1))])
        self.can.close()
        self.assertEqual(self.dll.calls[-1], ("close", (4, 0)))

    def test_dll_loader_supports_matching_32_and_64_bit_python(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "ControlCAN.dll"
            path.touch()
            for pointer_size in (4, 8):
                with self.subTest(pointer_size=pointer_size):
                    with patch.object(vendor.struct, "calcsize", return_value=pointer_size), \
                         patch.object(vendor.ctypes, "WinDLL", return_value=self.dll, create=True) as load:
                        self.assertIs(vendor.load_vendor_dll(path), self.dll)
                        load.assert_called_once_with(str(path))

    def test_open_diagnostic_never_starts_or_sends_on_can(self):
        self.assertEqual(check.check_open(self.dll), (1, 1))
        self.assertEqual(self.dll.calls, [("open", (4, 0, 0)), ("close", (4, 0))])

    def test_open_diagnostic_does_not_close_failed_open(self):
        self.dll.VCI_OpenDevice.function = lambda *_: 0
        self.assertEqual(check.check_open(self.dll), (0, None))
        self.assertEqual(self.dll.calls, [])

    def test_transmit_and_receive_short_frame(self):
        self.can.open()
        self.can.send(0x1C3, bytes.fromhex("80 00 00 00 00 00 00 01"))
        self.assertEqual(self.dll.calls[-1], ("send", (4, 0, 1, 1, 0x1C3, 0, 0, 0,
                                                       bytes.fromhex("80 00 00 00 00 00 00 01"))))
        self.dll.rx_frames = [(0x700, b"\x02\x03\x11\x22\x33\x44", False, False),
                              (0x700, b"\x00", True, False),
                              (0x700, b"\x00", False, True)]
        self.assertEqual(self.can.receive(), [(0x700, b"\x02\x03\x11\x22\x33\x44")])
        self.assertEqual(self.dll.calls[-1], ("receive", (4, 0, 1, 2500, 0)))

    def test_failures_and_close_after_failed_init(self):
        self.dll.result_init = 0
        with self.assertRaisesRegex(RuntimeError, "初始化"):
            self.can.open()
        self.assertEqual(self.dll.calls[-1], ("close", (4, 0)))
        self.dll.result_init = 1
        self.can.open()
        self.dll.result_send = 0xFFFFFFFF
        with self.assertRaisesRegex(RuntimeError, "断开"):
            self.can.send(0x7F0, b"\0")
        self.dll.result_receive = 0xFFFFFFFF
        with self.assertRaisesRegex(RuntimeError, "断开"):
            self.can.receive()
        self.dll.result_receive = 2501
        with self.assertRaisesRegex(RuntimeError, "无效"):
            self.can.receive()


if __name__ == "__main__":
    unittest.main()
