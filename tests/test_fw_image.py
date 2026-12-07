"""Host tests for the update image path: Shared/sha256.c, Shared/fw_image.c,
User/Edit/src/fw_recv.c and build-tools/fw_pack.py, checked against hashlib
and zlib. No board needed.

Run: python3 tests/test_fw_image.py
"""
import hashlib
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build-tools"))
import fw_pack  # noqa: E402

# fwimg_hdr_check_t / fwrx_res_t / fwrx_state_t
HDR_OK, BAD_MAGIC, BAD_VERSION, BAD_CRC, BAD_HW, BAD_ADDR, BAD_SIZE = range(7)
OK, REFUSED, BAD_HEADER, BAD_LEN, BAD_OFFSET, BAD_STATE, BAD_IMAGE, IO = range(8)
IDLE, RECEIVING, READY = range(3)

TMP = Path(tempfile.mkdtemp(prefix="psa-fw-"))
EXE = TMP / "fw_host"


def build():
    srcs = ["tests/fw_host.c", "Shared/sha256.c", "Shared/fw_image.c", "User/Edit/src/fw_recv.c"]
    subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                    "-IShared", "-IUser/Edit/inc", *srcs, "-o", str(EXE)], cwd=ROOT, check=True)


def host(*args, stdin=None):
    return subprocess.run([str(EXE), *map(str, args)], input=stdin, capture_output=True,
                          text=True, check=True).stdout


def write(name, data):
    p = TMP / name
    p.write_bytes(data)
    return p


def fake_app(size, seed=1):
    """Bytes that pass fw_pack's sanity check: SP in AXI SRAM, reset handler in the app."""
    rnd = random.Random(seed)
    body = bytes(rnd.getrandbits(8) for _ in range(size - 8))
    return struct.pack("<II", 0x24050000, fw_pack.APP_BASE + 0x1235) + body


def test_sha256():
    rnd = random.Random(7)
    for n in [0, 1, 55, 56, 63, 64, 65, 119, 120, 1000, 4096, 200_003]:
        data = bytes(rnd.getrandbits(8) for _ in range(n))
        assert host("sha", write("s.bin", data)).strip() == hashlib.sha256(data).hexdigest(), n


def test_crc32():
    for data in [b"", b"123456789", os.urandom(80)]:
        assert int(host("crc", write("c.bin", data)), 16) == zlib.crc32(data)


def test_header_from_fw_pack_is_accepted():
    img = fw_pack.pack(fake_app(5000), "1.0.1-dev")
    assert len(img) == 80 + 5000
    assert int(host("hdr", write("h.bin", img))) == HDR_OK
    assert img[80:] == fake_app(5000)


def test_header_rejections():
    app = fake_app(4096)
    good = bytearray(fw_pack.pack(app))

    def check(mutate, expected, resign=True):
        b = bytearray(good)
        mutate(b)
        if resign:
            struct.pack_into("<I", b, 76, zlib.crc32(bytes(b[:76])))
        assert int(host("hdr", write("h.bin", bytes(b)))) == expected

    check(lambda b: struct.pack_into("<I", b, 0, 0x12345678), BAD_MAGIC)
    check(lambda b: struct.pack_into("<H", b, 4, 2), BAD_VERSION)
    check(lambda b: b.__setitem__(40, b[40] ^ 1), BAD_CRC, resign=False)
    check(lambda b: struct.pack_into("<I", b, 8, 0x32415350), BAD_HW)
    check(lambda b: struct.pack_into("<I", b, 12, 0x08000000), BAD_ADDR)
    check(lambda b: struct.pack_into("<I", b, 16, 4097), BAD_SIZE)       # file is one byte short
    # Truncated file: header says 4096 B follow, fewer do.
    assert int(host("hdr", write("h.bin", bytes(good[:-1])))) == BAD_SIZE


def test_fw_pack_refuses_wrong_images():
    for bad in [b"\x00" * 100,                                               # too small
                struct.pack("<II", 0x24050000, 0x08000201) + bytes(2000),    # old layout (0x0800xxxx)
                struct.pack("<II", 0xFFFFFFFF, 0xFFFFFFFF) + bytes(2000),    # erased
                fake_app(fw_pack.APP_MAX + 32)]:                             # too big
        try:
            fw_pack.pack(bad)
        except ValueError:
            continue
        raise AssertionError("fw_pack accepted a bad image")


def test_merge_layout():
    boot, app = b"\x01" * 3000, fake_app(2048)
    full = fw_pack.merge(boot, app)
    assert full[:3000] == boot and set(full[3000:0x20000]) == {0xFF} and full[0x20000:] == app


