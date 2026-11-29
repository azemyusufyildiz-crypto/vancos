pdcc -E -D__SUBC__ -D__MSDOS__ -Dunsigned= -Dlong=int -Dshort=int -Dconst= -Ddouble=int -I ../../pdos/pdpclib -o world.i world.c
sccdos -S world.i
rm world.i
s86 -o world.o world.s
rm world.s
sld -s -o world.exe -L lib lib\crt0.o world.o -lscc
