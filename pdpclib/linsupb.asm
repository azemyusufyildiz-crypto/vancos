; linsupb.asm - support code for C programs for Linux
; MASM syntax
;
; This program written by Paul Edwards
; Released to the public domain

; syscall numbers can be found here:

; https://chromium.googlesource.com/chromiumos/docs/+/master/constants/syscalls.md


.386
.model flat, c

.code


extrn __start:proc


; We can use this as the entry point rather than _start(),
; to take note of the stack pointer at entry, for potential
; use by __start()

public __pdpent
__pdpent proc
mov ebp, esp
push ebp
call __start

; Not expected to return, but better to loop than do random things
loop5:
    jmp loop5

__pdpent endp


public __setj
__setj proc
mov eax, [esp + 4]
push ebx
mov ebx, esp
mov [eax + 20],ebx ; esp

mov ebx, ebp
mov [eax + 24], ebx

mov [eax + 4], ecx 
mov [eax + 8], edx
mov [eax + 12], edi
mov [eax + 16], esi

mov ebx, [esp + 4]     ; return address
mov [eax + 28], ebx    ; return address

pop ebx
mov [eax + 0], ebx
mov eax, 0

ret

__setj endp



public __longj
__longj proc
mov eax, [esp + 4] 
mov [eax + 20], ebp
mov esp, ebp

pop ebx            ; position of old ebx
pop ebx            ; position of old return address

mov ebx, [eax + 28]  ; return address
push ebx

mov ebx, [eax + 24]
mov ebp, ebx

mov ebx, [eax + 0]
mov ecx, [eax + 4]
mov edx, [eax + 8]
mov edi, [eax + 12]
mov esi, [eax + 16]

mov eax, [eax + 60]    ; return value

ret

__longj endp



public __write
__write proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx

; function code 4 = write
mov eax, 4
; handle
mov ebx, [ebp + 8]
; data pointer
mov ecx, [ebp + 12]
; length
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__write endp



public __read
__read proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx

; function code 3 = read
mov eax, 3
; handle
mov ebx, [ebp + 8]
; data pointer
mov ecx, [ebp + 12]
; length
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__read endp



public __open
__open proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx

; function code 5 = open
mov eax, 5
; filename
mov ebx, [ebp + 8]
; flag
mov ecx, [ebp + 12]
; mode
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__open endp


public __seek
__seek proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx

; function code 19 = lseek
mov eax, 19
; handle
mov ebx, [ebp + 8]
; offset
mov ecx, [ebp + 12]
; whence
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__seek endp



public __rename
__rename proc
push ebp
mov ebp, esp
push ebx
push ecx

; function code 38 = rename
mov eax, 38
; old file
mov ebx, [ebp + 8]
; new file
mov ecx, [ebp + 12]
int 80h
pop ecx
pop ebx
pop ebp
ret

__rename endp



public __remove
__remove proc
push ebp
mov ebp, esp
push ebx
; function code 10 = unlink
mov eax, 10
; filename
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__remove endp



public __close
__close proc
push ebp
mov ebp, esp
push ebx
; function code 6 = close
mov eax, 6
; handle
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__close endp



public __exita
__exita proc
; exit/terminate
push ebp
mov ebp, esp
push ebx
mov ebx, [ebp + 8]
mov eax, 1
int 80h
pop ebx
pop ebp
ret

__exita endp



public __time
__time proc
push ebp
mov ebp, esp
push ebx
; function code 13 = retrieve current time
mov eax, 13
; pointer to time_t
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__time endp



public __ioctl
__ioctl proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
; function code 54 = ioctl
mov eax, 54
; file descriptor
mov ebx, [ebp + 8]
; command
mov ecx, [ebp + 12]
; parameter
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__ioctl endp



public __getpid
__getpid proc
push ebp
mov ebp, esp
; function code 20 = getpid
mov eax, 20
; no parameters
int 80h
pop ebp
ret

__getpid endp



public __chdir
__chdir proc
push ebp
mov ebp, esp
push ebx
; function code 12 = chdir
mov eax, 12
; filename (directory name)
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__chdir endp



public __rmdir
__rmdir proc
push ebp
mov ebp, esp
push ebx
; function code 40 = rmdir
mov eax, 40
; pathname
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__rmdir endp



public __mkdir
__mkdir proc
push ebp
mov ebp, esp
push ebx
push ecx
; function code 39 = mkdir
mov eax, 39
; pathname
mov ebx, [ebp + 8]
; mode
mov ecx, [ebp + 12]
int 80h
pop ecx
pop ebx
pop ebp
ret

__mkdir endp


public __getdents
__getdents proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
; function code 141 = getdents
mov eax, 141
; file descriptor
mov ebx, [ebp + 8]
; dirent
mov ecx, [ebp + 12]
; count
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__getdents endp



