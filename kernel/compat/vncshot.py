#!/usr/bin/env python3
"""RFB 3.8 ekran goruntusu alir ve PPM olarak kaydeder."""
import select, socket, struct, sys, time

port = int(sys.argv[1]) if len(sys.argv) > 1 else 5901
out = sys.argv[2] if len(sys.argv) > 2 else 'shot.ppm'

def recvn(s, n):
    buf = b''
    while len(buf) < n:
        c = s.recv(n - len(buf))
        if not c:
            raise EOFError('closed')
        buf += c
    return buf

def parse_raw(data, bpp):
    off = 0
    rects = []
    while off + 4 <= len(data):
        if data[off] != 0:
            break
        count = struct.unpack('>H', data[off+2:off+4])[0]
        off += 4
        for _ in range(count):
            if off + 12 > len(data):
                return rects
            x, y, w, h = struct.unpack('>HHHH', data[off:off+8])
            enc = struct.unpack('>i', data[off+8:off+12])[0]
            off += 12
            n = w * h * (bpp // 8) if enc == 0 else 0
            pix = data[off:off+n]
            off += n
            if enc == 0 and len(pix) == n:
                rects.append((x, y, w, h, pix))
    return rects

s = socket.create_connection(('127.0.0.1', port), 5)
s.settimeout(5)
try:
    ver = recvn(s, 12)
    s.sendall(b'RFB 003.008\n')
    nsec = recvn(s, 1)[0]
    sec = recvn(s, nsec)
    if 1 not in sec:
        raise SystemExit('no None auth')
    s.sendall(b'\x01')
    if struct.unpack('>I', recvn(s, 4))[0] != 0:
        raise SystemExit('auth failed')
    s.sendall(b'\x01')
    init = recvn(s, 24)
    width, height = struct.unpack('>HH', init[:4])
    pf = init[4:20]
    bpp, depth, big, tc = pf[0], pf[1], pf[2], pf[3]
    rm = struct.unpack('>H', pf[4:6])[0]
    gm = struct.unpack('>H', pf[6:8])[0]
    bm = struct.unpack('>H', pf[8:10])[0]
    rs, gs, bs = pf[10], pf[11], pf[12]
    name_len = struct.unpack('>I', init[20:24])[0]
    if name_len:
        recvn(s, name_len)
    s.sendall(b'\x00\x00\x00\x00' + pf)
    encs = [0, -1]
    s.sendall(struct.pack('>BBH', 2, 0, len(encs)) + b''.join(struct.pack('>i', e) for e in encs))
    fb = bytearray(width * height * 3)
    got = 0
    end = time.time() + 8
    while time.time() < end and got < 1:
        s.sendall(struct.pack('>BBHHHH', 3, 0 if got == 0 else 1, 0, 0, width, height))
        ready, _, _ = select.select([s], [], [], 0.3)
        if not ready:
            continue
        data = s.recv(262144)
        for x, y, w, h, pix in parse_raw(data, bpp):
            bppb = bpp // 8
            for yy in range(h):
                for xx in range(w):
                    off = (yy * w + xx) * bppb
                    if bppb == 4:
                        v = struct.unpack('<I', pix[off:off+4])[0]
                    elif bppb == 2:
                        v = struct.unpack('<H', pix[off:off+2])[0]
                    else:
                        v = pix[off]
                    if tc:
                        r = ((v >> rs) & rm)
                        g = ((v >> gs) & gm)
                        b = ((v >> bs) & bm)
                        # scale masks
                        if rm: r = r * 255 // rm
                        if gm: g = g * 255 // gm
                        if bm: b = b * 255 // bm
                    else:
                        r=g=b=v&0xff
                    di = ((y+yy)*width + (x+xx))*3
                    fb[di:di+3] = bytes([r,g,b])
            got += 1
    with open(out, 'wb') as f:
        f.write(('P6\n%d %d\n255\n' % (width, height)).encode())
        f.write(fb)
    print(out, width, height, bpp, got)
finally:
    s.close()
