pdcc -E -D__SUBC__ -D__MSDOS__ -Dunsigned= -Dlong=int -Dshort=int -Dconst= -Ddouble=int -I ../../pdos/pdpclib -o world.i world.c
sccdos -S world.i
rm world.i
as86 -o world.o world.s
rm world.s
ld86 -N --oformat msdos-mz -o world.exe lib\crt1.o world.o lib\libscc1.a