;char* __getcwd(char *buf, size_t len)

public __getcwd
__getcwd proc
push ebp
mov ebp, esp
push ebx
push ecx
; function code 183 = getcwd
mov eax, 183
; char *buf
mov ebx, [ebp + 8]
; size_t size
mov ecx, [ebp + 12]
int 80h
pop ecx
pop ebx
pop ebp
ret

__getcwd endp



public __mprotect
__mprotect proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
; function code 125 = mprotect
mov eax, 125
; start
mov ebx, [ebp + 8]
; len
mov ecx, [ebp + 12]
; prot
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__mprotect endp



public __mmap
__mmap proc
push ebp
mov ebp, esp
push ebx
; function code 90 = mmap
mov eax, 90
; struct
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__mmap endp



public __munmap
__munmap proc
push ebp
mov ebp, esp
push ebx
push ecx
; function code 91 = munmap
mov eax, 91
; addr
mov ebx, [ebp + 8]
; len
mov ecx, [ebp + 12]
int 80h
pop ecx
pop ebx
pop ebp
ret

__munmap endp


public __mremap
__mremap proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
push esi
push edi
; function code 163 = mremap
mov eax, 163
; addr
mov ebx, [ebp + 8]
; old_len
mov ecx, [ebp + 12]
; new_len
mov edx, [ebp + 16]
; flags
mov esi, [ebp + 20]
; new_addr
mov edi, [ebp + 24]
int 80h
pop edi
pop esi
pop edx
pop ecx
pop ebx
pop ebp
ret

__mremap endp



public __fork
__fork proc
; function code 2 = fork
mov eax, 2
int 80h
ret

__fork endp



public __clone
__clone proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
push esi
push edi
; function code 120 = clone
mov eax, 120
; flags
mov ebx, [ebp + 8]
; child stack ptr
mov ecx, [ebp + 12]
; *ptid
mov edx, [ebp + 16]
; *ctid
mov esi, [ebp + 20]
; *regs
mov edi, [ebp + 24]
int 80h
pop edi
pop esi
pop edx
pop ecx
pop ebx
pop ebp
ret

__clone endp



public __execve
__execve proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx

; function code 11 = execve
mov eax, 11
; path
mov ebx, [ebp + 8]
; argv
mov ecx, [ebp + 12]
; envp
mov edx, [ebp + 16]
int 80h
pop edx
pop ecx
pop ebx
pop ebp
ret

__execve endp



public __waitid
__waitid proc
push ebp
mov ebp, esp
push ebx
push ecx
push edx
push esi
push edi
; function code 284 = waitid
mov eax, 284
; which
mov ebx, [ebp + 8]
; pid_t
mov ecx, [ebp + 12]
; siginfo *
mov edx, [ebp + 16]
; options
mov esi, [ebp + 20]
; struct rusage
mov edi, [ebp + 24]
int 80h
pop edi
pop esi
pop edx
pop ecx
pop ebx
pop ebp
ret

__waitid endp



; You need to provide a buffer that is apparently 6 * 65 bytes
; in size minimum, because there are 6 strings, each with a
; fixed 65 bytes reserved

public __uname
__uname proc
push ebp
mov ebp, esp
push ebx
; function code 122 = uname
mov eax, 122
; addr
mov ebx, [ebp + 8]
int 80h
pop ebx
pop ebp
ret

__uname endp



public __switch

; From SubC, for SubC, then modified for intel syntax
; internal switch(expr) routine
; %esi = switch table, %eax = expr

__switch proc
	push	esi
	mov	esi,edx
	mov	ebx,eax
	cld
	lodsd
	mov	ecx,eax
next:
        lodsd
	mov	edx,eax
	lodsd
	cmp	ebx,edx
	jnz	no
	pop	esi
	jmp	eax
no:
	loop	next
	lodsd
	pop	esi
	jmp	eax

__switch endp



; Note that there is a C version of these routines
; available at pdas\src\int64sup.c which could
; potentially be used instead

; Note that the push and pop of ecx appears to
; be unnecessary but harmless. It was originally
; missing, but adding it didn't help

udivmodsi3:

    push    ebp
    
    mov     ebp,    esp
    sub     esp,    40
    
    push    edi
    push    esi
    push    ebx
    push    ecx
    
    mov     eax,    dword ptr [ebp + 8]
    mov     dword ptr [ebp - 32],   eax
    
    mov     eax,    dword ptr [ebp + 12]
    mov     dword ptr [ebp - 28],   eax
    
    mov     eax,    dword ptr [ebp + 16]
    mov     dword ptr [ebp - 40],   eax
    
    mov     eax,    dword ptr [ebp + 20]
    mov     dword ptr [ebp - 36],   eax
    
    mov     dword ptr [ebp - 16],   1
    mov     dword ptr [ebp - 12],   0
    
    mov     dword ptr [ebp - 24],   0
    mov     dword ptr [ebp - 20],   0
    
    jmp     L2

