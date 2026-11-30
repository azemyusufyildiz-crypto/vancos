#!/usr/bin/env python3
import struct,zlib,sys
inp,out=sys.argv[1],sys.argv[2]
with open(inp,'rb') as f:
    hdr=f.readline()
    assert hdr.startswith(b'P6')
    line=f.readline()
    while line.startswith(b'#'): line=f.readline()
    w,h=map(int,line.split())
    _=f.readline()
    data=f.read(w*h*3)
raw=bytearray()
for y in range(h):
    raw.append(0)
    raw.extend(data[y*w*3:(y+1)*w*3])
def chunk(t,d):
    c=struct.pack('>I',len(d))+t+d
    return c+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
with open(out,'wb') as f:
    f.write(b'\x89PNG\r\n\x1a\n')
    f.write(chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0)))
    f.write(chunk(b'IDAT',zlib.compress(bytes(raw),9)))
    f.write(chunk(b'IEND',b''))
print(out)
