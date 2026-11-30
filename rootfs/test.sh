#!/bin/bash
# ARM rootfs uzerinde temel programlari test eder.
# x64/hybrid testleri ayri vancos-x64 agacinda tutulur.
set -e
cd "$(dirname "$0")"

echo "== ver / help =="
printf 'pcomm\nhelp\nver\nexit\nexit\n' | timeout 10 ./bios 2>&1 \
  | grep -E 'VancOs-generic command processor|AArch64, native ELF|bios exiting'

echo "== SDK hello =="
printf 'pcomm\nhello Merhaba\nexit\nexit\n' | timeout 10 ./bios 2>&1 \
  | grep -E 'argv\[1\] = Merhaba|bios exiting'

echo "== gecmis =="
printf 'pcomm\necho merhaba\nhistory\n!!\nexit\nexit\n' | timeout 10 ./bios 2>&1 \
  | grep -E '^   1  echo merhaba|merhaba'

echo "== pdas / pdld =="
printf 'pdas --help\nexit\n' | timeout 15 ./bios 2>&1 \
  | grep -E 'Usage: pdas'
printf 'pdld --version\nexit\n' | timeout 15 ./bios 2>&1 \
  | grep -E 'pdld 0.19'

echo "== cc64 ARM64 backend (native) =="
./arm64test.sh

# cc64 testleri bu dosyalari uretir; temiz birak.
rm -f bcclib.asm con ../sdk/hello.asm arm64tiny.asm arm64call.asm arm64more.asm

echo "ARM test tamam."
