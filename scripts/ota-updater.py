#!/usr/bin/python3
# 模块说明：由特权服务处理签名包验签、离线安装和安装后启动。
"""Socket-activated, root-owned installer for signed electricseeding updates."""

import fcntl
import json
import os
import pwd
import re
import shutil
import socket
import stat
import struct
import subprocess
import sys
import tempfile
import time
import uuid

DATA_DIR = "/var/lib/electricseeding-ota"
PUBLIC_KEY = "/usr/share/electricseeding/ota-public-key.pem"
PACKAGE_NAME = "electricseeding"
APP_READY_SOCKET = "/var/lib/electricseeding/.electricseeding-instance.socket"
MAX_PACKAGE_SIZE = 256 * 1024 * 1024
MAX_SIGNATURE_SIZE = 16 * 1024
MAX_REQUEST_SIZE = 8192


# 可直接向界面或服务日志报告的升级错误。
class UpdateError(Exception):
    pass


# 运行升级工具并限制执行时间，将启动失败转换为升级错误。
def run_command(args, timeout=60, env=None):
    try:
        result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                timeout=timeout, env=env, check=False)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise UpdateError("执行升级工具失败：{}".format(exc))
    return result


# 只复制符合大小限制的普通文件，拒绝符号链接并检查复制期间的变化。
def copy_regular_file(source, destination, max_size):
    if not isinstance(source, str) or not os.path.isabs(source) or "\x00" in source:
        raise UpdateError("升级文件路径无效")
    flags = os.O_RDONLY | os.O_NONBLOCK | getattr(os, "O_NOFOLLOW", 0)
    try:
        fd = os.open(source, flags)
        with os.fdopen(fd, "rb") as src:
            info = os.fstat(src.fileno())
            if not stat.S_ISREG(info.st_mode) or info.st_size <= 0 or info.st_size > max_size:
                raise UpdateError("升级文件类型或大小不符合要求")
            with open(destination, "xb") as dst:
                copied = 0
                while True:
                    block = src.read(1024 * 1024)
                    if not block:
                        break
                    copied += len(block)
                    if copied > max_size:
                        raise UpdateError("升级文件超过大小限制")
                    dst.write(block)
                if copied != info.st_size:
                    raise UpdateError("读取升级文件时文件发生变化")
    except OSError as exc:
        raise UpdateError("无法读取升级文件：{}".format(exc.strerror or str(exc)))


# 执行工具并读取文本输出，失败时返回可识别的升级错误。
def output_of(args):
    result = run_command(args)
    if result.returncode:
        raise UpdateError("无法读取安装包信息")
    return result.stdout.decode("utf-8", "replace").strip()


# 先复制到受保护目录，再验证签名、包名、架构和 Debian 版本。
def prepare_update(package, signature, staging_root, public_key,
                   installed_version=None, system_arch=None):
    """Copy first, then verify and inspect the immutable root-owned copies."""
    stage = tempfile.mkdtemp(prefix="update-", dir=staging_root)
    try:
        staged_package = os.path.join(stage, "update.deb")
        staged_signature = os.path.join(stage, "update.deb.sig")
        copy_regular_file(package, staged_package, MAX_PACKAGE_SIZE)
        copy_regular_file(signature, staged_signature, MAX_SIGNATURE_SIZE)
        verified = run_command(["/usr/bin/openssl", "dgst", "-sha256", "-verify", public_key,
                                "-signature", staged_signature, staged_package], timeout=120)
        if verified.returncode:
            raise UpdateError("签名校验失败，请使用官方签名的完整安装包")

        package_name = output_of(["/usr/bin/dpkg-deb", "--field", staged_package, "Package"])
        version = output_of(["/usr/bin/dpkg-deb", "--field", staged_package, "Version"])
        arch = output_of(["/usr/bin/dpkg-deb", "--field", staged_package, "Architecture"])
        if package_name != PACKAGE_NAME or not version or len(version) > 128:
            raise UpdateError("安装包名称或版本无效")
        if system_arch is None:
            system_arch = output_of(["/usr/bin/dpkg", "--print-architecture"])
        if arch != system_arch:
            raise UpdateError("安装包架构不匹配：需要 {}，收到 {}".format(system_arch, arch))
        if installed_version is None:
            installed_version = output_of(["/usr/bin/dpkg-query", "-W",
                                           "-f=${Version}", PACKAGE_NAME])
        comparison = run_command(["/usr/bin/dpkg", "--compare-versions", version, "gt", installed_version])
        if comparison.returncode != 0:
            raise UpdateError("只允许安装比当前版本更新的安装包（当前：{}）".format(installed_version))
        return stage, staged_package, version
    except Exception:
        shutil.rmtree(stage, ignore_errors=True)
        raise


