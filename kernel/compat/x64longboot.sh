#!/bin/bash
# Kendi x86_64 ELF'imizin PVH -> long mode -> ring3 syscall zincirini dogrular.
set -e
cd "$(dirname "$0")"

out=$(timeout 12 qemu-system-x86_64 -kernel ../x64/kernel.elf -m 128 \
      -nographic -no-reboot 2>&1 || true)

if ! printf '%s\n' "$out" | grep -q 'VancOs x64 kernel: boot OK'; then
    printf '%s\n' "$out"
    echo "HATA: x64 long mode boot basarisiz" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'HEAP OK: kmalloc/kfree reuse'; then
    printf '%s\n' "$out"
    echo "HATA: cekirdek heap self-testi basarisiz" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'isolated CR3'; then
    printf '%s\n' "$out"
    echo "HATA: surec bazli CR3 izolasyonu bulunamadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'RAMFS ready: 5 files'; then
    printf '%s\n' "$out"
    echo "HATA: RAM fs kurulmadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'PIE ASLR'; then
    printf '%s\n' "$out"
    echo "HATA: PIE ASLR katani yok" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'ASLR vbase:'; then
    printf '%s\n' "$out"
    echo "HATA: ASLR tabanlari basilmadi" >&2
    exit 1
fi
nvbase=$(printf '%s\n' "$out" | grep -o 'vbase=[0-9a-f]*' | sort -u | wc -l)
if [ "$nvbase" -lt 4 ]; then
    printf '%s\n' "$out"
    echo "HATA: 4 surec icin ayri vbase yok ($nvbase)" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'user mode OK: syscall write/exit'; then
    printf '%s\n' "$out"
    echo "HATA: x64 ring3 / syscall calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userprog pid='; then
    printf '%s\n' "$out"
    echo "HATA: getpid syscall'u calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q '0x0000000000000000'; then
    printf '%s\n' "$out"
    echo "HATA: getpid/gettick hex cikisi bos" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'ticks='; then
    printf '%s\n' "$out"
    echo "HATA: gettick syscall'u calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userprog2: brk heap OK'; then
    printf '%s\n' "$out"
    echo "HATA: brk/heap syscall'u calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'RAMFS-FILE-OK'; then
    printf '%s\n' "$out"
    echo "HATA: RAM fs read syscall'u calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userprog2: RAMFS read OK'; then
    printf '%s\n' "$out"
    echo "HATA: open/read/close zinciri calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userbad: kernel write attempt'; then
    printf '%s\n' "$out"
    echo "HATA: kasitli izolasyon testi calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'user #PF pid='; then
    printf '%s\n' "$out"
    echo "HATA: kullanicidan kernel yazmasi #PF uretmedi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'CR2=0000000000150000'; then
    printf '%s\n' "$out"
    echo "HATA: #PF CR2 0x150000 degil" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'exec OK'; then
    printf '%s\n' "$out"
    echo "HATA: fork/exec zinciri calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userprog2: wait OK'; then
    printf '%s\n' "$out"
    echo "HATA: wait/cikis kodu zinciri calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'userprog2: round-robin scheduler OK'; then
    printf '%s\n' "$out"
    echo "HATA: ikinci surec calismadi" >&2
    exit 1
fi
if ! printf '%s\n' "$out" | grep -q 'TT'; then
    printf '%s\n' "$out"
    echo "HATA: PIT/zamanlayici tick'i gelmedi" >&2
    exit 1
fi
if [ "$(printf '%s\n' "$out" | grep -c 'user exit')" -lt 3 ]; then
    printf '%s\n' "$out"
    echo "HATA: uc surecin exit syscall'u tamamlanmadi" >&2
    exit 1
fi

# User ELF'leri PIE (ET_DYN) olmali; taban adresini yukleyici secer.
for f in userprog userprog2 userbad; do
    hdr=$(readelf -h "../x64/$f")
    type=$(printf '%s\n' "$hdr" | grep 'Type:' | awk '{print $2}')
    entry=$(printf '%s\n' "$hdr" | grep 'Entry point address' | awk '{print $4}')
    if [ "$type" != "DYN" ] || [ "$entry" != "0x0" ]; then
        echo "HATA: $f PIE degil (type=$type entry=$entry)" >&2
        exit 1
    fi
done

# QEMU interrupt log'unda long-mode CR3 degerleri iki farkli olmali.
qlog=$(mktemp)
timeout 6 qemu-system-x86_64 -kernel ../x64/kernel.elf -m 128 \
    -nographic -no-reboot -d int -D "$qlog" >/dev/null 2>&1 || true
ncr3=$(grep 'CR0=80000011' "$qlog" | grep -o 'CR3=[0-9a-f]\{16\}' | sort -u | wc -l)
rm -f "$qlog"
if [ "$ncr3" -lt 2 ]; then
    echo "HATA: CR3 degisimi dogrulanamadi ($ncr3)" >&2
    exit 1
fi

# Ikinci CPU LAPIC INIT/SIPI ile long mode'a girmeli ve tick uretmeli.
smpout=$(timeout 10 qemu-system-x86_64 -kernel ../x64/kernel.elf -m 128 -smp 2 \
         -nographic -no-reboot 2>&1 || true)
if ! printf '%s\n' "$smpout" | grep -q 'SMP OK: AP long mode'; then
    printf '%s\n' "$smpout"
    echo "HATA: AP long mode'a giremedi" >&2
    exit 1
fi
if ! printf '%s\n' "$smpout" | grep -q 'AP tick'; then
    printf '%s\n' "$smpout"
    echo "HATA: AP calismiyor (tick yok)" >&2
    exit 1
fi

echo "x64: heap -> SMP(AP) -> RAM fs -> PIE ASLR -> exec/wait -> fork -> user #PF izolasyonu OK"
