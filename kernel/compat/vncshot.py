#!/usr/bin/env python3
"""RFB 3.8 ekran goruntusu alir ve PPM olarak kaydeder.

Varsayilan: tam framebuffer ister, birkaç kez yeniler, yeterince renkli
bir kare gorunce kaydeder. QEMU VGA/GOP boot ekranini yakalamak icin
--wait ve --min-colors kullanilabilir.
"""
import argparse
import select
import socket
import struct
import time


def recvn(s, n):
    buf = b''
    while len(buf) < n:
        c = s.recv(n - len(buf))
        if not c:
            raise EOFError('baglanti kapandi')
        buf += c
    return buf


def parse_rects(data, bpp):
    off = 0
    rects = []
    while off + 4 <= len(data):
        if data[off] != 0:
            break
        if off + 4 > len(data):
            break
        count = struct.unpack('>H', data[off + 2:off + 4])[0]
        off += 4
        for _ in range(count):
            if off + 12 > len(data):
                return rects, off
            x, y, w, h = struct.unpack('>HHHH', data[off:off + 8])
            enc = struct.unpack('>i', data[off + 8:off + 12])[0]
            off += 12
            bppb = bpp // 8
            n = w * h * bppb if enc == 0 else 0
            pix = data[off:off + n]
            off += n
            if enc == 0 and len(pix) == n:
                rects.append((x, y, w, h, pix))
            elif enc != 0:
                # Bilinmeyen encoding: atla; boyut bilinmiyor, guvenli tarafta kal.
                return rects, off
    return rects, off


def decode_pixel(v, tc, rm, gm, bm, rs, gs, bs):
    if not tc:
        c = v & 0xff
        return c, c, c
    rv = (v >> rs) & rm
    gv = (v >> gs) & gm
    bv = (v >> bs) & bm
    if rm:
        rv = rv * 255 // rm
    if gm:
        gv = gv * 255 // gm
    if bm:
        bv = bv * 255 // bm
    return rv, gv, bv


def apply_rect(fb, width, bpp, tc, rm, gm, bm, rs, gs, bs, rect):
    x, y, w, h, pix = rect
    bppb = bpp // 8
    for yy in range(h):
        row = (y + yy) * width
        for xx in range(w):
            o = (yy * w + xx) * bppb
            if bppb == 4:
                v = struct.unpack('<I', pix[o:o + 4])[0]
            elif bppb == 2:
                v = struct.unpack('<H', pix[o:o + 2])[0]
            elif bppb == 1:
                v = pix[o]
            else:
                continue
            r, g, b = decode_pixel(v, tc, rm, gm, bm, rs, gs, bs)
            di = (row + (x + xx)) * 3
            fb[di:di + 3] = bytes([r, g, b])


def unique_colors(fb, sample=4000):
    # Hizli yaklasik olcum: ornekleme.
    step = max(3, (len(fb) // 3 // sample) * 3)
    seen = set()
    for i in range(0, len(fb), step):
        seen.add(bytes(fb[i:i + 3]))
        if len(seen) > 256:
            return 257
    return len(seen)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('port', nargs='?', type=int, default=5901)
    ap.add_argument('out', nargs='?', default='shot.ppm')
    ap.add_argument('--wait', type=float, default=8.0, help='Toplam bekleme suresi')
    ap.add_argument('--min-colors', type=int, default=8, help='Kaydetmeden once beklenen min renk')
    ap.add_argument('--full-every', type=float, default=1.5, help='Tam guncelleme istegi araligi')
    args = ap.parse_args()

    s = socket.create_connection(('127.0.0.1', args.port), 5)
    s.settimeout(5)
    try:
        recvn(s, 12)
        s.sendall(b'RFB 003.008\n')
        nsec = recvn(s, 1)[0]
        sec = recvn(s, nsec)
        if 1 not in sec:
            raise SystemExit('None auth yok')
        s.sendall(b'\x01')
        if struct.unpack('>I', recvn(s, 4))[0] != 0:
            raise SystemExit('auth basarisiz')
        s.sendall(b'\x01')

        init = recvn(s, 24)
        width, height = struct.unpack('>HH', init[:4])
        pf = init[4:20]
        bpp = pf[0]
        tc = pf[3]
        rm = struct.unpack('>H', pf[4:6])[0]
        gm = struct.unpack('>H', pf[6:8])[0]
        bm = struct.unpack('>H', pf[8:10])[0]
        rs, gs, bs = pf[10], pf[11], pf[12]
        name_len = struct.unpack('>I', init[20:24])[0]
        if name_len:
            recvn(s, name_len)

        s.sendall(b'\x00\x00\x00\x00' + pf)
        encs = [0, -1]
        s.sendall(struct.pack('>BBH', 2, 0, len(encs)) +
                  b''.join(struct.pack('>i', e) for e in encs))

        fb = bytearray(width * height * 3)
        best = bytearray(fb)
        best_colors = -1
        rects_total = 0
        deadline = time.time() + args.wait
        next_full = 0.0
        i = 0
        while time.time() < deadline:
            now = time.time()
            incr = 0 if now >= next_full else 1
            if incr == 0:
                next_full = now + args.full_every
            s.sendall(struct.pack('>BBHHHH', 3, incr, 0, 0, width, height))
            ready, _, _ = select.select([s], [], [], 0.35)
            if not ready:
                i += 1
                continue
            data = s.recv(262144)
            rects, _ = parse_rects(data, bpp)
            for r in rects:
                apply_rect(fb, width, bpp, tc, rm, gm, bm, rs, gs, bs, r)
            rects_total += len(rects)
            colors = unique_colors(fb)
            if colors > best_colors:
                best_colors = colors
                best[:] = fb
                if best_colors >= args.min_colors:
                    # Biraz daha bekle, ekran otursun.
                    time.sleep(0.4)
                    s.sendall(struct.pack('>BBHHHH', 3, 0, 0, 0, width, height))
                    ready, _, _ = select.select([s], [], [], 0.5)
                    if ready:
                        data = s.recv(262144)
                        rects, _ = parse_rects(data, bpp)
                        for r in rects:
                            apply_rect(fb, width, bpp, tc, rm, gm, bm, rs, gs, bs, r)
                        rects_total += len(rects)
                        colors = unique_colors(fb)
                        if colors >= best_colors:
                            best_colors = colors
                            best[:] = fb
                    break
            i += 1

        with open(args.out, 'wb') as f:
            f.write(('P6\n%d %d\n255\n' % (width, height)).encode())
            f.write(best)
        print('%s %dx%d bpp=%d rects=%d colors~=%d' %
              (args.out, width, height, bpp, rects_total, best_colors))
    finally:
        s.close()


if __name__ == '__main__':
    main()
