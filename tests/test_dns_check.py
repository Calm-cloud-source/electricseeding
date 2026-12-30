# 说明：检查 DNS 回退的判断、应答解析及网络状态保护。
import contextlib
import importlib.util
import io
import socket
import struct
import subprocess
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("dns_check", ROOT / "scripts/dns-check.py")
dns = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(dns)


class DnsPacketTests(unittest.TestCase):
    def setUp(self):
        self.question = b"\x06github\x03com\0\0\1\0\1"

    def reply(self, flags=0x8180, identifier=42, address="185.199.110.133"):
        header = struct.pack("!HHHHHH", identifier, flags, 1, 1, 0, 0)
        answer = b"\xc0\x0c" + struct.pack("!HHIH", 1, 1, 60, 4) + socket.inet_aton(address)
        return header + self.question + answer

    def test_accepts_matching_public_answer(self):
        self.assertEqual(dns.parse_dns_reply(self.reply(), 42, self.question), "ok")

    def test_refuses_wrong_id_and_truncated_message(self):
        with self.assertRaises(ValueError):
            dns.parse_dns_reply(self.reply(identifier=43), 42, self.question)
        with self.assertRaises(ValueError):
            dns.parse_dns_reply(self.reply(flags=0x8380), 42, self.question)

    def test_distinguishes_refused_and_private_answers(self):
        self.assertEqual(dns.parse_dns_reply(self.reply(flags=0x8185), 42, self.question), "denied")
        self.assertEqual(dns.parse_dns_reply(self.reply(flags=0x8183), 42, self.question), "denied")
        self.assertEqual(dns.parse_dns_reply(self.reply(address="192.168.1.1"), 42, self.question), "error")


class NetworkSnapshotTests(unittest.TestCase):
    def make_nmcli(self, profile=None, active=None):
        if profile is None:
            profile = "uuid-1\n802-11-wireless\nauto\nno\n\n\nauto\nno\n\n\n"
        if active is None:
            active = "802-11-wireless:wlan1\nloopback:lo\n"

        def run(*args):
            if args[-3:] == ("device", "show", "wlan1"):
                if args[1] == "GENERAL.STATE,GENERAL.TYPE,GENERAL.CON-PATH":
                    return "100 (connected)\nwifi\n/org/freedesktop/NetworkManager/ActiveConnection/2\n"
                if args[1] == "IP4.DNS":
                    return "172.20.10.1\n"
                if args[1] == "IP6.DNS":
                    return "fe80::1\n"
            if args[-3:] == ("connection", "show", "--active"):
                return active
            if args[-3:-1] == ("connection", "show"):
                return profile
            raise AssertionError(args)
        return run

    def snapshot(self, **kwargs):
        with mock.patch.object(dns, "command", return_value="223.6.6.6 via 172.20.10.1 dev wlan1\n"), \
             mock.patch.object(dns, "nmcli", side_effect=self.make_nmcli(**kwargs)):
            return dns.network_snapshot()

    def test_detects_other_interface_and_dhcp_resolvers(self):
        self.assertEqual(self.snapshot(), ("wlan1", "/org/freedesktop/NetworkManager/ActiveConnection/2",
                                           "uuid-1", ("172.20.10.1", "fe80::1")))

    def test_preserves_configured_dns(self):
        profile = "uuid-1\n802-11-wireless\nauto\nno\n10.0.0.1\n\nauto\nno\n\n\n"
        with self.assertRaisesRegex(RuntimeError, "自定义"):
            self.snapshot(profile=profile)

    def test_preserves_other_active_networks_and_vpn(self):
        with self.assertRaisesRegex(RuntimeError, "其他活动连接"):
            self.snapshot(active="802-11-wireless:wlan1\nvpn:tun0\n")


class RecoveryTests(unittest.TestCase):
    snapshot = ("wlan1", "/org/freedesktop/NetworkManager/ActiveConnection/2",
                "uuid-1", ("172.20.10.1",))
    failed_host = "github.com"

    def run_check(self, lookup, query="ok", snapshots=None, dry_run=False):
        if snapshots is None:
            snapshots = [self.snapshot, self.snapshot]
        with mock.patch.object(dns, "network_snapshot", side_effect=snapshots), \
             mock.patch.object(dns, "resolves", side_effect=lookup), \
             mock.patch.object(dns, "query_dns", side_effect=query if callable(query) else lambda *args: query), \
             mock.patch.object(dns, "nmcli") as nm, contextlib.redirect_stdout(io.StringIO()):
            result = dns.check(dry_run=dry_run)
            return result, nm

    def test_healthy_network_is_not_changed(self):
        result, nm = self.run_check(lambda host: True)
        self.assertEqual(result, 0)
        nm.assert_not_called()

    def test_transient_lookup_failure_is_not_changed(self):
        attempts = {}
        def lookup(host):
            attempts[host] = attempts.get(host, 0) + 1
            return host != self.failed_host or attempts[host] > 1
        result, nm = self.run_check(lookup)
        self.assertEqual(result, 0)
        nm.assert_not_called()

    def test_failed_public_dns_or_explicit_refusal_never_changes_network(self):
        lookup = lambda host: host != self.failed_host
        for query in (lambda server, *args: "error",
                      lambda server, *args: "denied" if server == "172.20.10.1" else "ok"):
            result, nm = self.run_check(lookup, query=query)
            self.assertEqual(result, 1)
            nm.assert_not_called()

    def test_network_change_during_checks_never_changes_network(self):
        lookup = lambda host: host != self.failed_host
        changed = ("wlan1", "/org/freedesktop/NetworkManager/ActiveConnection/3", "uuid-2", ())
        result, nm = self.run_check(lookup, snapshots=[self.snapshot, changed])
        self.assertEqual(result, 1)
        nm.assert_not_called()

    def test_success_changes_only_active_device_and_rechecks(self):
        attempts = {}
        def lookup(host):
            attempts[host] = attempts.get(host, 0) + 1
            return host != self.failed_host or attempts[host] >= 3
        result, nm = self.run_check(lookup)
        self.assertEqual(result, 0)
        nm.assert_called_once_with("device", "modify", "wlan1", "ipv4.ignore-auto-dns", "yes",
                                   "ipv4.dns", "223.6.6.6", "ipv6.ignore-auto-dns", "yes")

    def test_dry_run_does_not_modify(self):
        result, nm = self.run_check(lambda host: host != self.failed_host, dry_run=True)
        self.assertEqual(result, 0)
        nm.assert_not_called()

    def test_unchanged_failed_resolution_is_reported_after_switch(self):
        result, nm = self.run_check(lambda host: host != self.failed_host)
        self.assertEqual(result, 1)
        nm.assert_called_once()

    def test_no_network_skips_changes(self):
        with mock.patch.object(dns, "network_snapshot", side_effect=subprocess.TimeoutExpired("ip", 5)), \
             mock.patch.object(dns, "nmcli") as nm, contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(dns.check(), 1)
            nm.assert_not_called()


if __name__ == "__main__":
    unittest.main()
