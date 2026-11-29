# Makefile for Turbo C++ 1.00 for MSDOS

MSGDIR=..\..\msgapi
COPTS=-O2
#COPTS=-v

.c.obj:
  tcc $(COPTS) -w -ml -c -DMSDOS -DHASCORE1 -DUSE_MSGAPI \
      -DNODOSSWAP -I$(MSGDIR) $<

.asm.obj:
  tasm /mx /DMODL=large $*.asm

objs=areas.obj    \
     bmg.obj      \
     config.obj   \
     control.obj  \
     date.obj     \
     dialogs.obj  \
     dirute.obj   \
     dlgbox.obj   \
     dosasm.obj   \
     dosmisc.obj  \
     fido.obj     \
     getopts.obj  \
     help.obj     \
     helpcmp.obj  \
     helpinfo.obj \
     ibmscrn.obj  \
     init.obj     \
     keycode.obj  \
     list.obj     \
     maintmsg.obj \
     makemsgn.obj \
     memextra.obj \
     menu.obj     \
     misc.obj     \
     mnu.obj      \
     mouse4.obj   \
     msg.obj      \
     msged.obj    \
     mxbt.obj     \
     normalc.obj  \
     nshow.obj    \
     quick.obj    \
     quote.obj    \
     readmail.obj \
     screen.obj   \
     strextra.obj \
     system.obj   \
     template.obj \
     textfile.obj \
     userlist.obj \
     vio.obj      \
     vsev.obj     \
     vsevops.obj  \
     win.obj      \
     wrap.obj

msged.exe: $(objs)
  tcc $(COPTS) -ml -emsged.exe *.obj $(MSGDIR)\msgapit.lib
