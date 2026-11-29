rem wasmr -zq -zcm -Dmemodel=tiny pbootsec.asm
rem rem tasm requires 2 passes to generate the desired near jump
rem rem for first instruction
rem rem tasm -m2 -Dmemodel=tiny pbootsec.asm
rem tlink -t -x pbootsec,pbootsec.com,,,

rem rem masm 5.1 doesn't have tiny
rem masm -c -Mx -DOLDM -DMSC pbootsec.asm ,,,,
rem link pbootsec.obj,pbootsec.tmp,,,,
rem exe2bin pbootsec.tmp pbootsec.com

rem rem this is masm 6.0 with a target of MSC 6.0
rem ml -nologo -c -Dmemodel=tiny -DMSC -DMSC6 pbootsec.asm ,,,,
rem link pbootsec.obj,pbootsec.tmp,,,,
rem exe2bin pbootsec.tmp pbootsec.com

rem wasm -zq -zcm -Dmemodel=tiny pbootsec.asm
rem wlink File pbootsec.obj Name pbootsec.com Form dos com Option quiet

rem as86 -DMSC -Dmemodel=tiny -o pbootsec.o pbootsec.asm
as86 -Dmemodel=tiny -o pbootsec.o pbootsec.asm
ld86 -o pbootsec.com --oformat msdos pbootsec.o

rem ml -c -Dmemodel=tiny pbootsec.asm
rem wlink File pbootsec.obj Name pbootsec.com Form dos com Option quiet
