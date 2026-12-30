#!/usr/bin/python3
# 模块说明：更新域名解析异常时，谨慎检查并临时修复活动连接的 DNS。
"""Recover DHCP DNS temporarily when the update hosts cannot be resolved."""

import argparse
import ipaddress
import os
import re
import secrets
import socket
import struct
import subprocess
import sys


FALLBACK_DNS = "223.6.6.6"
UPDATE_HOSTS = ("api.github.com", "github.com", "release-assets.githubusercontent.com")
COMMAND_TIMEOUT = 5
LOOKUP_TIMEOUT = 4
DNS_TIMEOUT = 1.5


# 执行网络检查命令，限制等待时间并统一输出语言。
def command(args, timeout=COMMAND_TIMEOUT):
    env = os.environ.copy()
    env["LC_ALL"] = "C"
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            universal_newlines=True, timeout=timeout, env=env)
    if result.returncode:
        raise RuntimeError("{}: {}".format(args[0], result.stderr.strip() or result.returncode))
    return result.stdout


# 调用 NetworkManager 命令读取或临时调整当前连接。
def nmcli(*args):
    return command(["nmcli", "--escape", "no"] + list(args))


# 只接受符合条件的单一活动连接，并记录原始 DNS 状态供后续复核。
def network_snapshot():
    """Only touch a single physical DHCP connection with no saved DNS overrides."""
    route = command(["ip", "-4", "route", "get", FALLBACK_DNS])
    match = re.search(r"\bdev\s+(\S+)", route)
    if not match:
        raise RuntimeError("未找到备用 DNS 的 IPv4 路由")
    device = match.group(1)
    details = nmcli("-g", "GENERAL.STATE,GENERAL.TYPE,GENERAL.CON-PATH", "device", "show", device).splitlines()
    if len(details) != 3 or not details[0].startswith("100 ") or details[1] not in ("wifi", "ethernet"):
        raise RuntimeError("当前默认网络不是已连接的 Wi-Fi 或有线网络")
    active_path = details[2]
    if not active_path.startswith("/org/freedesktop/NetworkManager/ActiveConnection/"):
        raise RuntimeError("无法确认当前连接")

    active = nmcli("-t", "-f", "TYPE,DEVICE", "connection", "show", "--active").splitlines()
    for line in active:
        connection_type, separator, active_device = line.rpartition(":")
        if not separator or (active_device != device and connection_type != "loopback"):
            raise RuntimeError("检测到其他活动连接，保留原 DNS")

    fields = ("connection.uuid,connection.type,ipv4.method,ipv4.ignore-auto-dns,"
              "ipv4.dns,ipv4.dns-search,ipv6.method,ipv6.ignore-auto-dns,"
              "ipv6.dns,ipv6.dns-search")
    profile = nmcli("-g", fields, "connection", "show", active_path).splitlines()
    if len(profile) != 10:
        raise RuntimeError("无法读取当前连接的 DNS 配置")
    uuid, kind, method4, ignore4, dns4, search4, method6, ignore6, dns6, search6 = profile
    if (kind not in ("802-11-wireless", "802-3-ethernet") or method4 != "auto"
            or ignore4 != "no" or dns4 or search4 or ignore6 != "no" or dns6 or search6
            or method6 not in ("auto", "disabled", "ignore", "link-local")):
        raise RuntimeError("当前连接有自定义网络或 DNS 配置，保留原设置")

    servers = []
    for field in ("IP4.DNS", "IP6.DNS"):
        raw = nmcli("-g", field, "device", "show", device)
        for item in re.split(r"[\n,]", raw):
            item = item.strip()
            if not item:
                continue
            try:
                ipaddress.ip_address(item.split("%")[0])
            except ValueError:
                raise RuntimeError("无法识别当前 DNS 地址")
            servers.append(item)
    return device, active_path, uuid, tuple(servers)


# 通过系统解析器检查更新域名是否能解析为 IPv4 地址。
def resolves(host):
    try:
        return bool(command(["getent", "ahostsv4", host], LOOKUP_TIMEOUT).strip())
    except (OSError, RuntimeError, subprocess.TimeoutExpired):
        return False


# 跳过 DNS 应答中的域名或压缩指针，并检查长度边界。
def skip_dns_name(data, position):
    while True:
        if position >= len(data):
            raise ValueError("short DNS name")
        length = data[position]
        position += 1
        if length == 0:
            return position
        if length & 0xc0 == 0xc0:
            if position >= len(data):
                raise ValueError("short DNS pointer")
            return position + 1
        if length & 0xc0 or length > 63 or position + length > len(data):
            raise ValueError("invalid DNS name")
        position += length


