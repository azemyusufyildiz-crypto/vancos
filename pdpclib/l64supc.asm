; l64supc.asm - support code for C programs for x64 Linux
; For code compiled with the xcc compiler that follows the
; Microsoft Win64 calling convention
;
; This program written by Paul Edwards
; Released to the public domain

; syscall numbers can be found here:
; https://chromium.googlesource.com/chromiumos/docs/+/master/constants/syscalls.md



.code








; I think rcx will have env
; And it looks like we only need to save rbx, rcx, rdx, r8, r9, rsp
; plus return address
; And first location is reserved for return value
; (second is for return address)
public __setj
__setj:
mov [rcx + 8*2], rbx
mov [rcx + 8*3], rcx
mov [rcx + 8*4], rdx
mov [rcx + 8*5], r8
mov [rcx + 8*6], r9
mov [rcx + 8*7], rsp
mov [rcx + 8*8], rsi
mov [rcx + 8*9], rdi
mov [rcx + 8*10], r10
mov [rcx + 8*11], r11
mov [rcx + 8*12], r12
mov [rcx + 8*13], r13
mov [rcx + 8*14], r14
mov [rcx + 8*15], r15
mov [rcx + 8*16], rbp
mov rax, [rsp]
mov [rcx + 8*1], rax
; we only return int (eax), but since we're not preserving
; rax anyway (maybe we should?), may as well clear it.
xor rax,rax
ret




; I think rcx will have env
public __longj
__longj:
mov rax, [rcx + 8*7]
mov rsp, rax
mov rax, [rcx + 8*1]
mov [rsp], rax
mov rbx, [rcx + 8*2]
mov rdx, [rcx + 8*4]
mov r8, [rcx + 8*5]
mov r9, [rcx + 8*6]
mov rsi, [rcx + 8*8]
mov rdi, [rcx + 8*9]
mov r10, [rcx + 8*10]
mov r11, [rcx + 8*11]
mov r12, [rcx + 8*12]
mov r13, [rcx + 8*13]
mov r14, [rcx + 8*14]
mov r15, [rcx + 8*15]
mov rbp, [rcx + 8*16]
mov rax, [rcx]
mov rcx, [rcx + 8*3]
ret



; This function is useful for checking to see if the stack is
; 16-byte aligned. If it isn't, it will crash

public __chkalign
__chkalign:

; On entry, it won't be 16-byte aligned because of the call
; So this number is designed to compensate for that:
sub rsp, 56
;	movaps	%xmm6, 32(%rsp)
	movaps	32[rsp], xmm6
add rsp,56
ret



ifdef LINUX


; This is the new entry point. We simply capture
; the current status of the stack and pass it on
; to C code (linstart.c, not start.c) figure out
; the rest. However, it seems that the MSABI
; requires some stack to be available so that the
; 4 register parameters can be saved if required.
; Which seems to be what cc64 does unconditionally.
; Which means we wipe out the first 4 arguments
; (argv[x]) that were put on the stack. argc survives
; presumably because it is in the spot where the
; return address normally is. Bottom line is we
; need to subtract 48 bytes from the stack before
; things get clobbered.

extrn _start:proc

public ___pdpstart
___pdpstart:

; Stack is already 16-byte aligned on entry

mov rcx, rsp
sub rsp, 48
call _start
loop1:
  jmp loop1

; we shouldn't get here, but if we do, loop
; instead of doing something random




public __write
__write:

push rdi
push rsi
push rdx
push rdx

; function code 1 = write
mov rax, 1

; handle
xor rdi, rdi
mov edi, ecx
; data pointer
mov rsi, rdx
; length
xor rdx, rdx
mov edx, r8d

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret





; int ___ioctl(unsigned int fd, unsigned int cmd, unsigned long arg);

public __ioctl
__ioctl:

push rdi
push rsi
push rdx
push rdx

; function code 16 = ioctl
mov rax, 16

; handle
xor rdi, rdi
mov edi, ecx
; cmd
mov rsi, rdx
; arg
xor rdx, rdx
mov rdx, r8

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret




public __open
__open:

push rdi
push rsi
push rdx
push rdx

; function code 2 = open
mov rax, 2

; filename
mov rdi,rcx
; flag
xor rsi, rsi
mov esi, edx
; mode
xor rdx, rdx
mov edx, r8d

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret



public __read
__read:

push rdi
push rsi
push rdx
push rdx

; function code 0 = read
mov rax, 0

; handle
xor rdi, rdi
mov edi, ecx
; data pointer
mov rsi, rdx
; length
; Not sure if this is 32 bits or 64 bits
; cc64 will be using a 32-bit value. And may not
; be zeroing the high 32 bits. Linux may require
; a full clean 64-bit value
xor rdx, rdx
mov edx, r8d
;mov rdx, r8

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret



public __close
__close:

push rdi
push rdi

; function code 3 = close
mov rax, 3

; handle
xor rdi, rdi
mov edi, ecx

syscall

pop rdi
pop rdi

ret




public __seek
__seek:

