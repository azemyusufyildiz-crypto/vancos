pdcc -E -D__SUBC__ -D__WIN32__ -Dunsigned= -Dlong=int -Dshort=int -Dconst= -Ddouble=int -I ../../pdos/pdpclib -o world.i world.c
sccwin -S world.i
del world.i

pdas --oformat coff -o world.o world.s

rem ldwin -s -nostdlib -o world.exe ../../pdos/pdpclib/w32start.o world.o ../../pdos/pdpclib/msvcrt.a ../../pdos/pdpclib/winsupc.obj
pdld --no-insert-timestamp -s -nostdlib -o world.exe ../../pdos/pdpclib/w32start.o world.o ../../pdos/pdpclib/msvcrt.a ../../pdos/pdpclib/winsupc.obj

rem ..\s86\s86 -o world.o world.s
rem ..\s86\sld -o world.exe world.o
