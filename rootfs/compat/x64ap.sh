#!/bin/bash
# Ikinci CPU'nun kendi TSS/IDT/syscall yoluyla ring3 programini calistirdigini
# ve BSP'den gelen LAPIC IPI kesmesini isledigini dogrular.
set -e
cd "$(dirname "$0")"

out=$(timeout 15 qemu-system-x86_64 -kernel ../x64/kernel.elf -m 128 -smp 2 \
      -nographic -no-reboot 2>&1 || true)

check()
{
    if ! printf '%s\n' "$out" | grep -q "$1"; then
        printf '%s\n' "$out"
        echo "HATA: $2" >&2
        exit 1
    fi
}

check 'SMP OK: AP long mode' 'AP long mode başlamadı'
check 'AP ring3: TSS/IDT/syscall/IPI IRQ OK' 'AP ring3 yolu kurulmadı'
check 'AP user mode OK: syscall write/gettick' 'AP syscall write/gettick çalışmadı'
check 'AP second syscall OK' 'AP ikinci syscall çağrısı çalışmadı'
check 'AP user ticks OK: BSP IPI IRQ' 'AP IPI kesmesi sayacı ilerlemedi'
check 'AP user exit' 'AP exit syscall’u tamamlanmadı'

if printf '%s\n' "$out" | grep -q 'APFAULT'; then
    printf '%s\n' "$out"
    echo 'HATA: AP istisna/#PF aldı' >&2
    exit 1
fi

hdr=$(readelf -h ../x64/aphello)
type=$(printf '%s\n' "$hdr" | grep 'Type:' | awk '{print $2}')
entry=$(printf '%s\n' "$hdr" | grep 'Entry point address' | awk '{print $4}')
if [ "$type" != "DYN" ] || [ "$entry" != "0x0" ]; then
    echo "HATA: aphello PIE değil (type=$type entry=$entry)" >&2
    exit 1
fi

echo "x64 AP: TSS/IDT/syscall ring3 + BSP IPI IRQ OK"
