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
VERSION = 2
REQ = struct.Struct("<IHHQQQQII")   # 48 bayt
RESP = struct.Struct("<IHHQII")     # 24 bayt

WRITE, GETPID, GETTICK, BRK = 1, 3, 4, 5
OPEN, READ, CLOSE, LSEEK = 9, 10, 11, 12
FORK, EXEC, WAIT = 6, 7, 8
SHM_CREATE, SHM_WRITE, SHM_READ, SHM_DESTROY = 23, 24, 25, 26
IPC_SEND, IPC_RECV = 27, 28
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

    # 7. Sanal surec: fork -> exec(pid) -> wait, cikis kodu 42.
    _, child, _, _ = bridge.call(req(FORK, seq=14))
    if child <= 0:
        die(f"fork child={child}")
    pname = b"child.bin\0"
    _, ret, _, _ = bridge.call(req(EXEC, len(pname), child, seq=15, payload=pname))
    if ret != 0:
        die("exec")
    _, ret, _, _ = bridge.call(req(WAIT, child, seq=16))
    if ret != -1:
        die("wait: cocuk cikmamisken -1 gelmedi")
    _, ret, _, _ = bridge.call(req(EXIT, 42, child, seq=17))
    if ret != 0:
        die("exit")
    _, code, _, _ = bridge.call(req(WAIT, child, seq=18))
    if code != 42:
        die(f"wait cikis kodu {code} != 42")
    _, ret, _, _ = bridge.call(req(WAIT, child, seq=19))
    if ret != -1:
        die("wait: temizlenen cocuk tekrar donmedi")

    # 8. Paylasilan bellek: create/write/read/destroy.
    _, handle, _, _ = bridge.call(req(SHM_CREATE, 64, seq=20))
    if handle <= 0:
        die("shm_create")
    data = b"vancos-shm-42"
    _, n, _, _ = bridge.call(req(SHM_WRITE, handle, 8, len(data), seq=21,
                               payload=data))
    if n != len(data):
        die("shm_write")
    _, n, _, out = bridge.call(req(SHM_READ, handle, 8, len(data), seq=22),
                              expect_payload=True)
    if n != len(data) or out != data:
        die(f"shm_read ret={n} data={out!r}")
    _, ret, _, _ = bridge.call(req(SHM_DESTROY, handle, seq=23))
    if ret != 0:
        die("shm_destroy")

    # 9. IPC kuyrugu: gonderen ayni kopru oldugu icin from=cur_pid, to=cur_pid.
    _, pid, _, _ = bridge.call(req(GETPID, seq=24))
    msg = b"ipc-merhaba"
    _, ret, _, _ = bridge.call(req(IPC_SEND, pid, 0, len(msg), seq=25,
                                 payload=msg))
    if ret != 0:
        die("ipc_send")
    _, n, _, out = bridge.call(req(IPC_RECV, 0, 64, seq=26),
                              expect_payload=True)
    if n != len(msg) or out != msg:
        die(f"ipc_recv ret={n} data={out!r}")

    # 10. IPC recv bilinmeyen from: -1
    _, ret, _, _ = bridge.call(req(IPC_RECV, 999999, 64, seq=27))
    if ret != -1:
        die("ipc_recv bilinmeyen from")

    bridge.close()
    print("ucabi: A<->B protokolu OK (write/getpid/gettick/brk/file/ping/crc/"
          "fork/exec/wait/shm/ipc)")


if __name__ == "__main__":
    main()
