#!/bin/sh
# 脚本说明：使用指定的私钥为 APP 安装包签名，并用工程公钥检查签名是否匹配。
set -eu

if [ "$#" -ne 1 ] || [ ! -f "$1" ]; then
    echo "用法：$0 安装包.deb" >&2
    exit 1
fi

key_file="${ELECTRICSEEDING_SIGNING_KEY:-$HOME/.local/share/electricseeding-ota/private.pem}"
if [ ! -r "$key_file" ]; then
    echo "找不到签名私钥：$key_file" >&2
    exit 1
fi

openssl dgst -sha256 -sign "$key_file" -out "$1.sig" "$1"
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if ! openssl dgst -sha256 -verify "$project_dir/packaging/ota-public-key.pem" \
    -signature "$1.sig" "$1" >/dev/null; then
    echo "签名与工程公钥不匹配，升级包不能用于现有设备" >&2
    exit 1
fi
echo "已生成签名文件：$1.sig"