def test_vectors():
    ok = lambda sp, pc: int(host("vec", f"{sp:x}", f"{pc:x}"))
    assert ok(0x24050000, 0x08020401) == 1
    assert ok(0x20020000, 0x080DFFF1) == 1
    assert ok(0xFFFFFFFF, 0xFFFFFFFF) == 0        # erased: the vector-table-last guard
    assert ok(0x24050000, 0x08020400) == 0        # not Thumb
    assert ok(0x24050000, 0x08000401) == 0        # inside the bootloader
    assert ok(0x24050000, 0x080E0001) == 0        # settings sector
    assert ok(0x24050004, 0x08020401) == 0        # past AXI SRAM


def recv(img, script):
    out = TMP / "out.bin"
    if out.exists():
        out.unlink()
    lines = host("recv", write("img.bin", img), out, stdin="\n".join(script) + "\n").splitlines()
    rows = [tuple(map(int, l.split())) for l in lines]
    return rows, (out.read_bytes() if out.exists() else None)


def chunks(size, n=128, start=0):
    return [f"data {o} {min(n, size - o)}" for o in range(start, size, n)]


def test_recv_in_order():
    app = fake_app(10_000)
    img = fw_pack.pack(app)
    rows, out = recv(img, ["begin", *chunks(10_000), "end"])
    assert all(r[0] == OK for r in rows)
    assert rows[-1] == (OK, 10_000, READY)
    assert out == img


def test_recv_retransmit_overlap_and_gap():
    app = fake_app(1100)
    img = fw_pack.pack(app)
    script = ["begin", "data 0 128", "data 0 128",       # duplicate: OK, nothing written
              "data 64 128",                             # straddles: writes 64 new bytes
              "data 400 100",                            # gap: BAD_OFFSET, resume at 192
              *chunks(1100, 100, start=192), "end"]
    rows, out = recv(img, script)
    assert rows[2] == (OK, 128, RECEIVING)
    assert rows[3] == (OK, 192, RECEIVING)
    assert rows[4] == (BAD_OFFSET, 192, RECEIVING)
    assert rows[-1] == (OK, 1100, READY)
    assert out == img


def test_recv_end_early_keeps_transfer():
    img = fw_pack.pack(fake_app(2000))
    rows, out = recv(img, ["begin", *chunks(1024), "end", *chunks(2000, start=1024), "end"])
    assert rows[1 + 8] == (BAD_OFFSET, 1024, RECEIVING)
    assert rows[-1] == (OK, 2000, READY) and out == img


def test_recv_corrupt_byte_is_refused():
    app = fake_app(1024)
    img = fw_pack.pack(app)
    bad = bytes([app[500] ^ 0xFF])
    script = ["begin", *chunks(500), f"rawdata 500 {bad.hex()}", *chunks(1024, start=501), "end"]
    rows, out = recv(img, script)
    assert rows[-1] == (BAD_IMAGE, 0, IDLE)
    assert out is None                                  # nothing committed


def test_recv_bounds_and_order():
    img = fw_pack.pack(fake_app(1024))
    rows, _ = recv(img, ["data 0 10", "end",            # nothing begun
                         "begin", "data 0 129",         # over FWRX_CHUNK_MAX
                         "data 1000 30",                # past the end of the image
                         "data 0 0"])
    assert [r[0] for r in rows] == [BAD_STATE, BAD_STATE, OK, BAD_LEN, BAD_LEN, BAD_LEN]


def test_recv_bad_header_and_restart():
    img = bytearray(fw_pack.pack(fake_app(1024)))
    img[3] ^= 0xFF
    rows, _ = recv(bytes(img), ["begin"])
    assert rows == [(BAD_HEADER, 0, IDLE)]
    good = fw_pack.pack(fake_app(1024))
    # A second begin mid-transfer starts over from zero.
    rows, out = recv(good, ["begin", *chunks(512), "begin", *chunks(1024), "end"])
    assert rows[5] == (OK, 0, RECEIVING) and rows[-1] == (OK, 1024, READY) and out == good


def test_recv_write_failure_drops_transfer():
    img = fw_pack.pack(fake_app(1024))
    rows, out = recv(img, ["begin", "failwrite 3", *chunks(1024), "end"])
    # writes: 1st and 2nd chunk ok, 3rd fails
    assert rows[4] == (IO, 0, IDLE)
    assert rows[5][0] == BAD_STATE and rows[-1][0] == BAD_STATE and out is None


def test_recv_abort():
    img = fw_pack.pack(fake_app(1024))
    rows, out = recv(img, ["begin", *chunks(1024), "end", "abort", "end"])
    assert rows[-2] == (OK, 0, IDLE) and rows[-1][0] == BAD_STATE
    assert out == img          # committed before the abort; abort only forgets it


if __name__ == "__main__":
    build()
    tests = [(n, f) for n, f in sorted(globals().items()) if n.startswith("test_")]
    for name, fn in tests:
        fn()
        print(f"ok  {name}")
    print(f"{len(tests)} passed")
