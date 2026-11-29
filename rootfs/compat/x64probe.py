#!/usr/bin/env python3
"""x64 cekirdegini QEMU'da boot edip VGA ekranini PPM olarak kaydeder.

Bu cihazda grafik terminal olmadigi icin QEMU monitor uzerinden
`screendump` kullanilir. Cikti: <tmp>/x64screen.ppm
"""
import os
import socket
import subprocess
import sys
import tempfile
import time

VHD = os.environ.get("VANCOS_X64_VHD", os.path.expanduser("~/vancos-dev/kernel/vancos-x64.vhd"))
if not os.path.isfile(VHD):
    VHD = os.path.expanduser("~/x64-multiboot2-dev/ucx64.vhd")

tmp = tempfile.gettempdir()
sock_path = os.path.join(tmp, "vancos-qemu-mon.sock")
ppm_path = os.path.join(tmp, "vancos-x64-screen.ppm")
for path in (sock_path, ppm_path):
    try:
        os.unlink(path)
    except FileNotFoundError:
        pass

qemu = subprocess.Popen(
    ["qemu-system-x86_64", "-drive", f"file={VHD},format=raw", "-m", "256",
     "-display", "none", "-monitor", f"unix:{sock_path},server=on,wait=off",
     "-no-reboot"],
    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
)
try:
    time.sleep(6)
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(sock_path)
    s.sendall(f"screendump {ppm_path}\n".encode())
    time.sleep(2)
    s.sendall(b"info status\n")
    time.sleep(1)
    s.close()
finally:
    qemu.terminate()
    try:
        qemu.wait(timeout=5)
    except subprocess.TimeoutExpired:
        qemu.kill()

if os.path.isfile(ppm_path):
    print(f"x64 cekirdegi boot edildi, ekran: {ppm_path} ({os.path.getsize(ppm_path)} bayt)")
else:
    print("x64 ekran goruntusu alinamadi", file=sys.stderr)
    sys.exit(1)