# 原子写入升级状态，供 APP 和等待窗口读取。
def set_status(data_dir, state, message, version="", startup=""):
    entry = {"state": state, "message": message, "version": version,
             "timestamp": int(time.time())}
    if startup:
        entry["startup"] = startup
    fd, temp_name = tempfile.mkstemp(prefix=".status-", dir=data_dir)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(entry, stream, ensure_ascii=False)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(temp_name, 0o644)
        os.replace(temp_name, os.path.join(data_dir, "status.json"))
    finally:
        if os.path.exists(temp_name):
            os.unlink(temp_name)


# 向发起升级请求的 APP 返回一行 JSON。
def reply(payload):
    # ASCII JSON also works when the systemd service runs with a C locale.
    sys.stdout.write(json.dumps(payload, ensure_ascii=True) + "\n")
    sys.stdout.flush()


# 向服务日志输出错误，兼容不支持中文的运行环境。
def log_error(message):
    try:
        sys.stderr.write(message + "\n")
    except UnicodeEncodeError:
        sys.stderr.write(message.encode("ascii", "backslashreplace").decode("ascii") + "\n")


# 使用已验签的本地包离线安装，避免安装时请求网络仓库。
def install_local_package(staged_package):
    """Install the verified local package without consulting network repositories."""
    stage = os.path.dirname(staged_package)
    sources_file = os.path.join(stage, "empty-sources.list")
    sources_dir = os.path.join(stage, "empty-sources.list.d")
    with open(sources_file, "x", encoding="ascii"):
        pass
    os.mkdir(sources_dir, 0o700)
    env = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "DEBIAN_FRONTEND": "noninteractive",
           "LC_ALL": "C"}
    # --no-download 也会阻止 apt 获取本地 .deb，导致安装路径错误。
    # 空软件源允许 apt 读取本地包，同时不联网查找或安装新依赖。
    return run_command(["/usr/bin/apt-get", "-o", "APT::Sandbox::User=root",
                        "-o", "Dir::Etc::sourcelist=" + sources_file,
                        "-o", "Dir::Etc::sourceparts=" + sources_dir,
                        "-y", "--no-remove", "--only-upgrade", "install", staged_package],
                       timeout=None, env=env)


