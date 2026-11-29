rem assumes you have run pdosflop.bat already

del pdosdisk.img

rem goto bypass

call compmbr

:bypass
rem I haven't calculated whether 119259 is on the end of a cylinder
parted --boot mbr.com mkpart 0x80,0x0b,504,119259 pdosdisk.vhd
mkdosfs --boot pbootsec.com --sectors 119259 --offset 504 -F 16 -n "VancOs" pdosdisk.vhd
mcopy -i pdosdisk.vhd --offset 504 pload.com ::IO.SYS
mcopy -i pdosdisk.vhd --offset 504 pdos.exe ::VancOs.SYS
mcopy -i pdosdisk.vhd --offset 504 pcomm.exe ::COMMAND.EXE
