"""用两份对应 STM32 Flash 地址的镜像生成 HomeGuard OTA 文件。"""
import argparse
import hashlib
import hmac
import os
from pathlib import Path
import struct
import zlib

from build_stm32 import APP_BASE, image_bytes

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", type=int)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if not 0 < args.version <= 0xFFFFFFFF:
        parser.error("version 必须为 1 到 4294967295")
    try:
        key = bytes.fromhex(os.environ.get("HOMEGUARD_OTA_KEY", ""))
    except ValueError:
        parser.error("HOMEGUARD_OTA_KEY 必须是十六进制字符串")
    if len(key) != 32:
        parser.error("HOMEGUARD_OTA_KEY 必须包含 32 字节密钥")
    a = image_bytes("HomeGuard_OtaA", APP_BASE[0])
    b = image_bytes("HomeGuard_OtaB", APP_BASE[1])
    header = struct.pack("<6I", 0x35464748, args.version, len(a), len(b), zlib.crc32(a), zlib.crc32(b))
    header += hashlib.sha256(a).digest() + hashlib.sha256(b).digest()
    tag = hmac.digest(key, header, "sha256")
    args.output.write_bytes(header + tag + a + b)
