# 说明：检查升级包签名、权限、安装及自动启动流程。
import importlib.util
import fcntl
import io
import json
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import textwrap
import threading
import types
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("ota_updater", ROOT / "scripts/ota-updater.py")
updater = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(updater)


class OtaUpdateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.test_dir = tempfile.TemporaryDirectory(prefix="electricseeding-ota-test-")
        cls.root = pathlib.Path(cls.test_dir.name)
        cls.private = cls.root / "private.pem"
        cls.public = cls.root / "public.pem"
        subprocess.run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt",
                        "rsa_keygen_bits:2048", "-out", str(cls.private)],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["openssl", "pkey", "-in", str(cls.private), "-pubout", "-out", str(cls.public)],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    @classmethod
    def tearDownClass(cls):
        cls.test_dir.cleanup()

    def setUp(self):
        self.workspace = tempfile.TemporaryDirectory(dir=self.root)
        self.path = pathlib.Path(self.workspace.name)
        self.staging = self.path / "staging"
        self.staging.mkdir()

    def tearDown(self):
        self.workspace.cleanup()

    def package(self, name="electricseeding", version="1.0.4-11", architecture="arm64"):
        directory = self.path / "package"
        (directory / "DEBIAN").mkdir(parents=True, exist_ok=True)
        (directory / "DEBIAN/control").write_text(
            "Package: {}\nVersion: {}\nArchitecture: {}\nMaintainer: test\nDescription: test\n".format(
                name, version, architecture), encoding="utf-8")
        package = self.path / "update.deb"
        subprocess.run(["dpkg-deb", "--build", str(directory), str(package)],
                       check=True, stdout=subprocess.DEVNULL)
        signature = self.path / "update.deb.sig"
        subprocess.run(["openssl", "dgst", "-sha256", "-sign", str(self.private),
                        "-out", str(signature), str(package)], check=True)
        return package, signature

    def prepare(self, package, signature):
        return updater.prepare_update(str(package), str(signature), str(self.staging), str(self.public),
                                      installed_version="1.0.4-10", system_arch="arm64")

    def test_signed_package_is_copied_before_verification(self):
        package, signature = self.package()
        stage, copy, version = self.prepare(package, signature)
        self.assertEqual(version, "1.0.4-11")
        package.write_bytes(b"changed after verification")
        self.assertNotEqual(pathlib.Path(copy).read_bytes(), package.read_bytes())
        self.assertTrue(pathlib.Path(stage).is_dir())

    def test_modified_package_and_missing_signature_are_rejected(self):
        package, signature = self.package()
        with package.open("ab") as stream:
            stream.write(b"tamper")
        with self.assertRaisesRegex(updater.UpdateError, "签名校验失败"):
            self.prepare(package, signature)
        with self.assertRaises(updater.UpdateError):
            self.prepare(package, self.path / "missing.sig")

    def test_wrong_package_architecture_and_old_version_are_rejected(self):
        for fields in ({"name": "different-package"}, {"architecture": "amd64"},
                       {"version": "1.0.4-10"}, {"version": "1.0.4-9"}):
            with self.subTest(fields=fields):
                package, signature = self.package(**fields)
                with self.assertRaises(updater.UpdateError):
                    self.prepare(package, signature)

    def test_links_and_oversize_files_are_rejected(self):
        package, signature = self.package()
        link = self.path / "linked.deb"
        link.symlink_to(package)
        with self.assertRaises(updater.UpdateError):
            self.prepare(link, signature)
        with package.open("wb") as stream:
            stream.truncate(updater.MAX_PACKAGE_SIZE + 1)
        with self.assertRaisesRegex(updater.UpdateError, "大小"):
            self.prepare(package, signature)

    def test_socket_peer_identity_uses_real_peer_credentials(self):
        server_path = str(self.path / "peer.sock")
        server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        server.bind(server_path)
        server.listen(1)
        client_code = ("import socket,sys,time; s=socket.socket(socket.AF_UNIX); "
                       "s.connect(sys.argv[1]); time.sleep(10)")
        client = subprocess.Popen([sys.executable, "-c", client_code, server_path])
        try:
            connection, _ = server.accept()
            with connection, os.fdopen(os.dup(connection.fileno()), "r") as input_socket:
                with mock.patch("sys.stdin", input_socket), \
                     mock.patch.object(updater.pwd, "getpwnam",
                                       return_value=types.SimpleNamespace(pw_uid=os.getuid())):
                    self.assertEqual(updater.peer_process_id(), client.pid)
                with mock.patch("sys.stdin", input_socket), \
                     mock.patch.object(updater.pwd, "getpwnam",
                                       return_value=types.SimpleNamespace(pw_uid=os.getuid() + 1)):
                    with self.assertRaisesRegex(updater.UpdateError, "无权"):
                        updater.peer_process_id()
        finally:
            client.terminate()
            client.wait(timeout=5)
            server.close()

    def run_worker(self, package, signature, exit_ok=True, other_processes=None, install_ok=True,
                   install_stdout=b"", restart_ok=True):
        data_dir = self.path / "data"
        request = json.dumps({"action": "install", "package": str(package),
                              "signature": str(signature)}) + "\n"
        stdin = io.TextIOWrapper(io.BytesIO(request.encode("utf-8")), encoding="utf-8")
        stdout = io.StringIO()
        real_run = updater.run_command
        real_output = updater.output_of
        calls = []

        def fake_run(args, timeout=60, env=None):
            if args[0] == "/usr/bin/apt-get":
                calls.append(args)
                return subprocess.CompletedProcess(args, 0 if install_ok else 1,
                                                   stdout=install_stdout, stderr=b"simulated failure")
            return real_run(args, timeout=timeout, env=env)

        def fake_output(args):
            if args[0] == "/usr/bin/dpkg-query":
                return "installed:1.0.4-11" if "Status-Status" in args[2] else "1.0.4-10"
            if args == ["/usr/bin/dpkg", "--print-architecture"]:
                return "arm64"
            return real_output(args)

        def directory(path, mode):
            os.makedirs(path, mode=mode, exist_ok=True)

        def restart_after_unlock(*args):
            with open(data_dir / "update.lock", "r") as launch_lock:
                fcntl.flock(launch_lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                fcntl.flock(launch_lock, fcntl.LOCK_UN)
            return restart_ok

        with mock.patch.object(updater, "DATA_DIR", str(data_dir)), \
             mock.patch.object(updater, "PUBLIC_KEY", str(self.public)), \
             mock.patch.object(updater, "ensure_secure_directory", side_effect=directory), \
             mock.patch.object(updater, "peer_process_id", return_value=100), \
             mock.patch.object(updater, "was_service_active", return_value=False), \
             mock.patch.object(updater, "wait_for_exit", return_value=exit_ok), \
             mock.patch.object(updater, "app_processes", return_value=other_processes or []), \
             mock.patch.object(updater, "app_is_ready", return_value=False), \
             mock.patch.object(updater, "wait_for_app_ready", return_value=restart_ok), \
             mock.patch.object(updater, "show_update_waiter", return_value=True), \
             mock.patch.object(updater, "restart_application", side_effect=restart_after_unlock), \
             mock.patch.object(updater.time, "sleep"), \
             mock.patch.object(updater, "run_command", side_effect=fake_run), \
             mock.patch.object(updater, "output_of", side_effect=fake_output), \
             mock.patch("sys.stdin", stdin), mock.patch("sys.stdout", stdout):
            result = updater.main()
        status_path = data_dir / "status.json"
        status = json.loads(status_path.read_text()) if status_path.exists() else None
        response = json.loads(stdout.getvalue())
        return result, response, status, calls

    def test_worker_installs_only_after_verification_and_exit(self):
        package, signature = self.package()
        result, response, status, calls = self.run_worker(package, signature)
        self.assertEqual(result, 0)
        self.assertTrue(response["ok"])
        self.assertEqual(status["state"], "installed")
        self.assertEqual(status["version"], "1.0.4-11")
        self.assertEqual(status["startup"], "ready")
        self.assertEqual(len(calls), 1)
        self.assertIn("--no-remove", calls[0])
        self.assertIn("--only-upgrade", calls[0])
        self.assertIn("APT::Sandbox::User=root", calls[0])
        self.assertNotIn("--no-download", calls[0])
        self.assertTrue(any(arg.startswith("Dir::Etc::sourcelist=") for arg in calls[0]))
        self.assertTrue(any(arg.startswith("Dir::Etc::sourceparts=") for arg in calls[0]))

    def test_worker_never_installs_invalid_package_or_running_app(self):
        package, signature = self.package()
        signature.write_bytes(b"bad signature")
        result, response, status, calls = self.run_worker(package, signature)
        self.assertEqual(result, 1)
        self.assertFalse(response["ok"])
        self.assertFalse(calls)
        package, signature = self.package()
        result, response, status, calls = self.run_worker(package, signature, exit_ok=False)
        self.assertEqual(result, 1)
        self.assertTrue(response["ok"])
        self.assertEqual(status["state"], "failed")
        self.assertFalse(calls)
        result, response, status, calls = self.run_worker(package, signature, other_processes=[123])
        self.assertEqual(result, 1)
        self.assertEqual(status["state"], "failed")
        self.assertFalse(calls)

    def test_worker_reports_install_failure(self):
        package, signature = self.package()
        result, response, status, calls = self.run_worker(
            package, signature, install_ok=False, install_stdout=b"x" * 5000)
        self.assertEqual(result, 1)
        self.assertEqual(status["state"], "failed")
        self.assertEqual(len(calls), 1)
        self.assertIn("APT 错误码 1", status["message"])
        log = self.path / "data/install.log"
        self.assertIn(b"simulated failure", log.read_bytes())
        self.assertIn(b"x" * 5000, log.read_bytes())
        self.assertEqual(log.stat().st_mode & 0o777, 0o600)

    def test_transient_launch_is_allowed_to_exit_before_install(self):
        with mock.patch.object(updater, "app_processes", side_effect=[[123], [123], []]), \
             mock.patch.object(updater.time, "sleep"):
            self.assertTrue(updater.wait_for_no_app_processes())
        with mock.patch.object(updater, "app_processes", return_value=[123]), \
             mock.patch.object(updater.time, "monotonic", side_effect=[0, 16]):
            self.assertFalse(updater.wait_for_no_app_processes())

    def test_waiter_uses_independent_transient_desktop_unit(self):
        uid = 1000
        request = {"display": ":0.0", "runtime_dir": "/run/user/{}".format(uid)}
        with mock.patch.object(updater.pwd, "getpwnam", return_value=types.SimpleNamespace(pw_uid=uid, pw_dir=str(self.path))), \
             mock.patch.object(updater, "run_command", return_value=subprocess.CompletedProcess([], 0)) as run:
            self.assertTrue(updater.show_update_waiter(request))
        args = run.call_args[0][0]
        self.assertEqual(args[0], "/usr/bin/systemd-run")
        self.assertTrue(any(arg.startswith("--unit=electricseeding-ota-wait-") for arg in args))
        self.assertEqual(args[-1], "/usr/lib/electricseeding/electricseeding-launch")

    def test_restart_retries_when_launch_does_not_make_app_ready(self):
        with mock.patch.object(updater, "app_is_ready", return_value=False), \
             mock.patch.object(updater, "app_processes", return_value=[]), \
             mock.patch.object(updater, "restart_application", return_value=True) as restart, \
             mock.patch.object(updater, "wait_for_app_ready", side_effect=[False, True]), \
             mock.patch.object(updater.time, "sleep"):
            self.assertTrue(updater.ensure_application_running(True, {}))
            self.assertEqual(restart.call_args_list, [mock.call(True, {}), mock.call(False, {})])

    def test_slow_running_app_is_not_started_again(self):
        with mock.patch.object(updater, "app_is_ready", return_value=False), \
             mock.patch.object(updater, "app_processes", return_value=[123]), \
             mock.patch.object(updater, "restart_application") as restart, \
             mock.patch.object(updater, "wait_for_app_ready", return_value=True):
            self.assertTrue(updater.ensure_application_running(False, {}))
            restart.assert_not_called()
        with mock.patch.object(updater, "app_is_ready", return_value=False), \
             mock.patch.object(updater, "app_processes", return_value=[123]), \
             mock.patch.object(updater, "restart_application") as restart, \
             mock.patch.object(updater, "wait_for_app_ready", return_value=False):
            self.assertFalse(updater.ensure_application_running(False, {}))
            restart.assert_not_called()

    def test_service_failure_falls_back_to_desktop_launch(self):
        failure = subprocess.CompletedProcess([], 1, stdout=b"", stderr=b"service failed")
        with mock.patch.object(updater, "run_command", return_value=failure), \
             mock.patch.object(updater, "start_desktop_process", return_value=True) as desktop:
            self.assertTrue(updater.restart_application(True, {"display": ":0"}))
            desktop.assert_called_once_with({"display": ":0"}, "relaunch")

    def test_successful_install_is_not_reported_as_failed_if_restart_fails(self):
        package, signature = self.package()
        result, response, status, calls = self.run_worker(package, signature, restart_ok=False)
        self.assertEqual(result, 0)
        self.assertTrue(response["ok"])
        self.assertEqual(len(calls), 1)
        self.assertEqual(status["state"], "installed")
        self.assertEqual(status["startup"], "failed")
        self.assertIn("手动启动", status["message"])

    def test_app_ready_probe_reads_the_complete_response(self):
        path = str(self.path / "ready.sock")
        server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        server.bind(path)
        server.listen(1)
        def respond():
            connection, _ = server.accept()
            with connection:
                connection.sendall(b"REA")
                connection.sendall(b"DY\n")
        thread = threading.Thread(target=respond)
        thread.start()
        try:
            with mock.patch.object(updater, "APP_READY_SOCKET", path):
                self.assertTrue(updater.app_is_ready())
            thread.join(timeout=5)
            self.assertFalse(thread.is_alive())
        finally:
            server.close()

    def test_install_failure_explains_common_causes(self):
        result = subprocess.CompletedProcess([], 100, stdout=b"The following packages have unmet dependencies:",
                                             stderr=b"E: Unable to correct problems")
        self.assertIn("依赖未满足", updater.install_failure_message(result))
        result = subprocess.CompletedProcess([], 100, stdout=b"", stderr=b"No space left on device")
        self.assertIn("存储空间不足", updater.install_failure_message(result))

    @unittest.skipUnless(shutil.which("bwrap") and shutil.which("apt-get"),
                         "requires bubblewrap and apt-get")
    def test_actual_apt_install_is_offline_and_handles_missing_dependencies(self):
        # /var and /tmp are private tmpfs mounts, the remaining host filesystem is read-only.
        bubblewrap = [shutil.which("bwrap"), "--die-with-parent", "--unshare-all",
                      "--uid", "0", "--gid", "0", "--ro-bind", "/", "/",
                      "--tmpfs", "/tmp", "--tmpfs", "/var", "--tmpfs", "/run",
                      "--dev", "/dev", "--proc", "/proc"]
        probe = subprocess.run(bubblewrap + ["/bin/true"], stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE)
        if probe.returncode:
            self.skipTest("bubblewrap user namespaces unavailable")
        architecture = subprocess.check_output(["dpkg", "--print-architecture"], text=True).strip()
        for version in (1, 2, 3):
            package_dir = self.path / "apt-package-{}".format(version)
            (package_dir / "DEBIAN").mkdir(parents=True)
            (package_dir / "var/lib/ota-check").mkdir(parents=True)
            depends = "Depends: electricseeding-impossible-dependency (>= 1)\n" if version == 3 else ""
            (package_dir / "DEBIAN/control").write_text(
                "Package: electricseeding-ota-check\nVersion: {}\nArchitecture: {}\n"
                "Maintainer: test <test@example.invalid>\n{}Description: isolated update test\n".format(
                    version, architecture, depends), encoding="utf-8")
            (package_dir / "var/lib/ota-check/version").write_text(str(version), encoding="ascii")
            stage = self.path / "apt-stage-{}".format(version)
            stage.mkdir()
            subprocess.run(["dpkg-deb", "--root-owner-group", "--build", str(package_dir),
                            str(stage / "update.deb")], check=True, stdout=subprocess.DEVNULL)

        runner = self.path / "apt-runner.py"
        runner.write_text(textwrap.dedent('''\
            import os
            import runpy
            import subprocess
            from pathlib import Path

            updater = runpy.run_path({!r})
            for directory in ("/var/lib/dpkg/updates", "/var/lib/dpkg/info",
                              "/var/lib/dpkg/triggers", "/var/lib/apt/lists/partial",
                              "/var/cache/apt/archives/partial", "/var/log/apt"):
                os.makedirs(directory, exist_ok=True)
            Path("/var/lib/dpkg/status").touch()
            subprocess.run(["dpkg", "--install", "/tmp/work/apt-stage-1/update.deb"],
                           check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            result = updater["install_local_package"]("/tmp/work/apt-stage-2/update.deb")
            assert result.returncode == 0, (result.stdout, result.stderr)
            result = updater["install_local_package"]("/tmp/work/apt-stage-3/update.deb")
            assert result.returncode != 0 and b"unmet dependencies" in result.stdout.lower(), (result.stdout, result.stderr)
            installed = subprocess.check_output(["dpkg-query", "-W", "-f=${{db:Status-Status}}:${{Version}}",
                                                  "electricseeding-ota-check"])
            assert installed == b"installed:2", installed
            assert Path("/var/lib/ota-check/version").read_text() == "2"
            '''.format(str(ROOT / "scripts/ota-updater.py"))), encoding="utf-8")
        result = subprocess.run(bubblewrap + ["--bind", str(self.path), "/tmp/work",
                                              sys.executable, "/tmp/work/apt-runner.py"],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual(result.returncode, 0, result.stderr.decode("utf-8", "replace"))

    def test_signing_tool_rejects_a_key_that_does_not_match_project(self):
        package, _ = self.package()
        env = dict(os.environ, ELECTRICSEEDING_SIGNING_KEY=str(self.private))
        result = subprocess.run(["sh", str(ROOT / "scripts/sign-update.sh"), str(package)],
                                env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
