pdcc -E -D__SUBC__ -D__WIN32__ -Dunsigned= -Dlong=int -Dshort=int -Dconst= -Ddouble=int -I ../../pdos/pdpclib -I../../pdos/src -o worldw.i worldw.c
sccwin -S worldw.i
del worldw.i

pdas --oformat coff -o worldw.o worldw.s

rem ldwin -s -nostdlib -o worldw.exe ../../pdos/pdpclib/w32start.o worldw.o ../../pdos/pdpclib/msvcrt.a ../../pdos/src/krnlc32.lib ../../pdos/src/kernel32.a ../../pdos/pdpclib/winsupc.obj
pdld --no-insert-timestamp -s -nostdlib -o worldw.exe ../../pdos/pdpclib/w32start.o worldw.o ../../pdos/pdpclib/msvcrt.a ../../pdos/src/krnlc32.lib ../../pdos/src/kernel32.a ../../pdos/pdpclib/winsupc.obj

rem ..\s86\s86 -o worldw.o worldw.s
rem ..\s86\sld -o worldw.exe worldw.o
