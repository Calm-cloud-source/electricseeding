# 说明：检查 NTP 时间解析、来源一致性及校时处理。
import importlib.util
import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("time_sync", ROOT / "scripts/time-sync.py")
sync = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(sync)


def ntp_timestamp(unix):
    return struct.pack("!II", (int(unix) + sync.NTP_EPOCH) % sync.NTP_ERA, 0)


def response(origin, unix=1800000000):
    data = bytearray(48)
    data[0] = 0x24  # NTPv4 server, synchronized
    data[1] = 2
    data[24:32] = origin
    data[32:40] = ntp_timestamp(unix)
    data[40:48] = ntp_timestamp(unix)
    return data


class TimeSyncTests(unittest.TestCase):
    def test_valid_response_and_2036_era(self):
        origin = b"12345678"
        for unix in (1800000000, 2200000000):
            self.assertEqual(sync.parse_reply(response(origin, unix), origin), unix)

    def test_invalid_response_is_rejected(self):
        origin = b"12345678"
        invalid = [b"short", response(b"87654321"), response(origin), response(origin), response(origin)]
        invalid[2][0] = 0xe4  # leap indicator: unsynchronized
        invalid[3][0] = 0x23  # client mode, not server
        invalid[4][1] = 0     # kiss-of-death packet
        for packet in invalid:
            with self.subTest(packet=packet):
                with self.assertRaises(ValueError):
                    sync.parse_reply(packet, origin)
        with self.assertRaises(ValueError):
            sync.parse_reply(response(origin, 1640995200), origin)  # 2022, out of range

    def test_uses_two_agreeing_independent_servers(self):
        values = {sync.SERVERS[0]: 1000.0, sync.SERVERS[1]: 3000.0, sync.SERVERS[2]: 1001.0}
        offset, servers = sync.find_agreed_offset(lambda host: values[host])
        self.assertEqual(offset, 1000.5)
        self.assertEqual(servers, (sync.SERVERS[0], sync.SERVERS[2]))

    def test_one_server_or_disagreement_does_not_set_time(self):
        for replies in ([1000.0, OSError("offline"), OSError("offline"), OSError("offline")],
                        [1000.0, 2000.0, 3000.0, 4000.0]):
            replies = iter(replies)
            def query(_host):
                value = next(replies)
                if isinstance(value, Exception):
                    raise value
                return value
            with self.subTest(replies=replies):
                with self.assertRaises(RuntimeError):
                    sync.find_agreed_offset(query)

    def test_recent_success_cache_is_based_on_monotonic_time(self):
        with tempfile.TemporaryDirectory() as temp:
            with mock.patch.object(sync, "SUCCESS_FILE", os.path.join(temp, "stamp")):
                self.assertFalse(sync.recently_synchronized(100))
                sync.save_success(100)
                self.assertTrue(sync.recently_synchronized(101))
                self.assertFalse(sync.recently_synchronized(99))
                self.assertFalse(sync.recently_synchronized(100 + sync.SUCCESS_INTERVAL))

    def test_check_mode_never_changes_clocks_or_marker(self):
        with mock.patch.object(sys, "argv", ["time-sync.py", "--check"]), \
             mock.patch.object(sync, "find_agreed_offset", return_value=(1800000000, ("one", "two"))), \
             mock.patch.object(sync.time, "clock_settime") as set_clock, \
             mock.patch.object(sync, "update_hardware_clock") as set_rtc, \
             mock.patch.object(sync, "save_success") as save:
            self.assertEqual(sync.main(), 0)
            set_clock.assert_not_called()
            set_rtc.assert_not_called()
            save.assert_not_called()

    def test_sync_writes_system_then_hardware_clock(self):
        calls = []
        with mock.patch.object(sys, "argv", ["time-sync.py"]), \
             mock.patch.object(sync, "recently_synchronized", return_value=False), \
             mock.patch.object(sync, "find_agreed_offset", return_value=(1800000000, ("one", "two"))), \
             mock.patch.object(sync.time, "clock_settime", side_effect=lambda *_: calls.append("system")), \
             mock.patch.object(sync, "update_hardware_clock", side_effect=lambda: calls.append("rtc")), \
             mock.patch.object(sync, "save_success", side_effect=lambda _: calls.append("saved")):
            self.assertEqual(sync.main(), 0)
            self.assertEqual(calls, ["system", "rtc", "saved"])

    def test_failed_network_leaves_clocks_unchanged(self):
        with mock.patch.object(sys, "argv", ["time-sync.py"]), \
             mock.patch.object(sync, "recently_synchronized", return_value=False), \
             mock.patch.object(sync, "find_agreed_offset", side_effect=RuntimeError("offline")), \
             mock.patch.object(sync.time, "clock_settime") as set_clock, \
             mock.patch.object(sync, "update_hardware_clock") as set_rtc:
            self.assertEqual(sync.main(), 1)
            set_clock.assert_not_called()
            set_rtc.assert_not_called()

    def test_failed_system_clock_write_does_not_touch_rtc(self):
        with mock.patch.object(sys, "argv", ["time-sync.py"]), \
             mock.patch.object(sync, "recently_synchronized", return_value=False), \
             mock.patch.object(sync, "find_agreed_offset", return_value=(1800000000, ("one", "two"))), \
             mock.patch.object(sync.time, "clock_settime", side_effect=PermissionError("denied")), \
             mock.patch.object(sync, "update_hardware_clock") as set_rtc, \
             mock.patch.object(sync, "save_success") as save:
            self.assertEqual(sync.main(), 1)
            set_rtc.assert_not_called()
            save.assert_not_called()

    def test_hardware_clock_uses_existing_system_configuration(self):
        result = subprocess.CompletedProcess([], 0, "", "")
        with mock.patch.object(sync.shutil, "which", return_value="/usr/sbin/hwclock"), \
             mock.patch.object(sync.subprocess, "run", return_value=result) as run:
            sync.update_hardware_clock()
            self.assertEqual(run.call_args[0][0], ["/usr/sbin/hwclock", "--systohc"])


if __name__ == "__main__":
    unittest.main()
