#!/bin/bash
# Uyumluluk katmani: x86_64 ELF'yi ARM64 host uzerinde QEMU ile calistirir.
# Kullanim: x64run.sh program [args...]
if [ $# -eq 0 ]; then
    echo "kullanim: x64run.sh <x64-elf> [args...]" >&2
    exit 1
fi
exec qemu-x86_64 "$@"
