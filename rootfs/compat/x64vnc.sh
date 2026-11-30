#!/bin/bash
# Gercek bir RFB istemcisiyle QEMU VNC'sini test eder: ekran pikselleri,
# VNC uzerinden klavye ve fare olaylari. -nographic yerine VNC kullanilir.
set -e
cd "$(dirname "$0")"

QEMU=$(command -v qemu-system-x86_64 || true)
[ -n "$QEMU" ] || { echo "x64vnc: qemu-system-x86_64 yok" >&2; exit 1; }
[ -f ../x64/kernel.elf ] || { echo "x64vnc: once build.sh" >&2; exit 1; }

PORT=${VNC_PORT:-5901}
python3 - "$PORT" <<'PY'
import socket,sys
s=socket.socket()
try:
    s.connect(("127.0.0.1",int(sys.argv[1])))
except OSError:
    sys.exit(0)
print("x64vnc: %s portu baska bir surecte kullaniliyor" % sys.argv[1], file=sys.stderr)
sys.exit(1)
PY

T=$(mktemp -d "${TMPDIR:-/tmp}/vancos-vnc.XXXXXX")
QP=""
trap 'kill "$QP" 2>/dev/null || true; rm -rf "$T"' EXIT

# Tarayici VNC client'lari (noVNC) Turkce karakterleri Unicode keysym
# (0x011F gibi) gonderir; QEMU'nun tr keymapi ise eski X11 keysym
# (gbreve=0x02BB) kullanir. Uxxxx satirlariyla ikisini esliyoruz.
TR_KEYMAP=""
for p in "${PREFIX:-/data/data/com.termux/files/usr}/share/qemu/keymaps/tr" \
         /usr/share/qemu/keymaps/tr /usr/share/keymaps/tr; do
    [ -f "$p" ] && { TR_KEYMAP="$p"; break; }
done
[ -n "$TR_KEYMAP" ] || { echo "x64vnc: tr keymap bulunamadi" >&2; exit 1; }
cp "$TR_KEYMAP" "$T/tr-unicode"
# Canli bir QEMU oturumu disk.img'yi kilitliyor olabilir; test icin kopya kullan.
cp ../x64/disk.img "$T/disk.img"
cat >> "$T/tr-unicode" <<'EOF'
U011F 0x1a
U011E 0x1a
U0131 0x17
U0130 0x28
U00FC 0x18
U00DC 0x18
U015F 0x27
U015E 0x27
U00F6 0x34
U00D6 0x34
U00E7 0x35
U00C7 0x35
EOF

"$QEMU" -kernel ../x64/kernel.elf -m 128 \
    -drive file="$T/disk.img",format=raw,if=ide,index=0 \
    -vnc 127.0.0.1:$((PORT - 5900)),websocket=on -k "$T/tr-unicode" \
    -monitor unix:$T/mon.sock,server,nowait > "$T/qemu.log" 2>&1 &
QP=$!
sleep 4
python3 ./x64vnc.py "$PORT"
echo "x64: QEMU VNC (ham framebuffer + TR-Q klavye + PS/2 fare) OK"