# 保存安装过程的错误输出，供故障排查。
def record_install_failure(data_dir, result):
    """Keep both apt output streams for diagnosis; the log is root-readable only."""
    stderr = result.stderr[-131072:]
    stdout = result.stdout[-131072:]
    log_error("OTA install failed (exit {}):\nstderr:\n{}\nstdout:\n{}".format(
        result.returncode, stderr.decode("utf-8", "replace"), stdout.decode("utf-8", "replace")))
    fd, temp_name = tempfile.mkstemp(prefix=".install-log-", dir=data_dir)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write("APT exit code: {}\n\nstderr (tail):\n".format(result.returncode).encode("ascii"))
            stream.write(stderr)
            stream.write(b"\n\nstdout (tail):\n")
            stream.write(stdout)
            stream.write(b"\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temp_name, os.path.join(data_dir, "install.log"))
    finally:
        if os.path.exists(temp_name):
            os.unlink(temp_name)


# 从安装错误中提取适合在界面显示的原因。
def install_failure_message(result):
    detail = (result.stderr + b"\n" + result.stdout).decode("utf-8", "replace")
    lower = detail.lower()
    if "unmet dependencies" in lower or "unmet dependency" in lower:
        reason = "依赖未满足"
    elif "no space left on device" in lower or "not enough free space" in lower:
        reason = "存储空间不足"
    elif "unable to acquire the dpkg frontend lock" in lower or "could not get lock" in lower:
        reason = "软件包管理器正被其他进程使用"
    elif "dpkg was interrupted" in lower:
        reason = "软件包管理器上次操作未完成"
    else:
        lines = result.stderr.decode("utf-8", "replace").splitlines()
        error = next((line[3:].strip() for line in lines if line.startswith("E: ")), "")
        error = "".join(char for char in error if char.isprintable())[:120]
        reason = error or "APT 错误码 {}".format(result.returncode)
    return "安装失败：{}。详情请查看安装日志".format(reason)


# 读取本地套接字对端身份，只接受允许发起升级的用户。
def peer_process_id():
    connection = socket.fromfd(sys.stdin.fileno(), socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        credentials = connection.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED,
                                            struct.calcsize("3i"))
        pid, uid, _ = struct.unpack("3i", credentials)
        if uid != pwd.getpwnam("linaro").pw_uid:
            raise UpdateError("当前用户无权请求升级")
        return pid
    finally:
        connection.close()


# 等待发起请求的 APP 退出，超时则不继续安装。
def wait_for_exit(pid, timeout=60):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            return True
        time.sleep(0.1)
    return False


# 检查仍在运行的应用进程，包括安装后旧可执行文件已删除的情况。
def app_processes():
    result = []
    for item in os.listdir("/proc"):
        if not item.isdigit():
            continue
        try:
            executable = os.readlink("/proc/{}/exe".format(item))
        except OSError:
            continue
        if executable == "/usr/bin/electricseeding" or executable == "/usr/bin/electricseeding (deleted)":
            result.append(int(item))
    return result


# 等待所有 APP 实例退出，避免安装期间仍有旧进程运行。
def wait_for_no_app_processes(timeout=15):
    """Allow a concurrent launch to notice the update lock and exit."""
    deadline = time.monotonic() + timeout
    while app_processes():
        if time.monotonic() >= deadline:
            return False
        time.sleep(0.1)
    return True


# 检查 APP 原先是否由 systemd 服务启动。
def was_service_active():
    return run_command(["/bin/systemctl", "is-active", "--quiet", "electricseeding.service"]).returncode == 0


# 在桌面用户会话中启动等待窗口或新 APP，并校验传入的会话参数。
def start_desktop_process(request, purpose):
    display = request.get("display", "")
    if not isinstance(display, str) or not re.fullmatch(r":[0-9]{1,3}(?:\.[0-9]{1,2})?", display):
        display = ":0.0"
    user = pwd.getpwnam("linaro")
    args = ["/usr/bin/systemd-run", "--quiet", "--collect", "--uid=linaro",
            "--unit=electricseeding-ota-{}-{}".format(purpose, uuid.uuid4().hex[:12]),
            "--setenv=DISPLAY={}".format(display)]
    authority = request.get("xauthority", "")
    if not (isinstance(authority, str) and authority.startswith("/") and len(authority) <= 512 and "\x00" not in authority):
        fallback = os.path.join(user.pw_dir, ".Xauthority")
        authority = fallback if os.path.isfile(fallback) else ""
    if authority:
        args.append("--setenv=XAUTHORITY={}".format(authority))
    runtime = "/run/user/{}".format(user.pw_uid)
    if request.get("runtime_dir") == runtime or os.path.isdir(runtime):
        args.append("--setenv=XDG_RUNTIME_DIR={}".format(runtime))
    if request.get("session_bus") == "unix:path={}/bus".format(runtime) or os.path.exists(runtime + "/bus"):
        args.append("--setenv=DBUS_SESSION_BUS_ADDRESS=unix:path={}/bus".format(runtime))
    args.append("/usr/lib/electricseeding/electricseeding-launch")
    result = run_command(args, timeout=30)
    if result.returncode:
        log_error("OTA {} launch failed: {}".format(purpose, result.stderr.decode("utf-8", "replace")[-1000:]))
    return result.returncode == 0


# 优先恢复原有服务，失败时尝试从桌面会话启动。
def restart_application(service_active, request):
    if service_active:
        try:
            result = run_command(["/bin/systemctl", "start", "electricseeding.service"], timeout=30)
            if result.returncode == 0:
                return True
            log_error("OTA service restart failed, trying desktop launch: {}".format(
                result.stderr.decode("utf-8", "replace")[-1000:]))
        except UpdateError as exc:
            log_error("OTA service restart failed, trying desktop launch: {}".format(exc))
    return start_desktop_process(request, "relaunch")


# 安装锁持有期间启动独立等待窗口。
def show_update_waiter(request):
    # The launcher switches to the separate waiter while update.lock is held.
    # A transient unit survives stopping the APP's own systemd service.
    return start_desktop_process(request, "wait")


# 通过单实例套接字检查新 APP 的界面事件循环是否已就绪。
def app_is_ready():
    """A live UI event loop answers through the single-instance socket."""
    try:
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as connection:
            connection.settimeout(0.5)
            connection.connect(APP_READY_SOCKET)
            response = b""
            while len(response) < 6:
                part = connection.recv(6 - len(response))
                if not part:
                    break
                response += part
            return response == b"READY\n"
    except OSError:
        return False


# 在限定时间内等待 APP 就绪，同时检查进程是否意外退出。
def wait_for_app_ready(timeout=45, absent_grace=8):
    start = time.monotonic()
    while time.monotonic() - start < timeout:
        if app_is_ready():
            return True
        if time.monotonic() - start >= absent_grace and not app_processes():
            return False
        time.sleep(0.5)
    return False


# 必要时重试启动；已有正在启动的 APP 时不强行结束它。
def ensure_application_running(service_active, request):
    """Retry failed launches, but never kill an app that is still starting."""
    for attempt in range(3):
        if app_is_ready():
            return True
        if not app_processes():
            try:
                # If the service accepted the first request but exited before
                # the UI became ready, retry in the original desktop session.
                if not restart_application(service_active and attempt == 0, request):
                    log_error("OTA restart attempt {} was rejected".format(attempt + 1))
            except Exception as exc:
                log_error("OTA restart attempt {} failed: {}".format(attempt + 1, exc))
        if wait_for_app_ready():
            return True
        if app_processes():
            log_error("APP process exists but did not report its UI ready")
            return False
        if attempt < 2:
            time.sleep(2)
    log_error("APP did not start after three OTA restart attempts")
    return False


# 分别记录安装结果与自动启动结果，避免把重启失败误报为安装失败。
def record_restart_result(service_active, request, state, message, version):
    try:
        ready = ensure_application_running(service_active, request)
    except Exception as exc:
        log_error("OTA restart verification failed: {}".format(exc))
        ready = False
    if state == "installed":
        message = "安装完成，APP 已自动打开" if ready else "安装完成，但 APP 未能自动打开，请手动启动"
    elif not ready:
        message += "；APP 未能自动打开，请手动启动"
    try:
        set_status(DATA_DIR, state, message, version, "ready" if ready else "failed")
    except OSError as exc:
        log_error("Could not save OTA restart status: {}".format(exc))


# 确认服务工作目录属于 root，且不会被其他用户写入。
def ensure_secure_directory(path, mode):
    os.makedirs(path, mode=mode, exist_ok=True)
    info = os.lstat(path)
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != 0 or info.st_mode & 0o022:
        raise UpdateError("升级服务目录权限不安全")


# 持有升级锁，验证请求和安装包，等待旧进程退出，安装后记录状态并尝试重启。
def main():
    stage = None
    accepted = False
    service_active = False
    version = ""
    request = {}
    ensure_secure_directory(DATA_DIR, 0o755)
    staging_root = os.path.join(DATA_DIR, "staging")
    ensure_secure_directory(staging_root, 0o700)
    with open(os.path.join(DATA_DIR, "update.lock"), "a+") as lock:
        os.fchmod(lock.fileno(), 0o644)  # APP 只需读取此文件以检测安装锁。
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            reply({"ok": False, "message": "已有升级正在进行"})
            return 1
        try:
            peer_pid = peer_process_id()
            line = sys.stdin.buffer.readline(MAX_REQUEST_SIZE + 1)
            if len(line) > MAX_REQUEST_SIZE or not line.endswith(b"\n"):
                raise UpdateError("升级请求过大或不完整")
            request = json.loads(line.decode("utf-8"))
            if not isinstance(request, dict) or request.get("action") != "install":
                raise UpdateError("升级请求无效")
            stage, staged_package, version = prepare_update(
                request.get("package"), request.get("signature"), staging_root, PUBLIC_KEY)
            service_active = was_service_active()
            set_status(DATA_DIR, "installing", "正在安装，请勿关闭电源", version)
            try:
                if not show_update_waiter(request):
                    log_error("Could not show the OTA installation waiting window")
            except Exception as waiter_error:
                log_error("Could not show the OTA installation waiting window: {}".format(waiter_error))
            accepted = True
            reply({"ok": True, "state": "installing", "version": version})
            if not wait_for_exit(peer_pid):
                raise UpdateError("APP 未正常退出，已取消安装")
            if service_active:
                stopped = run_command(["/bin/systemctl", "stop", "electricseeding.service"], timeout=30)
                if stopped.returncode:
                    raise UpdateError("无法停止 APP 服务")
            if not wait_for_no_app_processes():
                raise UpdateError("仍有 APP 实例运行，请关闭其他实例后重试")

            # 下载已由 APP 完成，文件在仅 root 可读取的目录内；apt 只处理已验签的本地包。
            result = install_local_package(staged_package)
            if result.returncode:
                try:
                    record_install_failure(DATA_DIR, result)
                except OSError as exc:
                    log_error("Could not save OTA install log: {}".format(exc))
                raise UpdateError(install_failure_message(result))
            installed = output_of(["/usr/bin/dpkg-query", "-W",
                                   "-f=${db:Status-Status}:${Version}", PACKAGE_NAME])
            if installed != "installed:" + version:
                raise UpdateError("安装后版本或软件包状态不正确")
            set_status(DATA_DIR, "installed", "安装完成，正在打开 APP", version, "pending")
            # 让新进程通过启动锁；安装已经结束，重启失败不应误报安装失败。
            fcntl.flock(lock, fcntl.LOCK_UN)
            record_restart_result(service_active, request, "installed", "", version)
            return 0
        except Exception as exc:
            message = str(exc) if isinstance(exc, UpdateError) else "升级服务出错，请查看系统日志"
            log_error("OTA error: {}".format(exc))
            if accepted:
                set_status(DATA_DIR, "failed", message, version, "pending")
                fcntl.flock(lock, fcntl.LOCK_UN)
                record_restart_result(service_active, request, "failed", message, version)
            else:
                try:
                    reply({"ok": False, "message": message})
                except (BrokenPipeError, OSError):
                    pass
            return 1
        finally:
            if stage:
                shutil.rmtree(stage, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
