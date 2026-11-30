#!/bin/bash
# VancOs: VancOs-generic AArch64 yerel clang/ld ile derleme
# Termux aarch64; clang, make, binutils kurulu olmali.
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

TARGET="arm"
case "${1:-}" in
    --target|-t)
        TARGET="${2:-arm}"
        shift 2 || true
        ;;
    --target=*)
        TARGET="${1#--target=}"
        shift || true
        ;;
    arm|hybrid)
        TARGET="$1"
        shift || true
        ;;
    "" )
        ;;
    -h|--help)
        echo "Kullanim: ./build.sh [--target arm|hybrid]"
        echo "  arm    : ARM64 yerel araclar + bootaa64.efi (varsayilan)"
        echo "  hybrid : arm + x86_64 cekirdek/UEFI/compat (gecici duraklatildi; deneysel)"
        exit 0
        ;;
    *)
        echo "Bilinmeyen arguman: $1" >&2
        echo "Kullanim: ./build.sh [--target arm|hybrid]" >&2
        exit 1
        ;;
esac
if [ "$TARGET" != "arm" ] && [ "$TARGET" != "hybrid" ]; then
    echo "Gecersiz hedef: $TARGET (arm|hybrid)" >&2
    exit 1
fi
echo "==> hedef: $TARGET"

echo "== 1/12 pdpclib =="
cd pdpclib
rm -f *.o pdplinux.a pdptest
make -f makefile.a64 altld=ld CC=clang

# pcomm icin a64supa LINUX=0 ile gerekir; pdplinux.a icindeki kopya LINUX=1 olarak kaldı.
echo "== 2/12 pcomm =="
as --defsym LINUX=0 --defsym ELF=1 --defsym STACKPARM=0 -o a64supa.o a64supa.asm
cd "$ROOT/generic"
make -f makecomm.a64 CC=clang

echo "== 3/12 bios =="
make -f makebios.a64 CC=clang

# uemacs, pcomm gibi pgastart + pdplinux.a ile baglanir; bios argumanlari boyle gecer.
echo "== 4/12 uemacs =="
cd "$ROOT/memacs"
make -f makefile.native CC=clang

echo "== 5/12 cc64 =="
cd "$ROOT/cc64"
make -f makefile.native CC=clang

echo "== 6/12 pdas / pdld (yerel araclar) =="
for tool in pdas pdld; do
    if [ -f "$ROOT/$tool/makefile.native" ]; then
        ( cd "$ROOT/$tool" && make -f makefile.native CC=clang )
    else
        echo "$tool: makefile.native yok, atlanıyor"
    fi
done

echo "== 7/12 SDK ornegi =="
cd "$ROOT/sdk"
make -f makefile.app APP=hello SRCS=hello.c

echo "== 8/12 UEFI iskeleti =="
if [ -f "$ROOT/boot/build.sh" ]; then
    ( cd "$ROOT/boot" && ./build.sh )
else
    echo "boot/build.sh yok, atlanıyor"
fi

echo "== 9/12 rootfs =="
mkdir -p "$ROOT/rootfs/dos" "$ROOT/rootfs/tmp"
cp "$ROOT/generic/bios" "$ROOT/rootfs/bios"
cp "$ROOT/generic/pcomm" "$ROOT/rootfs/dos/pcomm"
cp "$ROOT/memacs/uemacs" "$ROOT/rootfs/dos/uemacs"
cp "$ROOT/cc64/cc64" "$ROOT/rootfs/dos/cc64"
cp "$ROOT/sdk/hello" "$ROOT/rootfs/dos/hello"
for tool in pdas pdld; do
    [ -f "$ROOT/$tool/$tool" ] && cp "$ROOT/$tool/$tool" "$ROOT/rootfs/dos/$tool"
done
[ -f "$ROOT/boot/bootaa64.efi" ] && cp "$ROOT/boot/bootaa64.efi" "$ROOT/rootfs/bootaa64.efi"

if [ "$TARGET" = "hybrid" ]; then
    echo "== UYARI: hybrid hedef gecici olarak duraklatildi (deneysel/arsiv). =="
    echo "== 10/12 cift ISA / QEMU uyumluluk katmani =="
    ( cd "$ROOT/kernel/x64-bin" && ./build.sh )
    mkdir -p "$ROOT/rootfs/compat"
    cp -r "$ROOT/kernel/compat/." "$ROOT/rootfs/compat/"
    cp -r "$ROOT/compat/." "$ROOT/rootfs/compat/"
    cp "$ROOT/kernel/x64-bin/hello64" "$ROOT/rootfs/compat/hello64"

    echo "== 11/12 ARM uzerinde x64 derleyici + ikinci cekirdek + UEFI(B) =="
    ( cd "$ROOT/kernel/x64-compiler" && ./build.sh )
    ( cd "$ROOT/kernel/x64" && ./build.sh && ./efi_build.sh )
    mkdir -p "$ROOT/rootfs/compat" "$ROOT/rootfs/efi"
    cp "$ROOT/kernel/x64-compiler/x64cc" "$ROOT/rootfs/compat/x64cc"
    cp "$ROOT/kernel/x64-compiler/hello64c.c" "$ROOT/rootfs/compat/hello64c.c"
    cp "$ROOT/kernel/x64-compiler/hello64c" "$ROOT/rootfs/compat/hello64c"
    cp "$ROOT/boot/bootaa64.efi" "$ROOT/rootfs/efi/bootaa64.efi"
    cp "$ROOT/kernel/x64/bootx64.efi" "$ROOT/rootfs/efi/bootx64.efi"
    # B UEFI'si ESP'de uzantisiz \kernel ELF'ini arar: artik gercek cekirdek.
    cp "$ROOT/kernel/x64/kernel.elf" "$ROOT/rootfs/efi/kernel"

    echo "== 12/12 ikiz cekirdek dogrulama =="
    "$ROOT/kernel/compat/uefi.sh"

    echo "Bitti: hybrid (deneysel/arsiv) derlendi; aktif odak ARM."
else
    echo "== 10/12 ARM hedef: x64/compat atlandi =="
    mkdir -p "$ROOT/rootfs/efi"
    cp "$ROOT/boot/bootaa64.efi" "$ROOT/rootfs/efi/bootaa64.efi"
    echo "Bitti: ARM hedef (ARM64 araclar + bootaa64.efi), rootfs"
fi
