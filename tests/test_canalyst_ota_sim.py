"""验证 Windows CAN 台架模拟器处理完整传输和异常重发。"""

import hashlib
import importlib.util
import io
import tempfile
import unittest
from argparse import Namespace
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch


SCRIPT = Path(__file__).resolve().parents[1] / "scripts/canalyst_ota_sim/simulate.py"
spec = importlib.util.spec_from_file_location("canalyst_ota_sim", SCRIPT)
sim = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sim)


class HostHarness:
    def __init__(self, image, expected=None):
        self.image = image
        self.frames = []
        self.logs = []
        self.device = sim.MainControllerSimulator(
            lambda can_id, data: self.frames.append((can_id, data)), expected, self.logs.append)

    def send(self, can_id, data):
        self.device.handle(can_id, data)

    def reply(self):
        can_id, data = self.frames.pop(0)
        assert can_id == 0x7F0 and len(data) == 8
        return data

    def trigger(self):
        self.send(0x700, b"\x01\x53\x56" + len(self.image).to_bytes(4, "little") + b"\0")
        assert self.reply() == bytes.fromhex("00 01 00 00 00 00 00 00")

    def version(self):
        version = b"M-0123456789ABCDEF"
        for index in range(3):
            self.send(0x700, bytes([6, index]) + version[index * 6:index * 6 + 6])
        assert self.reply() == bytes.fromhex("00 06 00 00 00 00 00 00")

    def digest(self, digest=None):
        digest = digest if digest is not None else hashlib.md5(self.image).digest()
        for index, chunk in enumerate((digest[:6], digest[6:12], digest[12:]), 1):
            self.send(0x700, bytes([2, index]) + chunk)
        assert self.reply() == bytes.fromhex("00 02 00 00 00 00 00 00")

    def batch(self, number, data, expected_written):
        count = (len(data) + 7) // 8
        self.send(0x700, bytes([7, number, number, count, 0, 0, 0, 0]))
        assert self.reply() == bytes([number, 7, 0, number, count, 0, 0, 0])
        for index in range(count):
            self.send(0x710 + index, data[index * 8:index * 8 + 8])
        assert self.reply() == (b"\x23" + expected_written.to_bytes(4, "little")
                                + len(self.image).to_bytes(3, "little"))

    def finish(self):
        self.send(0x700, b"\x03")
        return self.reply()

    def transfer(self, digest=None):
        self.trigger()
        self.version()
        self.digest(digest)
        for offset in range(0, len(self.image), 512):
            chunk = self.image[offset:offset + 512]
            self.batch(offset // 512 + 1, chunk, offset + len(chunk))
        return self.finish()


class SimulatorTests(unittest.TestCase):
    def test_complete_transfers_and_short_final_frames(self):
        for length in (1, 7, 8, 9, 511, 512, 513, 1234, 130560):
            with self.subTest(length=length):
                image = bytes((index * 31) % 256 for index in range(length))
                host = HostHarness(image, expected=image)
                self.assertEqual(host.transfer(), bytes.fromhex("00 03 00 00 00 00 00 00"))
                self.assertTrue(host.device.success)
                self.assertEqual(host.device.image, image)

    def test_trigger_digest_and_batch_retries(self):
        image = bytes(range(256)) * 3
        host = HostHarness(image)
        host.trigger()
        host.trigger()  # 触发应答丢失时应重发应答。
        host.version()
        host.digest()
        host.digest()  # MD5 应答丢失时可以重新应答。
        host.batch(1, image[:512], 512)
        host.batch(1, image[:512], 512)  # 进度应答丢失，重放不能重复追加。
        host.batch(2, image[512:], len(image))
        self.assertEqual(host.finish(), bytes.fromhex("00 03 00 00 00 00 00 00"))
        self.assertEqual(host.device.image, image)
        self.assertEqual(host.finish(), bytes.fromhex("00 03 00 00 00 00 00 00"))

    def test_wrong_md5_and_expected_binary_are_rejected(self):
        image = b"test firmware contents"
        for expected, digest in ((None, b"\0" * 16), (b"different", None)):
            with self.subTest(expected=expected, digest=digest):
                host = HostHarness(image, expected=expected)
                self.assertEqual(host.transfer(digest), bytes.fromhex("00 03 05 00 00 00 00 00"))
                self.assertFalse(host.device.success)

    def test_out_of_order_or_wrong_length_does_not_advance(self):
        host = HostHarness(b"0123456789")
        host.trigger()
        host.version()
        host.digest()
        host.send(0x700, bytes([7, 1, 1, 2, 0, 0, 0, 0]))
        host.reply()
        host.send(0x711, b"89")  # 先收到第二帧，不应报告进度。
        host.send(0x710, b"wrong")
        self.assertFalse(host.frames)
        self.assertEqual(host.device.image, b"")
        host.batch(1, host.image, 10)  # APP 重发批头后正常接收。
        self.assertEqual(host.finish(), bytes.fromhex("00 03 00 00 00 00 00 00"))

    def test_rejects_subcontroller_and_invalid_size(self):
        host = HostHarness(b"abc")
        host.send(0x700, bytes.fromhex("01 53 55 03 00 00 00 00"))
        host.send(0x700, bytes.fromhex("01 53 56 00 00 00 00 00"))
        self.assertFalse(host.frames)
        self.assertEqual(host.device.phase, "idle")

    def test_usb_timeout_records_stage_and_underlying_exception(self):
        def fail():
            raise TimeoutError(10060, "Operation timed out")
        with self.assertRaises(sim.DriverStageError) as captured:
            sim.at_stage("读取 CAN 盒接收缓冲区", fail)
        self.assertIn("读取 CAN 盒接收缓冲区", str(captured.exception))
        self.assertIn("10060", str(captured.exception))
        self.assertIsInstance(captured.exception.__cause__, TimeoutError)

    def test_error_log_preserves_exception_chain(self):
        with tempfile.TemporaryDirectory() as directory:
            script = str(Path(directory) / "simulate.py")
            with patch.object(sim, "__file__", script), \
                 patch.object(sim, "dependencies", side_effect=TimeoutError(10060, "Operation timed out")), \
                 patch("sys.argv", [script]), redirect_stderr(io.StringIO()):
                self.assertEqual(sim.main(), 1)
            contents = (Path(directory) / "can_ota_error.log").read_text(encoding="utf-8")
            self.assertIn("加载 USB 驱动", contents)
            self.assertIn("10060", contents)

    def test_driver_loop_sends_heartbeat_and_handles_short_frames(self):
        image = b"0123456789"
        digest = hashlib.md5(image).digest()
        version = b"M-0123456789ABCDEF"
        messages = [(0x700, b"\x01\x53\x56" + len(image).to_bytes(4, "little") + b"\0")]
        messages += [(0x700, bytes([6, i]) + version[6*i:6*i+6]) for i in range(3)]
        messages += [(0x700, b"\x02\x01" + digest[:6]),
                     (0x700, b"\x02\x02" + digest[6:12]),
                     (0x700, b"\x02\x03" + digest[12:]),
                     (0x700, bytes([7, 1, 1, 2, 0, 0, 0, 0])),
                     (0x710, image[:8]), (0x711, image[8:]), (0x700, b"\x03")]

        class Message:
            def __init__(self):
                self.can_id = self.time_flag = self.data_len = 0
                self.data = [0] * 8

        class Device:
            def __init__(self):
                self.sent, self.stopped = [], False

            def init(self, channel, bitrate):
                self.config = (channel, bitrate)

            def send(self, channel, message):
                self.sent.append((channel, message.can_id, bytes(message.data[:message.data_len])))

            def receive(self, channel):
                if not messages:
                    raise KeyboardInterrupt
                can_id, data = messages.pop(0)
                return [SimpleNamespace(can_id=can_id, data_len=len(data),
                                        data=data.ljust(8, b"\0"), remote=False, extended=False)]

            def stop(self, channel):
                self.stopped = True

        device = Device()
        backend = object()
        find_calls = []
        def original_find(*args, **kwargs):
            find_calls.append(kwargs)
            return []
        usb_core = SimpleNamespace(find=original_find)

        def create_device(device_index):
            self.assertEqual(device_index, 0)
            # 驱动的 USB 枚举在构造期间使用提供的 libusb backend。
            usb_core.find()
            self.assertIs(find_calls[-1]["backend"], backend)
            return device

        driver = SimpleNamespace(CanalystDevice=create_device, Message=Message)
        args = Namespace(list=False, device=0, channel=0, bin=None)
        with patch.object(sim, "dependencies", return_value=(driver, usb_core, None, backend)), \
             patch.object(sim, "find_devices", return_value=[object()]), \
             patch("builtins.input", return_value="YES"), \
             patch.object(sim.time, "sleep"), redirect_stdout(io.StringIO()):
            self.assertEqual(sim.run(args), 0)
        self.assertEqual(device.config, (0, 500000))
        self.assertIs(usb_core.find, original_find)
        self.assertTrue(device.stopped)
        self.assertIn((0, sim.HEARTBEAT_ID, sim.HEARTBEAT), device.sent)
        self.assertIn((0, 0x7F0, bytes.fromhex("00 03 00 00 00 00 00 00")), device.sent)


if __name__ == "__main__":
    unittest.main()
