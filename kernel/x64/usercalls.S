/* Kullanicinin libc'siz syscall katmani. C ABI'si geregi caller-saved
   yazmaçlar (RDI/RSI/RDX/RAX/RCX/R11) serbestçe bozulabilir; C derleyicisi
   bir fonksiyon cagrisindan sonra bunlarin korunacagini varsaymaz. */

.code64
.text

.global u_write
.type u_write, @function
u_write:
    /* RDI=fd, RSI=buf, RDX=len (C ABI) */
    movl $1, %eax
    syscall
    ret
.size u_write, . - u_write

.global u_getpid
.type u_getpid, @function
u_getpid:
    movl $3, %eax
    syscall
    ret
.size u_getpid, . - u_getpid

.global u_gettick
.type u_gettick, @function
u_gettick:
    movl $4, %eax
    syscall
    ret
.size u_gettick, . - u_gettick

.global u_brk
.type u_brk, @function
u_brk:
    /* RDI=yeni sinir (0 = mevcut siniri sorgula) */
    movl $5, %eax
    syscall
    ret
.size u_brk, . - u_brk

.global u_exit
.type u_exit, @function
u_exit:
    /* RDI=cikis kodu */
    movl $60, %eax
    syscall
1:
    hlt
    jmp 1b
.size u_exit, . - u_exit

/* fork/wait icin 15 GPR'yi cerceve duzeninde kaydet:
   f[0]=r15 ... f[14]=rax (sched_iret pop sirasi). */
.section .data
.align 16
.global fork_regs
fork_regs:
    .skip 120

.text
.macro save_gprs
    movq %r15, fork_regs+0(%rip)
    movq %r14, fork_regs+8(%rip)
    movq %r13, fork_regs+16(%rip)
    movq %r12, fork_regs+24(%rip)
    movq %r11, fork_regs+32(%rip)
    movq %r10, fork_regs+40(%rip)
    movq %r9,  fork_regs+48(%rip)
    movq %r8,  fork_regs+56(%rip)
    movq %rbp, fork_regs+64(%rip)
    movq %rdi, fork_regs+72(%rip)
    movq %rsi, fork_regs+80(%rip)
    movq %rdx, fork_regs+88(%rip)
    movq %rcx, fork_regs+96(%rip)
    movq %rbx, fork_regs+104(%rip)
    movq %rax, fork_regs+112(%rip)
.endm

.global u_fork
.type u_fork, @function
u_fork:
    save_gprs
    leaq fork_regs(%rip), %r10   /* 4. argUMAN */
    movl $6, %eax
    syscall
    ret
.size u_fork, . - u_fork

.global u_wait
.type u_wait, @function
u_wait:
    /* RDI=pid; RSI=register cercevesi */
    save_gprs
    leaq fork_regs(%rip), %rsi
    movl $8, %eax
    syscall
    ret
.size u_wait, . - u_wait

.global u_exec
.type u_exec, @function
u_exec:
    /* RDI=name, RSI=len */
    movl $7, %eax
    syscall
    ret
.size u_exec, . - u_exec

.global u_open
.type u_open, @function
u_open:
    /* RDI=name, RSI=len, RDX=flags (0) */
    movl $9, %eax
    syscall
    ret
.size u_open, . - u_open

.global u_read
.type u_read, @function
u_read:
    /* RDI=fd, RSI=buf, RDX=len */
    movl $10, %eax
    syscall
    ret
.size u_read, . - u_read

.global u_close
.type u_close, @function
u_close:
    /* RDI=fd */
    movl $11, %eax
    syscall
    ret
.size u_close, . - u_close

.global u_lseek
.type u_lseek, @function
u_lseek:
    /* RDI=fd, RSI=off, RDX=whence (0) */
    movl $12, %eax
    syscall
    ret
.size u_lseek, . - u_lseek

.global u_create
.type u_create, @function
u_create:
    /* RDI=name, RSI=len, RDX=flags (0) -> yeni FAT16 dosyasi */
    movl $13, %eax
    syscall
    ret
.size u_create, . - u_create

.global u_screen_write
.type u_screen_write, @function
u_screen_write:
    /* RDI=buf, RSI=len */
    movl $14, %eax
    syscall
    ret
.size u_screen_write, . - u_screen_write

.global u_screen_clear
.type u_screen_clear, @function
u_screen_clear:
    movl $15, %eax
    syscall
    ret
.size u_screen_clear, . - u_screen_clear

.global u_screen_color
.type u_screen_color, @function
u_screen_color:
    /* RDI=VGA attr, örn. 0x1F */
    movl $16, %eax
    syscall
    ret
.size u_screen_color, . - u_screen_color

.global u_beep
.type u_beep, @function
u_beep:
    /* RDI=freq Hz, RSI=ms */
    movl $17, %eax
    syscall
    ret
.size u_beep, . - u_beep

.global u_mouse_read
.type u_mouse_read, @function
u_mouse_read:
    /* RDI=4 baytlik buffer (buttons,x,y,valid) */
    movl $18, %eax
    syscall
    ret
.size u_mouse_read, . - u_mouse_read

.global u_mkdir
.type u_mkdir, @function
u_mkdir:
    /* RDI=name, RSI=len */
    xorl %edx, %edx
    movl $19, %eax
    syscall
    ret
.size u_mkdir, . - u_mkdir

.global u_unlink
.type u_unlink, @function
u_unlink:
    xorl %edx, %edx
    movl $20, %eax
    syscall
    ret
.size u_unlink, . - u_unlink

.global u_rmdir
.type u_rmdir, @function
u_rmdir:
    xorl %edx, %edx
    movl $21, %eax
    syscall
    ret
.size u_rmdir, . - u_rmdir

.global u_defrag
.type u_defrag, @function
u_defrag:
    xorl %edx, %edx
    movl $22, %eax
    syscall
    ret
.size u_defrag, . - u_defrag

.global u_socket
.type u_socket, @function
u_socket:
    /* RDI=domain(2), RSI=type(1), RDX=protocol(0) */
    movl $29, %eax
    syscall
    ret
.size u_socket, . - u_socket

.global u_connect
.type u_connect, @function
u_connect:
    /* RDI=fd, RSI=sockaddr, RDX=len */
    movl $30, %eax
    syscall
    ret
.size u_connect, . - u_connect

.global u_send
.type u_send, @function
u_send:
    /* RDI=fd, RSI=buf, RDX=len, RCX=flags -> syscall 4. arg R10 */
    movq %rcx, %r10
    movl $31, %eax
    syscall
    ret
.size u_send, . - u_send

.global u_recv
.type u_recv, @function
u_recv:
    movq %rcx, %r10
    movl $32, %eax
    syscall
    ret
.size u_recv, . - u_recv
