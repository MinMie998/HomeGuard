from pathlib import Path
import hashlib
import hmac
import os
import struct
import subprocess
import sys
import tempfile
import zlib

ota = Path(__file__).resolve().parents[1]
key = os.urandom(32)
with tempfile.TemporaryDirectory() as directory:
    package = Path(directory) / "regression.hg4"
    subprocess.run([sys.executable, "-B", str(ota / "package.py"), "2", str(package)],
                   check=True, env={**os.environ, "HOMEGUARD_OTA_KEY": key.hex()})
    payload = package.read_bytes()

magic, version, a, b, crc_a, crc_b = struct.unpack_from("<6I", payload)
assert (magic, version, len(payload)) == (0x35464748, 2, 120 + a + b)
header, tag = payload[:88], payload[88:120]
assert hmac.compare_digest(tag, hmac.digest(key, header, "sha256"))
changed = bytes([header[4] ^ 1])
assert not hmac.compare_digest(tag, hmac.digest(key, header[:4] + changed + header[5:], "sha256"))
for index, image, crc, base in (
    (0, payload[120:120+a], crc_a, 0x08020000),
    (1, payload[120+a:], crc_b, 0x08120000),
):
    start = 24 + index * 32
    digest = header[start:start+32]
    assert zlib.crc32(image) == crc
    assert hashlib.sha256(image).digest() == digest
    bad_image = bytes([image[0] ^ 1]) + image[1:]
    assert hashlib.sha256(bad_image).digest() != digest
    stack, reset = struct.unpack_from("<II", image)
    assert 0x20000000 < stack <= 0x20030000 and base <= reset - 1 < base + len(image)

flash = {}
high = 0
for line in (ota / "build/HomeGuard_OTA_Factory.hex").read_text(encoding="ascii").splitlines():
    record = bytes.fromhex(line[1:])
    assert sum(record) & 255 == 0
    if record[3] == 4:
        high = int.from_bytes(record[4:-1], "big") << 16
    elif record[3] == 0:
        address = high + int.from_bytes(record[1:3], "big")
        flash.update({address + i: byte for i, byte in enumerate(record[4:-1])})
meta = bytes(flash[0x08010000 + i] for i in range(24))
assert struct.unpack("<6I", meta) == (0x494F4748, a, crc_a, 1, 0, 0)
assert bytes(flash[0x08110000 + i] for i in range(4)) == bytes(4)
assert bytes(flash[0x08020000 + i] for i in range(a)) == payload[120:120+a]
print("PASS: manifest HMAC, per-image SHA-256/CRC, linked A/B addresses, factory HEX layout")
