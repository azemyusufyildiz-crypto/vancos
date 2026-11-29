This is the VancOs full distribution
Available from http://pdos.org.

This is the start of VancOs-generic on 64-bit ARM Linux.

Although the VancOs-generic kernel is 100% public domain, there are some
copyrighted (virus-licensed) tools included in source
form, which are not currently being built.

You can do this on a Linux AArch64 (arm64) machine:

chmod 755 bios.exe
./bios.exe
exit

Other commands that word are "cd", "type", and "dir".
You can type "bwbasic" to get a BASIC interpreter.
You can try:
print 3+4
print "hi"
quit

You can use micro-emacs to create a BASIC program, like:

e temp.bas

for x = 1 to 5
print "hi", x
next

ctrl-x, ctrl-s to save
ctrl-x, ctrl-c to exit
ctrl-g to cancel if you make a mistake

bwbasic temp.bas


"pcomm" works too.

Alternatively you can run bios.efi from an EFI shell
to do the same thing, or boot from it by renaming it
to \efi\boot\bootaa64.efi
Or run it under qemu like this:

qemu-system-aarch64 -cpu max -M virt ^
-drive if=pflash,format=raw,readonly=on,file=edk2-aarch64-code.fd ^
-drive file=fat:rw:arm64test -device ramfb ^
-device qemu-xhci -device usb-tablet -device usb-kbd
Other useful parameters are "-enable-kvm" if running on
native ARM64 and "-nographic"


New is:
(We are expecting to switch to the Linux
tools=mingw64 makebios.a64
for the pseudobios and makefile.yar for applications
and still makecomm.pa6 for pcomm, but with mingw support)

bios.exe was created using makebios.val
bios.efi was created using makebios.va6
pcomm.exe was created using makecomm.pa6 (to produce a
  PE executable) rather than makecomm.a64 (for ELF)
(but since these can't be generated on a Windows 2000
system they are not being produced automatically so
are probably out of date - but that will possibly
change when a Linux ARM64 shell script is available)
(Actually we are shifting to Visual C now, so we'll
use a different makefile)
(It's currently working even though long is 64-bit
for the currently-built one)


bwbasic.exe was created using makefile.var

mfemul.exe was created using mfemul.mk2

msged.exe was built using makefile.yap


Old was:
bios.exe was created using makebios.a64
bios.efi was created using makebios.ua6
