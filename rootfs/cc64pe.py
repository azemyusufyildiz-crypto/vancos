#!/usr/bin/env python3
# cc64 -exe uretiminin PE32+ import tablosunu dogrular.
import struct
import sys


def main():
    path = sys.argv[1]
    want_dll = sys.argv[2].lower()
    want_name = sys.argv[3]

    data = open(path, 'rb').read()
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    if data[pe:pe + 4] != b'PE\0\0':
        raise SystemExit('PE imzasi yok')
    nsections = struct.unpack_from('<H', data, pe + 6)[0]
    optsize = struct.unpack_from('<H', data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from('<H', data, opt)[0]
    if magic != 0x20b:
        raise SystemExit('PE32+ bekleniyor, magic=0x%x' % magic)
    dirs = opt + 112
    import_rva, import_size = struct.unpack_from('<II', data, dirs + 8)
    if not import_rva:
        raise SystemExit('import dizini yok')

    sections = []
    for i in range(nsections):
        off = opt + optsize + 40 * i
        name = data[off:off + 8].rstrip(b'\0').decode('ascii', 'replace')
        vsize, vaddr, rawsize, rawoff = struct.unpack_from('<IIII', data, off + 8)
        sections.append((name, vaddr, vsize, rawoff, rawsize))

    def rva_to_off(rva):
        for _, vaddr, vsize, rawoff, rawsize in sections:
            if vaddr <= rva < vaddr + max(vsize, rawsize):
                return rawoff + (rva - vaddr)
        raise SystemExit('RVA 0x%x bir bolumde degil' % rva)

    def cstr(off):
        end = data.index(b'\0', off)
        return data[off:end].decode('ascii', 'replace')

    off = rva_to_off(import_rva)
    found = []
    while True:
        lookup, _, _, name_rva, iat_rva = struct.unpack_from('<IIIII', data, off)
        if not (lookup or name_rva or iat_rva):
            break
        dll = cstr(rva_to_off(name_rva)).lower()
        names = []
        table = rva_to_off(lookup or iat_rva)
        while True:
            entry = struct.unpack_from('<Q', data, table)[0]
            if not entry:
                break
            if entry & (1 << 63):
                names.append('ordinal:%d' % (entry & 0xffff))
            else:
                names.append(cstr(rva_to_off(entry) + 2))
            table += 8
        found.append((dll, names))
        off += 20

    for dll, names in found:
        print('DLL %s: %s' % (dll, ','.join(names)))
    if not any(dll == want_dll and want_name in names for dll, names in found):
        raise SystemExit('import bulunamadi: %s!%s' % (want_dll, want_name))
    print('PE import OK')


if __name__ == '__main__':
    main()