# 核对应答标识和问题，区分有效公网地址、明确拒绝和其他错误。
def parse_dns_reply(data, identifier, question):
    if len(data) < 12:
        raise ValueError("short DNS reply")
    reply_id, flags, questions, answers, _, _ = struct.unpack("!HHHHHH", data[:12])
    if (reply_id != identifier or not flags & 0x8000 or flags & 0x0200
            or questions != 1 or data[12:12 + len(question)] != question):
        raise ValueError("unexpected DNS reply")
    code = flags & 15
    if code in (3, 5):
        return "denied"
    if code or answers > 64:
        return "error"
    position = 12 + len(question)
    for _ in range(answers):
        position = skip_dns_name(data, position)
        if position + 10 > len(data):
            raise ValueError("short DNS answer")
        kind, dns_class, _, length = struct.unpack("!HHIH", data[position:position + 10])
        position += 10
        if position + length > len(data):
            raise ValueError("short DNS record")
        if kind == 1 and dns_class == 1 and length == 4:
            if ipaddress.ip_address(data[position:position + 4]).is_global:
                return "ok"
        position += length
    return "error"


# 向指定 DNS 服务器发送 UDP 查询，必要时指定 IPv6 链路范围。
def query_dns(server, host, device):
    identifier = secrets.randbelow(65536)
    question = b"".join(bytes([len(label)]) + label.encode("ascii")
                        for label in host.split(".")) + b"\0\0\1\0\1"
    request = struct.pack("!HHHHHH", identifier, 0x0100, 1, 0, 0, 0) + question
    try:
        address = ipaddress.ip_address(server.split("%")[0])
        family = socket.AF_INET6 if address.version == 6 else socket.AF_INET
        if family == socket.AF_INET6:
            scope = socket.if_nametoindex(device) if address.is_link_local else 0
            target = (str(address), 53, 0, scope)
        else:
            target = (str(address), 53)
        with socket.socket(family, socket.SOCK_DGRAM) as client:
            client.settimeout(DNS_TIMEOUT)
            client.connect(target)
            client.send(request)
            return parse_dns_reply(client.recv(4096), identifier, question)
    except (OSError, ValueError, struct.error):
        return "error"


# 复测域名并检查原 DNS、备用 DNS 和网络快照，符合条件才临时调整设备 DNS。
def check(dry_run=False):
    try:
        snapshot = network_snapshot()
        device, _, _, servers = snapshot
        failed = [host for host in UPDATE_HOSTS if not resolves(host)]
        if not failed:
            print("更新域名解析正常，保留原 DNS。")
            return 0
        failed = [host for host in failed if not resolves(host)]
        if not failed:
            print("更新域名重新解析成功，保留原 DNS。")
            return 0
        if FALLBACK_DNS in servers:
            print("更新域名仍无法解析，当前 DNS 已包含备用地址；请检查网络。")
            return 1
        for host in failed:
            for server in servers[:4]:
                if query_dns(server, host, device) == "denied":
                    print("当前 DNS 明确拒绝解析 {}，保留原设置。".format(host))
                    return 1
            if query_dns(FALLBACK_DNS, host, device) != "ok":
                print("备用 DNS 不可用或无法解析 {}，保留原设置。".format(host))
                return 1
        # A hotspot may have changed while DNS lookups were in progress.
        if network_snapshot() != snapshot:
            print("网络已变化，本次不修改 DNS。")
            return 1
        if dry_run:
            print("检测到 DNS 故障，备用 DNS 可用；检查模式未更改设置。")
            return 0
        nmcli("device", "modify", device, "ipv4.ignore-auto-dns", "yes",
              "ipv4.dns", FALLBACK_DNS, "ipv6.ignore-auto-dns", "yes")
        if all(resolves(host) for host in failed):
            print("已为 {} 临时启用备用 DNS {}；重新连接后恢复原配置。".format(device, FALLBACK_DNS))
            return 0
        print("备用 DNS 已启用，但解析验证未通过；请检查网络。")
        return 1
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as exc:
        print("DNS 检查未更改设置：{}".format(exc), file=sys.stderr)
        return 1


# 解析检查模式参数并执行 DNS 检查。
def main():
    parser = argparse.ArgumentParser(description="检查升级所需的 DNS 解析。")
    parser.add_argument("--check", action="store_true", help="只检查，不修改网络设置")
    args = parser.parse_args()
    return check(dry_run=args.check)


if __name__ == "__main__":
    sys.exit(main())
