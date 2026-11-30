#!/usr/bin/env python3
"""QEMU socket netdev karsi tarafi: ARP yaniti, UDP PONG ve TCP echo.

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
TCP_ACK = b"TCP-ACK:"
HOST_MAC = bytes.fromhex("020000000001")
HOST_IP = bytes([10, 0, 2, 2])
PEER_ISN = 0x5000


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


def checksum(data):
    if len(data) % 2:
        data += b"\x00"
    total = sum(struct.unpack("!%dH" % (len(data) // 2), data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return (~total) & 0xFFFF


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


def tcp_reply(frame):
    """SYN -> SYN/ACK, PSH+ACK verisi -> TCP-ACK: + echo."""
    flags = frame[47]
    guest_seq = struct.unpack("!I", frame[38:42])[0]
    guest_mac = frame[6:12]
    guest_ip = frame[26:30]
    sport = frame[34:36]
    dport = frame[36:38]
    data = frame[54:] if len(frame) > 54 else b""
    syn = bool(flags & 0x02)
    psh = bool(flags & 0x08)
    ack = bool(flags & 0x10)

    if not (syn and not ack) and not (psh and ack):
        return None

    if syn and not ack:
        out_flags = 0x12                  # SYN|ACK
        out_seq = PEER_ISN
        out_ack = guest_seq + 1
        payload = b""
    elif psh:
        out_flags = 0x18                  # PSH|ACK
        out_seq = PEER_ISN + 1
        out_ack = guest_seq + len(data)
        payload = TCP_ACK + data
    else:
        return None

    tcp = bytearray(20 + len(payload))
    tcp[0:2] = dport
    tcp[2:4] = sport
    tcp[4:8] = struct.pack("!I", out_seq)
    tcp[8:12] = struct.pack("!I", out_ack)
    tcp[12] = 0x50
    tcp[13] = out_flags
    tcp[14:16] = b"\x20\x00"
    tcp[16:18] = b"\x00\x00"
    tcp[18:20] = b"\x00\x00"
    tcp[20:] = payload
    pseudo = HOST_IP + guest_ip + struct.pack("!BBH", 0, 6, len(tcp))
    cs = checksum(pseudo + bytes(tcp))
    tcp[16:18] = struct.pack("!H", cs)

    iplen = 20 + len(tcp)
    ip = bytearray(20)
    ip[0] = 0x45
    ip[2:4] = struct.pack("!H", iplen)
    ip[4:6] = b"\x00\x01"
    ip[8] = 64
    ip[9] = 6
    ip[12:16] = HOST_IP
    ip[16:20] = guest_ip
    ip[10:12] = struct.pack("!H", checksum(bytes(ip)))

    r = bytearray(14 + iplen)
    r[0:6] = guest_mac
    r[6:12] = HOST_MAC
    r[12:14] = b"\x08\x00"
    r[14:34] = ip
    r[34:] = tcp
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
got_arp = got_ping = got_tcp_syn = False
tcp_data_count = 0
end = time.time() + 25
try:
    while time.time() < end and not (got_arp and got_ping and tcp_data_count >= 2):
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
            elif etype == 0x0800 and frame[23] == 6:
                reply = tcp_reply(frame)
                if reply is not None:
                    if not got_tcp_syn and frame[47] & 0x02:
                        got_tcp_syn = True
                        print("x64net: TCP SYN alindi, SYN/ACK gonderildi",
                              file=sys.stderr)
                    elif frame[47] & 0x08:
                        tcp_data_count += 1
                        print("x64net: TCP veri #%d alindi, TCP-ACK gonderildi"
                              % tcp_data_count, file=sys.stderr)
                    send_frame(s, reply)
            elif etype == 0x0800 and PING in frame:
                got_ping = True
                send_frame(s, udp_reply(frame))
                print("x64net: UDP ping alindi, PONG gonderildi",
                      file=sys.stderr)
    if not (got_arp and got_ping and got_tcp_syn and tcp_data_count >= 2):
        fail("ARP=%s UDP=%s TCP-SYN=%s TCP-DATA=%d" %
             (got_arp, got_ping, got_tcp_syn, tcp_data_count))
    time.sleep(1)
finally:
    s.close()
