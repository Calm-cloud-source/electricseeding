#!/usr/bin/python3
# 模块说明：从多个 NTP 时间源校准系统时间，并尝试同步硬件时钟。
"""Synchronize the tablet clock from agreeing NTP servers without extra packages."""

import argparse
import datetime
import itertools
import os
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import time


SERVERS = ("ntp.aliyun.com", "time.cloudflare.com", "cn.pool.ntp.org", "time.google.com")
NTP_EPOCH = 2208988800
NTP_ERA = 1 << 32
MIN_TIMESTAMP = 1704067200  # 2024-01-01 UTC
MAX_TIMESTAMP = 4102444800  # 2100-01-01 UTC
MAX_DISAGREEMENT = 5.0
SOCKET_TIMEOUT = 2.5
SUCCESS_INTERVAL = 6 * 60 * 60
SUCCESS_FILE = "/run/electricseeding-time-sync-last-success"


# 将 NTP 时间戳转换为 Unix 时间，处理 2036 年后的时间纪元。
def decode_ntp_timestamp(data):
    seconds, fraction = struct.unpack("!II", data)
    unix = seconds - NTP_EPOCH + fraction / float(NTP_ERA)
    if unix < MIN_TIMESTAMP:
        unix += NTP_ERA  # NTP era 1 begins in 2036.
    if not MIN_TIMESTAMP <= unix < MAX_TIMESTAMP:
        raise ValueError("NTP timestamp outside the accepted range")
    return unix


# 检查 NTP 应答来源、服务器状态及时间字段，返回服务器发送时间。
def parse_reply(data, origin):
    if len(data) < 48:
        raise ValueError("short NTP response")
    leap, version, mode = data[0] >> 6, (data[0] >> 3) & 7, data[0] & 7
    if leap == 3 or version not in (3, 4) or mode != 4 or not 1 <= data[1] <= 15:
        raise ValueError("NTP server is not synchronized")
    if data[24:32] != origin:
        raise ValueError("NTP response does not match the request")
    received = decode_ntp_timestamp(data[32:40])
    sent = decode_ntp_timestamp(data[40:48])
    if sent < received or sent - received > 5:
        raise ValueError("invalid NTP server processing time")
    return sent


# 通过 UDP 查询服务器，按往返耗时估计其相对于单调时钟的偏移。
def query_server(host):
    addresses = socket.getaddrinfo(host, 123, type=socket.SOCK_DGRAM)
    addresses.sort(key=lambda entry: entry[0] != socket.AF_INET)
    last_error = "no available address"
    # Limit the work if a hostname resolves to many inaccessible addresses.
    for family, socktype, protocol, _, address in addresses[:3]:
        try:
            with socket.socket(family, socktype, protocol) as connection:
                connection.settimeout(SOCKET_TIMEOUT)
                connection.connect(address)
                request = bytearray(48)
                request[0] = 0x23  # NTPv4 client
                request[40:48] = struct.pack("!I", (int(time.time()) + NTP_EPOCH) & 0xffffffff) + secrets.token_bytes(4)
                started = time.monotonic()
                connection.send(request)
                response = connection.recv(512)
                ended = time.monotonic()
                server_time = parse_reply(response, bytes(request[40:48]))
                return server_time + (ended - started) / 2.0 - ended
        except (OSError, ValueError) as exc:
            last_error = str(exc)
    raise OSError(last_error)


# 至少两个时间源的结果相差不超过 5 秒时才接受。
def find_agreed_offset(query=query_server):
    samples = []
    for server in SERVERS:
        try:
            offset = query(server)
        except (OSError, ValueError) as exc:
            print("NTP {}: {}".format(server, exc), file=sys.stderr, flush=True)
            continue
        samples.append((server, offset))
        for first, second in itertools.combinations(samples, 2):
            if abs(first[1] - second[1]) <= MAX_DISAGREEMENT:
                return (first[1] + second[1]) / 2.0, (first[0], second[0])
    raise RuntimeError("无法从两个时间服务器获得一致结果")


# 检查最近一次成功校时是否仍在间隔内。
def recently_synchronized(now):
    try:
        with open(SUCCESS_FILE, "r") as marker:
            elapsed = now - float(marker.read(64))
        return 0 <= elapsed < SUCCESS_INTERVAL
    except (OSError, ValueError):
        return False


# 记录本次成功校时的单调时钟时间。
def save_success(now):
    with open(SUCCESS_FILE, "w") as marker:
        marker.write("{:.6f}\n".format(now))


# 尝试把系统时间写入硬件时钟；失败时保留已设置的系统时间。
def update_hardware_clock():
    hwclock = shutil.which("hwclock")
    if not hwclock:
        print("未找到 hwclock，系统时间已更新；无法写入硬件时钟。", flush=True)
        return
    try:
        result = subprocess.run([hwclock, "--systohc"], stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE, universal_newlines=True, timeout=10)
        if result.returncode:
            print("系统时间已更新，硬件时钟写入失败：{}".format(result.stderr.strip()), flush=True)
        else:
            print("硬件时钟已同步。", flush=True)
    except (OSError, subprocess.TimeoutExpired) as exc:
        print("系统时间已更新，硬件时钟写入失败：{}".format(exc), flush=True)


# 解析检查模式，查询一致的时间源并按需更新系统及硬件时钟。
def main():
    parser = argparse.ArgumentParser(description="Synchronize the tablet system time")
    parser.add_argument("--check", action="store_true", help="query time only, without setting any clock")
    args = parser.parse_args()
    if not args.check and recently_synchronized(time.monotonic()):
        return 0
    try:
        offset, sources = find_agreed_offset()
        target = offset + time.monotonic()
        if not args.check:
            time.clock_settime(time.CLOCK_REALTIME, target)
        utc = datetime.datetime.fromtimestamp(target, datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")
        print("{}：{}（{}、{}）".format("查询时间" if args.check else "系统时间已同步",
                                    utc, sources[0], sources[1]), flush=True)
        if not args.check:
            update_hardware_clock()
            save_success(time.monotonic())
        return 0
    except (OSError, RuntimeError, ValueError) as exc:
        print("自动校时失败：{}，将在下次定时任务重试。".format(exc), file=sys.stderr, flush=True)
        return 1


if __name__ == "__main__":
    sys.exit(main())
