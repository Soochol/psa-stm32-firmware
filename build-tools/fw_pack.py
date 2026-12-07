#!/usr/bin/env python3
"""STM32 update images. Layout and header: Shared/fw_image.h.

  fw_pack.py pack  APP.bin OUT.BIN [--version 1.0.1]
      Header + application: the STMFW.BIN the ESP32 forwards and the
      bootloader programs. Every application build also writes one next to
      firmware.bin (build-tools/platformio_fw_pack.py).

  fw_pack.py merge BOOT.bin APP.bin OUT.bin
      Bootloader padded to 128 KB, then the application: one image to flash at
      0x08000000 on a board that has no bootloader yet (the first wired flash).
"""
import argparse
import hashlib
import struct
import sys
import zlib

MAGIC = 0x57465350          # "PSFW"
HDR_VERSION = 1
HW_ID = 0x31415350          # "PSA1"
FLASH_BASE = 0x08000000
SECTOR = 0x20000
APP_BASE = FLASH_BASE + SECTOR
APP_MAX = 6 * SECTOR
VECTOR_SPAN = 1024

# magic, hdr_version, hdr_size, hw_id, load_addr, app_size, reserved0,
# sha256[32], version[16], reserved1   (hdr_crc32 follows)
_BODY = struct.Struct("<IHHIIII32s16sI")
HDR_SIZE = _BODY.size + 4
assert HDR_SIZE == 80


def header(app: bytes, version: str = "") -> bytes:
    if not VECTOR_SPAN <= len(app) <= APP_MAX:
        raise ValueError(f"application is {len(app)} B; must be {VECTOR_SPAN}..{APP_MAX}")
    sp, pc = struct.unpack_from("<II", app, 0)
    if not (0x20000000 < sp <= 0x20020000 or 0x24000000 < sp <= 0x24050000):
        raise ValueError(f"initial SP 0x{sp:08x} is not in RAM: not an application image")
    if not (pc & 1 and APP_BASE <= (pc & ~1) < APP_BASE + APP_MAX):
        raise ValueError(f"reset handler 0x{pc:08x} is outside 0x{APP_BASE:08x}+: "
                         "linked for the old layout (no bootloader)?")
    ver = version.encode("ascii")
    if len(ver) > 16:
        raise ValueError("version is longer than 16 B")
    body = _BODY.pack(MAGIC, HDR_VERSION, HDR_SIZE, HW_ID, APP_BASE, len(app), 0,
                      hashlib.sha256(app).digest(), ver.ljust(16, b"\0"), 0)
    return body + struct.pack("<I", zlib.crc32(body))


def pack(app: bytes, version: str = "") -> bytes:
    return header(app, version) + app


def merge(boot: bytes, app: bytes) -> bytes:
    if len(boot) > SECTOR:
        raise ValueError(f"bootloader is {len(boot)} B; sector 0 holds {SECTOR}")
    header(app)  # same checks as an update image
    return boot.ljust(SECTOR, b"\xff") + app


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("pack")
    p.add_argument("app")
    p.add_argument("out")
    p.add_argument("--version", default="")
    m = sub.add_parser("merge")
    m.add_argument("boot")
    m.add_argument("app")
    m.add_argument("out")
    a = ap.parse_args(argv)
    try:
        if a.cmd == "pack":
            data = pack(open(a.app, "rb").read(), a.version)
        else:
            data = merge(open(a.boot, "rb").read(), open(a.app, "rb").read())
    except ValueError as e:
        print(f"fw_pack: {e}", file=sys.stderr)
        return 1
    with open(a.out, "wb") as f:
        f.write(data)
    print(f"fw_pack: {a.out} ({len(data)} B)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
