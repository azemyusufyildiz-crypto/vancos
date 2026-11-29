sccdos -S world.c
s86 -o world.o world.s
del world.s
sld -s -o world.exe -L lib lib\crt0.o world.o -lscc
