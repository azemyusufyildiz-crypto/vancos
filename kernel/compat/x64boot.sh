#!/bin/bash
# Uyumluluk katmani: ikinci cekirdegi (x64 PDOS) QEMU ile boot eder.
# VHD kaynak dizinde de var; yerel kopya yoksa ona duser.
VHD="${UCA64_X64_VHD:-$HOME/uca64-dev/kernel/ucx64.vhd}"
if [ ! -f "$VHD" ]; then
    VHD="$HOME/x64-multiboot2-dev/ucx64.vhd"
fi
if [ ! -f "$VHD" ]; then
    echo "x64 VHD bulunamadi" >&2
    exit 1
fi
exec qemu-system-x86_64 -drive file="$VHD",format=raw -m 256 \
    -monitor stdio -no-reboot "$@"
