#!/usr/bin/env python3
"""OVMF GOP framebuffer dogrulama: RFB 3.8 ile 1024x768x32 modunu okur.

Not: OVMF'in GOP framebuffer'i QEMU VNC yuzeyinden farkli bir gölge
buffer olabilir; cekirdek ayrica kendi adres uzayindan pixel readback
yapar ve serial uzerinden 'FB OK' bildirir (ovmfvnc.sh kontrol eder).
"""

import socket
import struct
import sys

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 5901


def fail(msg):
    print("ovmfvnc: HATA: " + msg, file=sys.stderr)
    sys.exit(1)


def recvn(s, n):
    buf = b""
    while len(buf) < n:
        chunk = s.recv(n - len(buf))
        if not chunk:
            raise EOFError("VNC baglantisi kapandi")
        buf += chunk
    return buf


s = socket.create_connection(("127.0.0.1", PORT), 5)
s.settimeout(5)
try:
    if not recvn(s, 12).startswith(b"RFB 00"):
        fail("RFB versiyonu gelmedi")
    s.sendall(b"RFB 003.008\n")
    count = recvn(s, 1)[0]
    types = recvn(s, count)
    if 1 not in types:
        fail("None guvenlik yontemi desteklenmiyor")
    s.sendall(b"\x01")
    if struct.unpack(">I", recvn(s, 4))[0] != 0:
        fail("guvenlik anlasmasi basarisiz")
    s.sendall(b"\x01")  # shared desktop

    init = recvn(s, 24)
    width, height = struct.unpack(">HH", init[:4])
    bpp = init[4]
    name_len = struct.unpack(">I", init[20:24])[0]
    if name_len:
        recvn(s, name_len)
    if (width, height, bpp) != (1024, 768, 32):
        fail("GOP modu %dx%d bpp=%d (1024x768x32 bekleniyor)" %
             (width, height, bpp))
    print("ovmfvnc: RFB GOP modu OK: 1024x768x32")
    sys.exit(0)
finally:
    s.close()
