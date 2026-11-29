@echo off

rem Use this for manual startup


pushd %VancOs%
if exist one.at.a.time goto chk1
copy nul one.at.a.time
popd
goto chk2
:chk1
popd
goto exit
:chk2


SET HERCULES_RC=%VancOs%/auto_ipl.rc

rem Use this for automatic startup
rem SET HERCULES_RC=%VancOs%/auto_ipl.rc

if %1.==. goto bypass
SET HERCULES_RC=%VancOs%/%1.rc

:bypass

SET HERCULES_CNF=%VancOs%/VancOs.cnf

pushd %VancOs%
hercules >hercules.log

del one.at.a.time
popd

:exit
