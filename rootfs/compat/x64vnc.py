#!/usr/bin/env python3
"""Kucuk RFB 3.8 istemcisi: QEMU VNC sunucusundan ham framebuffer okur,
klavye/fare olayi gonderir. Harici VNC client kurmaya gerek kalmadan
'VNC gercekten calisiyor mu?' sorusunu dogrular."""

import select
import socket
import struct
import sys
import time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 5901


def fail(msg):
    print("x64vnc: HATA: " + msg, file=sys.stderr)
    sys.exit(1)


def recvn(s, n):
    buf = b""
    while len(buf) < n:
        chunk = s.recv(n - len(buf))
        if not chunk:
            raise EOFError("VNC baglantisi kapandi")
        buf += chunk
    return buf


def parse_updates(data, bpp):
    """FramebufferUpdate mesajlarini parcalar. Sadece raw (0) ve
    DesktopSize (-1) pseudo-encoding'i bekler; digerleri atlanir."""
    off = 0
    rects = []
    while off + 4 <= len(data):
        msg = data[off]
        if msg != 0:
            break
        count = struct.unpack(">H", data[off + 2:off + 4])[0]
        off += 4
        for _ in range(count):
            if off + 12 > len(data):
                return rects
            x, y, w, h = struct.unpack(">HHHH", data[off:off + 8])
            enc = struct.unpack(">i", data[off + 8:off + 12])[0]
            off += 12
            n = w * h * (bpp // 8) if enc == 0 else 0
            pixels = data[off:off + n]
            off += n
            if n and len(pixels) == n:
                rects.append((w, h, pixels))
    return rects


s = socket.create_connection(("127.0.0.1", PORT), 5)
s.settimeout(5)
try:
    version = recvn(s, 12)
    if not version.startswith(b"RFB 00"):
        fail("RFB versiyonu gelmedi")
    s.sendall(b"RFB 003.008\n")
    count = recvn(s, 1)[0]
    types = recvn(s, count)
    if 1 not in types:
        fail("None guvenlik yontemi desteklenmiyor")
    s.sendall(b"\x01")
    if struct.unpack(">I", recvn(s, 4))[0] != 0:
        fail("guvenlik anlasmasi basarisiz")
    s.sendall(b"\x01")                     # ClientInit: shared

    init = recvn(s, 24)
    width, height = struct.unpack(">HH", init[:4])
    pf = init[4:20]
    bpp = pf[0]
    name_len = struct.unpack(">I", init[20:24])[0]
    if name_len:
        recvn(s, name_len)
    if width < 100 or height < 100:
        fail("gecersiz ekran boyutu %dx%d" % (width, height))

    s.sendall(b"\x00\x00\x00\x00" + pf)     # SetPixelFormat
    # QEMU, raw tek basina yetmiyor: DesktopSize pseudo-encoding de bildirilmeli.
    encs = [0, -1]
    s.sendall(struct.pack(">BBH", 2, 0, len(encs)) +
              b"".join(struct.pack(">i", e) for e in encs))

    def pump(seconds, incremental):
        data = bytearray()
        end = time.time() + seconds
        while time.time() < end:
            s.sendall(struct.pack(">BBHHHH", 3, 1 if incremental else 0,
                                  0, 0, width, height))
            ready, _, _ = select.select([s], [], [], 0.25)
            if ready:
                data.extend(s.recv(262144))
        return bytes(data)

    first = pump(2.0, False)
    rects = parse_updates(first, bpp)
    if not rects:
        fail("framebuffer update gelmedi")
    colors = max(len(set(r[2])) for r in rects)
    if colors < 2:
        fail("ekran tek renk (yazi yok)")

    # TR-Q klavye: q + tarayici VNC'nin gonderdigi Unicode keysym'ler
    # (g=0x011F, i=0x0131, u=0x00FC). RFB 3.8 KeyEvent 8 bayt:
    # type, down, 2 bayt hizalama, 4 bayt keysym.
    for keysym in (0x71, 0x011F, 0x0131, 0x00FC):
        s.sendall(struct.pack(">BBHI", 4, 1, 0, keysym))
        time.sleep(0.1)
        s.sendall(struct.pack(">BBHI", 4, 0, 0, keysym))
        time.sleep(0.1)
    # PS/2 fare: PointerEvent, sol tus + (200,150).
    s.sendall(struct.pack(">BBHH", 5, 1, 200, 150))

    after = pump(2.0, True)
    rects += parse_updates(after, bpp)
    if not rects:
        fail("klavye/fare sonrasi guncelleme gelmedi")

    print("VNC OK: %dx%d bpp=%d, %d raw rect, klavye/fare olaylari iletildi"
          % (width, height, bpp, len(rects)))
finally:
    s.close()
