#!/usr/bin/env python3
"""VancOs A<->B kopru protokolu testi (Python tarafi B gibi davranir)."""
import os
import struct
import subprocess
import sys
import tempfile
import time
import zlib

MAGIC = 0x55434142
VERSION = 1
REQ = struct.Struct("<IHHQQQQII")   # 48 bayt
RESP = struct.Struct("<IHHQII")     # 24 bayt

WRITE, GETPID, GETTICK, BRK = 1, 3, 4, 5
OPEN, READ, CLOSE, LSEEK = 9, 10, 11, 12
EXIT, PING = 60, 240


def req(nr, a1=0, a2=0, a3=0, a4=0, seq=0, payload=b"", version=VERSION,
        bad_crc=False):
    body = REQ.pack(MAGIC, version, nr, a1, a2, a3, a4, seq, 0)
    crc = zlib.crc32(body[:-4]) & 0xFFFFFFFF
    if bad_crc:
        crc ^= 1
    return REQ.pack(MAGIC, version, nr, a1, a2, a3, a4, seq, crc) + payload


def read_exact(f, n):
    out = b""
    while len(out) < n:
        chunk = f.read(n - len(out))
        if not chunk:
            raise EOFError("kopru erken kapandi")
        out += chunk
    return out


class Bridge:
    def __init__(self, path):
        self.p = subprocess.Popen([path], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE)

    def call(self, frame, expect_payload=False):
        self.p.stdin.write(frame)
        self.p.stdin.flush()
        wire = read_exact(self.p.stdout, RESP.size)
        magic, ver, nr, ret, seq, crc = RESP.unpack(wire)
        if magic != MAGIC or ver != VERSION:
            raise AssertionError(f"magic/version bozuk: {magic:#x}/{ver}")
        if crc != (zlib.crc32(wire[:-4]) & 0xFFFFFFFF):
            raise AssertionError("cevap CRC'si bozuk")
        if ret >= (1 << 63):          # wire u64, ABI tarafi isaretli
            ret -= (1 << 64)
        n = max(0, ret) if expect_payload else 0
        if n > 65536:
            raise AssertionError(f"payload cok buyuk: {n}")
        data = read_exact(self.p.stdout, n) if n else b""
        return nr, ret, seq, data

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=5)


def die(msg):
    print("ucabi testi BASARISIZ:", msg, file=sys.stderr)
    sys.exit(1)


def main():
    bridge = Bridge(sys.argv[1] if len(sys.argv) > 1 else "./ucbridge")

    # 1. Ping: ayni ABI sayisi, deterministik cevap.
    _, ret, seq, _ = bridge.call(req(PING, 0x12345678, seq=1))
    if ret != (0x12345678 ^ 0xA5A5A5A5) & 0xFFFFFFFF or seq != 1:
        die("ping/seq")

    # 1b. Tekrar eden seq reddedilmeli.
    _, ret, _, _ = bridge.call(req(PING, 1, seq=1))
    if ret != -1:
        die("tekrar seq reddedilmedi")

    # 2. write: payload inline, stderr'e yazar (binary stdout kirlenmez).
    msg = b"UCABI bridge OK\n"
    _, ret, _, _ = bridge.call(req(WRITE, 2, len(msg), seq=2, payload=msg))
    if ret != len(msg):
        die(f"write ret={ret}")
    err = bridge.p.stderr.read(len(msg))
    if err != msg:
        die(f"write payload={err!r}")

    # 3. getpid / gettick.
    _, pid, _, _ = bridge.call(req(GETPID, seq=3))
    if pid <= 0:
        die("getpid")
    _, t1, _, _ = bridge.call(req(GETTICK, seq=4))
    time.sleep(0.02)
    _, t2, _, _ = bridge.call(req(GETTICK, seq=5))
    if t1 <= 0 or t2 < t1:
        die(f"gettick {t1} -> {t2}")

    # 4. Dosya yolu: open + write + lseek + read + close.
    fd_path = None
    with tempfile.NamedTemporaryFile(prefix="ucabi-", delete=False) as tf:
        fd_path = tf.name
    try:
        name = fd_path.encode() + b"\0"
        _, fd, _, _ = bridge.call(req(OPEN, len(name), 1, seq=6, payload=name))
        if fd < 0:
            die("open")
        text = b"paylasilan-abi\n"
        _, n, _, _ = bridge.call(req(WRITE, fd, len(text), seq=7, payload=text))
        if n != len(text):
            die("dosyaya write")
        _, rc, _, _ = bridge.call(req(LSEEK, fd, 0, seq=8))
        if rc != 0:
            die("lseek")
        _, n, _, data = bridge.call(req(READ, fd, 64, seq=9), expect_payload=True)
        if n != len(text) or data[:n] != text:
            die(f"read ret={n} data={data[:n]!r}")
        _, rc, _, _ = bridge.call(req(CLOSE, fd, seq=10))
        if rc != 0:
            die("close")
    finally:
        if fd_path and os.path.exists(fd_path):
            os.unlink(fd_path)

    # 5. brk: pointer donduruyor (0 olmamali).
    _, old, _, _ = bridge.call(req(BRK, 64, seq=11))
    if old == 0 or old == (1 << 64) - 1:
        die("brk")

    # 6. Bozuk CRC ve yanlis surum reddedilmeli.
    _, ret, _, _ = bridge.call(req(PING, 7, seq=12, bad_crc=True))
    if ret != -1:
        die("bozuk CRC reddedilmedi")
    _, ret, _, _ = bridge.call(req(PING, 7, seq=13, version=VERSION + 1))
    if ret != -1:
        die("yanlis surum reddedilmedi")

    # 7. Desteklenmeyen surec cagrilari -1 donmeli (takilmamali).
    _, ret, _, _ = bridge.call(req(EXIT, 3, seq=14))
    if ret != -1:
        die("exit kopru uzerinden kabul edildi")

    bridge.close()
    print("ucabi: A<->B protokolu OK (write/getpid/gettick/brk/file/ping/crc)")


if __name__ == "__main__":
    main()
