# 说明：检查单实例、升级锁和等待窗口等启动流程。
"""Exercise real process locks, activation, and the install waiting window.

Set STARTUP_TEST_BUILD and QEMU_AARCH64; Qt runs offscreen against the device SDK.
"""
import fcntl
import importlib.util
import json
import os
from pathlib import Path
import selectors
import subprocess
import tempfile
import time
import unittest
from unittest import mock


PROJECT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("ota_updater", PROJECT / "scripts/ota-updater.py")
updater = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(updater)
BUILD = Path(os.environ["STARTUP_TEST_BUILD"])
QEMU = os.environ["QEMU_AARCH64"]
SDK = Path(os.environ["DEVICE_SYSROOT"])
LIBRARY_PATH = ":".join(str(SDK / p) for p in (
    "usr/lib/aarch64-linux-gnu", "lib/aarch64-linux-gnu",
    "usr/lib/mesa-diverted/aarch64-linux-gnu", "usr/lib", "lib", "usr/lib/qt5/lib"))


def command(name, *args):
    return [QEMU, "-L", str(SDK), "-E", "LD_LIBRARY_PATH=" + LIBRARY_PATH,
            "-E", "QT_QPA_PLATFORM=offscreen",
            "-E", "QT_QPA_PLATFORM_PLUGIN_PATH=" + str(SDK / "usr/lib/aarch64-linux-gnu/qt5/plugins/platforms"),
            str(BUILD / name), *args]


def wait_for_line(process, expected, timeout=10):
    selector = selectors.DefaultSelector()
    selector.register(process.stdout, selectors.EVENT_READ)
    try:
        if not selector.select(timeout):
            raise AssertionError("timed out waiting for " + expected)
        line = process.stdout.readline().strip()
        if line != expected:
            raise AssertionError("expected {!r}, received {!r}".format(expected, line))
    finally:
        selector.close()


