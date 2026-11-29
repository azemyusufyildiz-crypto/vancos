rem make sure you have an sccwinx.exe in your path before
rem you execute this (a backup of a working sccwin.exe)

del \winpath\sccwin.exe

rem We build the initial version with the "struct" version
rem of SubC, but you can use an C90 compiler if you prefer.
rem Struct is being used because of a desire for "stepping stones"
rem We don't use the library here. We use the library provided
rem by Struct. Which handles variable numbers of parameters
rem differently, and needs a matching library
pdmake -f makefile.scs


rem Now we switch to using this "windows" version of SubC
rem to rebuild itself. We don't use the SubC-provided C
rem library anymore because we are in a position to use
rem either the Microsoft-provided one or PDPCLIB.
copy scc.exe \winpath\sccwin.exe
pdmake -f makefile.msv

rem this new version won't be the same as the previous
rem version, because different compilers were used
rem to produce the actual executable

copy scc.exe \winpath\sccwin.exe
pdmake -f makefile.msv

rem this new version should be identical

fc /b \winpath\sccwin.exe scc.exe