L3:

    mov     eax,    dword ptr [ebp - 40]
    mov     edx,    dword ptr [ebp - 36]
    
    shld    edx,    eax,    1
    add     eax,    eax
    
    mov     dword ptr [ebp - 40],   eax
    mov     dword ptr [ebp - 36],   edx
    
    mov     eax,    dword ptr [ebp - 16]
    mov     edx,    dword ptr [ebp - 12]
    
    shld    edx,    eax,    1
    add     eax,    eax
    
    mov     dword ptr [ebp - 16],   eax
    mov     dword ptr [ebp - 12],   edx

L2:

    mov     eax,    dword ptr [ebp - 40]
    mov     edx,    dword ptr [ebp - 36]
    
    test    edx,    edx
    jns     L3
    
    jmp     L4

L6:

    mov     eax,    dword ptr [ebp - 32]
    mov     edx,    dword ptr [ebp - 28]
    
    cmp     eax,    dword ptr [ebp - 40]
    mov     eax,    edx
    sbb     eax,    dword ptr [ebp - 36]
    jc      L5
    
    mov     eax,    dword ptr [ebp - 40]
    mov     edx,    dword ptr [ebp - 36]
    
    sub     dword ptr [ebp - 32],   eax
    sbb     dword ptr [ebp - 28],   edx
    
    mov     eax,    dword ptr [ebp - 16]
    mov     edx,    dword ptr [ebp - 12]
    
    add     dword ptr [ebp - 24],   eax
    adc     dword ptr [ebp - 20],   edx

L5:

    mov     eax,    dword ptr [ebp - 16]
    mov     edx,    dword ptr [ebp - 12]
    
    shrd    eax,    edx,    1
    shr     edx,    1
    
    mov     dword ptr [ebp - 16],   eax
    mov     dword ptr [ebp - 12],   edx
    
    mov     eax,    dword ptr [ebp - 40]
    mov     edx,    dword ptr [ebp - 36]
    
    shrd    eax,    edx,    1
    shr     edx,    1
    
    mov     dword ptr [ebp - 40],   eax
    mov     dword ptr [ebp - 36],   edx

L4:

    mov     eax,    dword ptr [ebp - 16]
    xor     ah,     0
    mov     ecx,    eax
    
    mov     eax,    dword ptr [ebp - 12]
    xor     ah,     0
    mov     ebx,    eax
    
    mov     eax,    ebx
    or      eax,    ecx
    
    test    eax,    eax
    jne     L6
    
    cmp     dword ptr [ebp + 24],   0
    je      L7
    
    mov     eax,    dword ptr [ebp - 32]
    mov     edx,    dword ptr [ebp - 28]
    
    jmp     L8

L7:

    mov     eax,    dword ptr [ebp - 24]
    mov     edx,    dword ptr [ebp - 20]

L8:

    pop     ecx
    pop     ebx
    pop     esi
    pop     edi
    
    add     esp,    40
    pop     ebp
    
    ret


public __umoddi3
__umoddi3 proc

    push    ebp
    mov     ebp,    esp
    
    push    dword ptr 1
    push    dword ptr [ebp + 20]
    push    dword ptr [ebp + 16]
    push    dword ptr [ebp + 12]
    push    dword ptr [ebp + 8]

    call    udivmodsi3
    add     esp,    20
   
    pop     ebp
    ret

__umoddi3 endp



public __udivdi3
__udivdi3 proc

    push    ebp
    mov     ebp,    esp

    push    dword ptr 0
    push    dword ptr [ebp + 20]
    push    dword ptr [ebp + 16]
    push    dword ptr [ebp + 12]
    push    dword ptr [ebp + 8]

    call    udivmodsi3
    add     esp,    20

    pop     ebp
    ret

__udivdi3 endp



public __moddi3
__moddi3 proc

    push    ebp
    mov     ebp,    esp
    
    push    dword ptr 1
    push    dword ptr [ebp + 20]
    push    dword ptr [ebp + 16]
    push    dword ptr [ebp + 12]
    push    dword ptr [ebp + 8]

    call    udivmodsi3
    add     esp,    20
   
    pop     ebp
    ret

__moddi3 endp



; bottom of stack has original number as 32:32, e.g. 50
; top of stack has number to divide by as 32:32, e.g. 10
; result, e.g. 5, should be in edx:eax
public __divdi3
__divdi3 proc

    push    ebp
    mov     ebp,    esp

    push    dword ptr 0
    push    dword ptr [ebp + 20]
    push    dword ptr [ebp + 16]
    push    dword ptr [ebp + 12]
    push    dword ptr [ebp + 8]

    call    udivmodsi3
    add     esp,    20

    pop     ebp
    ret

__divdi3 endp

end
