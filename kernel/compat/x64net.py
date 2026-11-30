#!/usr/bin/env python3
"""QEMU socket netdev (TCP) karsi tarafi: ARP yaniti + UDP PONG.

QEMU: -netdev socket,id=n1,listen=127.0.0.1:9997
      TCP uzerinde her ethernet cercevesi 4 bayt buyuk-endian uzunluk
      oneci ile tasinir.
"""

import socket
import struct
import sys
import time

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 9997
PING = b"VANCOS-UDP-PING"
PONG = b"VANCOS-UDP-PONG\n"
HOST_MAC = bytes.fromhex("020000000001")
HOST_IP = bytes([10, 0, 2, 2])


def fail(msg):
    print("x64net: HATA: " + msg, file=sys.stderr)
    sys.exit(1)


def recv_frame(sock, buf):
    while len(buf) >= 4:
        n = struct.unpack("!I", buf[:4])[0]
        if n == 0 or n > 4096:
            buf = buf[4:]
            continue
        if len(buf) < 4 + n:
            break
        frame = buf[4:4 + n]
        buf = buf[4 + n:]
        return frame, buf
    return None, buf


def send_frame(sock, frame):
    sock.sendall(struct.pack("!I", len(frame)) + frame)


def arp_reply(frame):
    src_mac = frame[6:12]
    src_ip = frame[26:30]
    r = bytearray(42)
    r[0:6] = src_mac
    r[6:12] = HOST_MAC
    r[12:14] = b"\x08\x06"
    r[14:16] = b"\x00\x01"
    r[16:18] = b"\x08\x00"
    r[18] = 6
    r[19] = 4
    r[20:22] = b"\x00\x02"
    r[22:28] = HOST_MAC
    r[28:32] = HOST_IP
    r[32:38] = src_mac
    r[38:42] = src_ip
    return bytes(r)


def checksum(data):
    if len(data) % 2:
        data += b"\x00"
    total = sum(struct.unpack("!%dH" % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return (~total) & 0xFFFF


def udp_reply(frame):
    guest_mac = frame[6:12]
    src_ip = frame[26:30]
    dst_ip = frame[30:34]
    sport = frame[34:36]
    dport = frame[36:38]
    payload = PONG
    ulen = 8 + len(payload)
    iplen = 20 + ulen
    r = bytearray(42 + len(payload))
    r[0:6] = guest_mac
    r[6:12] = HOST_MAC
    r[12:14] = b"\x08\x00"
    r[14] = 0x45
    r[16:18] = struct.pack("!H", iplen)
    r[20:22] = b"\x00\x01"
    r[22] = 64
    r[23] = 17
    r[26:30] = HOST_IP
    r[30:34] = src_ip
    hdr = bytearray(r[14:34])
    hdr[10:12] = b"\x00\x00"
    r[24:26] = struct.pack("!H", checksum(bytes(hdr)))
    r[34:36] = dport
    r[36:38] = sport
    r[38:40] = struct.pack("!H", ulen)
    r[40:42] = b"\x00\x00"
    r[42:] = payload
    return bytes(r)


s = socket.socket()
s.settimeout(0.2)
for _ in range(100):
    try:
        s.connect(("127.0.0.1", PORT))
        break
    except OSError:
        time.sleep(0.1)
else:
    fail("QEMU netdev baglantisi kurulamadi")
s.settimeout(1)

buf = b""
got_arp = got_ping = False
end = time.time() + 15
try:
    while time.time() < end and not (got_arp and got_ping):
        try:
            data = s.recv(65536)
            if not data:
                break
            buf += data
        except socket.timeout:
            pass
        while True:
            frame, buf = recv_frame(s, buf)
            if frame is None:
                break
            etype = (frame[12] << 8) | frame[13]
            if etype == 0x0806 and frame[20:22] == b"\x00\x01":
                got_arp = True
                send_frame(s, arp_reply(frame))
                print("x64net: ARP istegi alindi, yanit gonderildi",
                      file=sys.stderr)
            elif etype == 0x0800 and PING in frame:
                got_ping = True
                send_frame(s, udp_reply(frame))
                print("x64net: UDP ping alindi, PONG gonderildi",
                      file=sys.stderr)
    if not (got_arp and got_ping):
        fail("ARP=%s UDP=%s (paketler gelmedi)" % (got_arp, got_ping))
    # Cevaplarin gecmesi icin kisa sure bekleyip cik.
    time.sleep(1)
finally:
    s.close()