class StartupTests(unittest.TestCase):
    def test_ready_socket_responds_only_from_running_instance(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-ready-") as directory:
            primary = subprocess.Popen(command("instance_test", directory), stdout=subprocess.PIPE,
                                       stderr=subprocess.PIPE, text=True, bufsize=1)
            try:
                wait_for_line(primary, "PRIMARY")
                with mock.patch.object(updater, "APP_READY_SOCKET",
                                       str(Path(directory) / ".electricseeding-instance.socket")):
                    self.assertTrue(updater.app_is_ready())
                wait_for_line(primary, "ACTIVATED")
                self.assertEqual(primary.wait(timeout=10), 0)
            finally:
                if primary.poll() is None:
                    primary.kill()
                primary.communicate(timeout=5)

    def test_single_instance_activation_and_crash_recovery(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-instance-") as directory:
            cmd = command("instance_test", directory)
            primary = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1)
            try:
                wait_for_line(primary, "PRIMARY")
                duplicate = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
                self.assertEqual(duplicate.returncode, 42, duplicate.stderr)
                wait_for_line(primary, "ACTIVATED")
                self.assertEqual(primary.wait(timeout=10), 0)
                replacement = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1)
                try:
                    wait_for_line(replacement, "PRIMARY")
                    replacement.kill()
                    replacement.wait(timeout=5)
                    after_crash = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1)
                    try:
                        wait_for_line(after_crash, "PRIMARY")
                    finally:
                        after_crash.kill()
                        after_crash.communicate(timeout=5)
                finally:
                    if replacement.poll() is None:
                        replacement.kill()
                    replacement.communicate(timeout=5)
            finally:
                if primary.poll() is None:
                    primary.kill()
                primary.communicate(timeout=5)

    def test_waiter_stays_during_install_and_exits_after_unlock(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-waiter-") as directory:
            lock_path = Path(directory) / "update.lock"
            waiter_path = Path(directory) / "waiter.lock"
            env = dict(os.environ, ELECTRICSEEDING_TEST_UPDATE_LOCK=str(lock_path),
                       ELECTRICSEEDING_TEST_WAITER_LOCK=str(waiter_path))
            with lock_path.open("w") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                first = subprocess.Popen(command("update_waiter_test"), env=env,
                                         stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                try:
                    deadline = time.monotonic() + 10
                    while not waiter_path.exists() and time.monotonic() < deadline:
                        self.assertIsNone(first.poll(), first.stderr.read().decode() if first.poll() is not None else "")
                        time.sleep(0.05)
                    self.assertTrue(waiter_path.exists(), "waiting window did not start")
                    second = subprocess.run(command("update_waiter_test"), env=env, capture_output=True, timeout=10)
                    self.assertEqual(second.returncode, 0, second.stderr.decode())
                    self.assertIsNone(first.poll(), "waiting window closed before the installation ended")
                    fcntl.flock(lock, fcntl.LOCK_UN)
                    out, err = first.communicate(timeout=10)
                    self.assertEqual(first.returncode, 0, err.decode())
                finally:
                    if first.poll() is None:
                        first.kill()
                        first.communicate(timeout=5)
            no_update = subprocess.run(command("update_waiter_test"), env=env, capture_output=True, timeout=10)
            self.assertEqual(no_update.returncode, 0, no_update.stderr.decode())

    def test_waiter_remains_visible_until_startup_is_confirmed(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-restart-") as directory:
            base = Path(directory)
            lock_path = base / "update.lock"
            waiter_path = base / "waiter.lock"
            status_path = base / "status.json"
            status_path.write_text(json.dumps({"state": "installed", "startup": "pending"}))
            env = dict(os.environ, ELECTRICSEEDING_TEST_UPDATE_LOCK=str(lock_path),
                       ELECTRICSEEDING_TEST_WAITER_LOCK=str(waiter_path),
                       ELECTRICSEEDING_TEST_STATUS=str(status_path))
            with lock_path.open("w") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                waiter = subprocess.Popen(command("update_waiter_test"), env=env,
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                try:
                    deadline = time.monotonic() + 10
                    while not waiter_path.exists() and time.monotonic() < deadline:
                        self.assertIsNone(waiter.poll())
                        time.sleep(0.05)
                    self.assertTrue(waiter_path.exists())
                    fcntl.flock(lock, fcntl.LOCK_UN)
                    time.sleep(1)
                    self.assertIsNone(waiter.poll(), "waiting window closed before APP startup")
                    status_path.write_text(json.dumps({"state": "installed", "startup": "ready"}))
                    _, err = waiter.communicate(timeout=10)
                    self.assertEqual(waiter.returncode, 0, err.decode())
                finally:
                    if waiter.poll() is None:
                        waiter.kill()
                        waiter.communicate(timeout=5)

    def test_waiter_stays_open_when_restart_fails(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-restart-failed-") as directory:
            base = Path(directory)
            lock_path = base / "update.lock"
            waiter_path = base / "waiter.lock"
            status_path = base / "status.json"
            status_path.write_text(json.dumps({"state": "installed", "startup": "failed"}))
            env = dict(os.environ, ELECTRICSEEDING_TEST_UPDATE_LOCK=str(lock_path),
                       ELECTRICSEEDING_TEST_WAITER_LOCK=str(waiter_path),
                       ELECTRICSEEDING_TEST_STATUS=str(status_path))
            with lock_path.open("w") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                waiter = subprocess.Popen(command("update_waiter_test"), env=env,
                                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                try:
                    deadline = time.monotonic() + 10
                    while not waiter_path.exists() and time.monotonic() < deadline:
                        self.assertIsNone(waiter.poll())
                        time.sleep(0.05)
                    self.assertTrue(waiter_path.exists())
                    fcntl.flock(lock, fcntl.LOCK_UN)
                    time.sleep(1)
                    self.assertIsNone(waiter.poll(), "failure window closed without offering recovery")
                finally:
                    if waiter.poll() is None:
                        waiter.kill()
                        waiter.communicate(timeout=5)

    def test_desktop_launcher_selects_waiter_while_locked(self):
        with tempfile.TemporaryDirectory(prefix="electricseeding-launch-") as directory:
            base = Path(directory)
            update_lock = base / "update.lock"
            waiter = base / "waiter"
            app = base / "app"
            waiter.write_text("#!/bin/sh\nprintf 'WAIT\\n'\n", encoding="utf-8")
            app.write_text("#!/bin/sh\nprintf 'APP:%s\\n' \"$1\"\n", encoding="utf-8")
            waiter.chmod(0o755)
            app.chmod(0o755)
            source = (PROJECT / "desktop/electricseeding-launch").read_text(encoding="utf-8")
            source = source.replace("/var/lib/electricseeding-ota/update.lock", str(update_lock))
            source = source.replace("/usr/lib/electricseeding/electricseeding-update-wait", str(waiter))
            source = source.replace("/usr/bin/electricseeding", str(app))
            launcher = base / "launch"
            launcher.write_text(source, encoding="utf-8")
            launcher.chmod(0o755)
            with update_lock.open("w") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                self.assertEqual(subprocess.check_output([str(launcher), "arg"], text=True).strip(), "WAIT")
                fcntl.flock(lock, fcntl.LOCK_UN)
                self.assertEqual(subprocess.check_output([str(launcher), "arg"], text=True).strip(), "APP:arg")


if __name__ == "__main__":
    unittest.main()
