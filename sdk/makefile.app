# VancOs yerel uygulama sablonu (ELF64 AArch64, uzantisiz).
# Kullanim: make -f ../sdk/makefile.app APP=hello SRCS=hello.c
# Once ust dizinde build.sh calistirilmis olmali (pdpclib hazir).

ROOT=..
CC=clang
AS=as
APP ?= hello
SRCS ?= $(APP).c
OBJS=$(SRCS:.c=.o)

COPTS=-S -O2 -D__gnu_linux__ -D__USEBIVA__ -D__UNOPT__ -D__PDOS386__ \
    -D__PDOSGEN__ -D__ARMGEN__ -D__64BIT__ -D__ARM__ \
    -I$(ROOT)/pdpclib -I$(ROOT)/generic -I$(ROOT)/src \
    -fno-builtin -fno-stack-protector -fno-pie -ansi

all: $(APP)

$(APP): $(OBJS)
	ld -e __crt0 --emit-relocs -nostdlib -o $(APP) \
	    $(ROOT)/pdpclib/pgastart.o $(OBJS) $(ROOT)/pdpclib/pdplinux.a

.c.o:
	$(CC) $(COPTS) -o $*.s $<
	$(AS) -o $@ $*.s
	rm -f $*.s

clean:
	rm -f $(OBJS) $(APP) *.s