push rdi
push rsi
push rdx
push rdx

; function code 8 = lseek
mov rax, 8

; handle
xor rdi, rdi
mov edi, ecx
; offset
mov rsi, rdx
; whence
xor rdx, rdx
mov edx, r8d

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret



public __exita
__exita:

; exit/terminate
mov rax, 60

mov rdi, rcx

syscall

; Shouldn't get here
loop2:
  jmp loop2

ret





public __rename
__rename:

push rdi
push rsi

; function code 82 = rename
mov rax, 82

; old file
mov rdi, rcx
; new file
mov rsi, rdx

syscall

pop rsi
pop rdi

ret




public __remove
__remove:

push rdi
push rdi

; function code 87 = unlink
mov rax, 87

; filename
mov rdi, rcx

syscall

pop rdi
pop rdi

ret



; rcx appears to be wiped out by the syscall
; so we preserve that. And we use the stack as the
; location of the time buffer. And after the syscall,
; we extract that data and put it into the pointer
; that we have preserved in rcx

public __time
__time:

push rdi
push rdi
push rcx
push rcx

; We indicate that the buffer is on the stack
mov rdi, rsp

; function code 201 = retrieve current time
mov rax, 201

syscall

; retrieve the time_t value
mov rax, [rsp]

; Restore rcx (first one is trash)
pop rcx
pop rcx

; Update the user-provided buffer
mov dword ptr [rcx], eax

pop rdi
pop rdi

ret





public __getpid
__getpid:

; function code 39 = getpid
mov rax, 39

syscall

ret





public __clone
__clone:

push rbp
mov rbp, rsp
push rdi
push rsi
push rdx
push r10
push r8

; function code 56 = clone
mov rax, 56

mov rdi, rcx
mov rsi, rdx
mov rdx, r8
mov r10, r9

mov r8, 48[rbp]

syscall

pop r8
pop r10
pop rdx
pop rsi
pop rdi
pop rbp

ret




public __waitid
__waitid:

push rbp
mov rbp, rsp
push rdi
push rsi
push rdx
push r10
push r8

; function code 247 = waitid
mov rax, 247

mov rdi, rcx
mov rsi, rdx
mov rdx, r8
mov r10, r9

mov r8, 48[rbp]

syscall

pop r8
pop r10
pop rdx
pop rsi
pop rdi
pop rbp

ret




public __execve
__execve:

push rdi
push rsi
push rdx
push rdx

; function code 59 = execve
mov rax, 59

; filename
mov rdi, rcx
; argv
mov rsi, rdx
; envp
mov rdx, r8

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret







; 7 parameters received, but only 6 used

public __mmap
__mmap:

push rbp
mov rbp, rsp
push rdi
push rsi
push rdx
push r10
push r8
push r9
push r9

; r9 pushed twice to keep stack 16-byte aligned


; function code 9 = mmap
mov rax, 9

mov rdi, rcx
mov rsi, rdx
mov rdx, r8
mov r10, r9

mov r8, 48[rbp]
mov r9, 56[rbp]

syscall

pop r9
pop r9
pop r8
pop r10
pop rdx
pop rsi
pop rdi
pop rbp

ret





public __munmap
__munmap:

push rdi
push rsi

; function code 11 = munmap
mov rax, 11

; addr
mov rdi, rcx
; len
mov rsi, rdx

syscall

pop rsi
pop rdi

ret



; mremap is 25





public __chdir
__chdir:

push rdi
push rdi

; function code 80 = chdir
mov rax, 80

; filename (directory name)
mov rdi, rcx

syscall

pop rdi
pop rdi

ret





public __rmdir
__rmdir:

push rdi
push rdi

; function code 84 = rmdir
mov rax, 84

; pathname
mov rdi, rcx

syscall

pop rdi
pop rdi

ret






public ___mkdir
___mkdir:
public __mkdir
__mkdir:

push rdi
push rsi

; function code 83 = mkdir
mov rax, 83

; pathname
mov rdi, rcx
; mode
mov rsi, rdx

syscall

pop rsi
pop rdi

ret





public __getdents
__getdents:

push rdi
push rsi
push rdx
push rdx

; function code 78 = getdents
mov rax, 78

; file descriptor
xor rdi, rdi
mov edi, ecx
; dirent
mov rsi, rdx
; count
xor rdx, rdx
mov edx, r8d

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret


;char* __getcwd(char *buf, size_t len)

public __getcwd
__getcwd:

push rdi
push rsi
push rdx
push rdx

; function code 79 = getcwd
mov     rax, 79

; buf
mov rdi,rcx
; size
xor rsi, rsi
mov esi, edx

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret



public __mprotect
__mprotect:

push rdi
push rsi
push rdx
push rdx

; function code 10 = mprotect
mov rax, 10

; start
mov rdi, rcx
; len
mov rsi, rdx
; prot
mov rdx, r8

syscall

pop rdx
pop rdx
pop rsi
pop rdi

ret


; LINUX
endif






.data

public _fltused
align 4
_fltused dd ?



end
