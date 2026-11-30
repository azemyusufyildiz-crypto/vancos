#!/bin/bash
# Paylasilan ABI'yi derle, kopru protokolunu uctarafli test et.
set -e
cd "$(dirname "$0")"

CC=${CC:-clang}
echo "== ucabi.c / ucbridge.c =="
$CC -O2 -Wall -Wextra -Werror -c ucabi.c -o ucabi_check.o
$CC -O2 -Wall -Wextra -Werror -o ucbridge ucbridge.c ucabi.c

echo "== protokol testi =="
python3 ucabi_test.py ./ucbridge

echo "== B cekirdegi ABI numaralariyla uyum =="
for pair in "WRITE 1" "GETPID 3" "GETTICK 4" "BRK 5" "FORK 6" "EXEC 7" \
            "WAIT 8" "OPEN 9" "READ 10" "CLOSE 11" \
            "SHM_CREATE 23" "SHM_WRITE 24" "SHM_READ 25" "SHM_DESTROY 26" \
            "IPC_SEND 27" "IPC_RECV 28" "SOCKET 29" "CONNECT 30" \
            "SEND 31" "RECV 32" "EXIT 60"; do
    set -- $pair
    if ! grep -q "UC_SYS_$1 .*$2U" ucabi.h; then
        echo "ucabi: UC_SYS_$1=$2 baslikta yok" >&2
        exit 1
    fi
done

echo "ucabi: build + bridge + numbering OK"
