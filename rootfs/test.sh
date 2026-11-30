#!/bin/bash
# rootfs uzerinde tum programlari kisa sureyle test eder.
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

echo "== cc64 (x64 asm) =="
printf 'pcomm\ncc64 -s ../sdk/hello.c\nexit\nexit\n' | timeout 30 ./bios 2>&1 \
  | grep -E 'Compiling|bios exiting'

echo "== pdas / pdld =="
printf 'pdas --help\nexit\n' | timeout 15 ./bios 2>&1 \
  | grep -E 'Usage: pdas'
printf 'pdld --version\nexit\n' | timeout 15 ./bios 2>&1 \
  | grep -E 'pdld 0.19'

echo "== x64 uyumluluk katmani =="
printf 'pcomm\nx64 compat/hello64\nexit\nexit\n' | timeout 30 ./bios 2>&1 \
  | grep -E 'hello from x64'

echo "== iki UEFI goruntusu =="
printf 'pcomm\nuefi\nexit\nexit\n' | timeout 15 ./bios 2>&1 \
  | grep -E 'bootaa64.efi: MZ/PE OK|bootx64.efi: MZ/PE OK'

echo "== x64 derleyici ARM uzerinde (pcomm uzerinden) =="
printf 'pcomm\nx64cc -o compat/deneme64 compat/hello64c.c\nx64 compat/deneme64\nexit\nexit\n' \
  | timeout 40 ./bios 2>&1 \
  | grep -E 'x64 C, ARM uzerinde derlendi'

rm -f compat/deneme64

echo "== paylasilan A<->B ABI (pcomm uzerinden) =="
printf 'pcomm\nbridge\nexit\nexit\n' | timeout 60 ./bios 2>&1 \
  | grep -E 'ucabi: A<->B protokolu OK'

echo "== cc64 ARM64 backend (native) =="
./arm64test.sh

echo "== cc64 PE import / callback / x64 float =="
./cc64test.sh

# cc64 testleri bu dosyalari uretir; temiz birak.
rm -f bcclib.asm con ../sdk/hello.asm arm64tiny.asm arm64call.asm arm64more.asm

echo "Test tamam."
