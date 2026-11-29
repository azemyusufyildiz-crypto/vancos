# Makefile for OS/2, using Watcom, and no MSGAPI support

#COPTS=-oneatx
#COPTS=-d2

.c.obj:
  wcl386 $(COPTS) -wx -c -DOS2 $<

objs=areas.obj    \
     bmg.obj      \
     config.obj   \
     control.obj  \
     date.obj     \
     dialogs.obj  \
     dirute.obj   \
     dlgbox.obj   \
     fido.obj     \
     getopts.obj  \
     help.obj     \
     init.obj     \
     list.obj     \
     maintmsg.obj \
     makemsgn.obj \
     menu.obj     \
     misc.obj     \
     mnu.obj      \
     msged.obj    \
     mxbt.obj     \
     normalc.obj  \
     nshow.obj    \
     os2scr.obj   \
     quote.obj    \
     readmail.obj \
     screen.obj   \
     strextra.obj \
     system.obj   \
     template.obj \
     textfile.obj \
     userlist.obj \
     vsev.obj     \
     vsevops.obj  \
     win.obj      \
     wrap.obj

all: msgedp.exe helpcmpp.exe helpinfp.exe keycodep.exe

msgedp.exe: $(objs)
  wcl386 $(COPTS) -fe=msgedp.exe $(objs)

helpcmpp.exe: helpcmp.obj
  wcl386 -fe=helpcmpp.exe helpcmp.obj

helpinfp.exe: helpinfo.obj
  wcl386 -fe=helpinfp.exe helpinfo.obj

keycodep.exe: keycode.obj
  wcl386 -fe=keycodep.exe keycode.obj
