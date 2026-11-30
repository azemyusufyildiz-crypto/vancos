/* x86_64 ring3 gecisi ve syscall giris/return.
   GDT: 0x08 kernel code, 0x10 kernel data, 0x28 user data, 0x30 user code. */

.code64
.section .text

/* void enter_user(unsigned long entry, unsigned long rsp) */
.global enter_user
.type enter_user, @function
enter_user:
    cli
    /* IRETQ icin sahte kesme cercevesi kernel yigininda kurulur. */
    pushq $0x2B                 /* user SS (RPL=3) */
    pushq %rsi                  /* user RSP */
    pushfq
    orq $0x200, (%rsp)          /* IF=1: TSS + IDT kurulu, kesmeler acik */
    popq %rax
    pushq %rax                  /* RFLAGS */
    pushq $0x33                 /* user CS (RPL=3) */
    pushq %rdi                  /* RIP */
    /* IRETQ DS/ES/FS/GS'i geri yuklemez; elle user segmentleri kur. */
    mov $0x2B, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    iretq
.size enter_user, . - enter_user

/* syscall girisi: C tarafinda long sys_dispatch(a1,a2,a3,a4,nr) cagrilir.
   SysV: rdi,rsi,rdx,rcx,r8,r9. syscall 4. argumani r10'da birakir. */
.global syscall_entry
.type syscall_entry, @function
syscall_entry:
    /* SYSCALL yazmaçlari C cagrisinda clobber olur; once bellegue kaydet. */
    movq %rax, sys_nr(%rip)
    movq %rcx, sys_rip(%rip)
    movq %r11, sys_rfl(%rip)
    movq %rdi, sys_a1(%rip)
    movq %rsi, sys_a2(%rip)
    movq %rdx, sys_a3(%rip)
    movq %r10, sys_a4(%rip)

    /* C'ye CAGIRMADAN once kernel yiginina gec: aksi halde call'in geri
       donus adresi ve C prologue kullanici yigininin uzerine yazar. */
    movq %rsp, current_user_rsp(%rip)
    movq current_kernel_top(%rip), %rsp

    movq sys_nr(%rip), %rax
    movq sys_rip(%rip), %rcx
    movq sys_rfl(%rip), %r11
    movq sys_a1(%rip), %rdi
    movq sys_a2(%rip), %rsi
    movq sys_a3(%rip), %rdx
    movq sys_a4(%rip), %r10
    pushq %r11                  /* user RFLAGS */
    pushq %rcx                  /* user RIP */
    pushq %rax                  /* syscall numarasi */

    mov $0x20, %ax              /* kernel data */
    mov %ax, %ds
    mov %ax, %es

    movq %r10, %rcx             /* 4. arguman */
    movq (%rsp), %r8            /* nr -> 5. arguman */
    call sys_dispatch

    addq $8, %rsp               /* syscall numarasini at */
    popq %rcx                   /* user RIP */
    popq %r11                   /* user RFLAGS */

    /* Segment yazmaçlarini AX ile yuklerken syscall donus degerini koru. */
    pushq %rax
    mov $0x2B, %ax              /* user data (RPL=3) */
    mov %ax, %ds
    mov %ax, %es
    popq %rax

    movq current_user_rsp(%rip), %rsp
    sysretq
.size syscall_entry, . - syscall_entry

/* AP'ye ozel syscall girisi: BSP'nin global current/surec durumuna dokunmaz.
   Yalnizca AP'ye ait yigin ve yazmac yuvaylarini kullanir. */
.global ap_syscall_entry
.type ap_syscall_entry, @function
ap_syscall_entry:
    movq %rax, ap_sys_nr(%rip)
    movq %rcx, ap_sys_rip(%rip)
    movq %r11, ap_sys_rfl(%rip)
    movq %rdi, ap_sys_a1(%rip)
    movq %rsi, ap_sys_a2(%rip)
    movq %rdx, ap_sys_a3(%rip)
    movq %r10, ap_sys_a4(%rip)

    movq %rsp, ap_user_rsp(%rip)
    movq ap_kernel_top(%rip), %rsp

    movq ap_sys_nr(%rip), %rax
    movq ap_sys_rip(%rip), %rcx
    movq ap_sys_rfl(%rip), %r11
    movq ap_sys_a1(%rip), %rdi
    movq ap_sys_a2(%rip), %rsi
    movq ap_sys_a3(%rip), %rdx
    movq ap_sys_a4(%rip), %r10
    pushq %r11
    pushq %rcx
    pushq %rax

    mov $0x20, %ax
    mov %ax, %ds
    mov %ax, %es

    movq %r10, %rcx
    movq (%rsp), %r8
    call ap_sys_dispatch

    addq $8, %rsp
    popq %rcx
    popq %r11
    pushq %rax
    mov $0x2B, %ax
    mov %ax, %ds
    mov %ax, %es
    popq %rax

    movq ap_user_rsp(%rip), %rsp
    sysretq
.size ap_syscall_entry, . - ap_syscall_entry

/* void sched_iret(unsigned long *frame): scheduler'in sectigi cerceveye
   geri doner (C'ye donmez). Cerceve duzeni idt.S ile ayni. */
.global sched_iret
.type sched_iret, @function
sched_iret:
    movq %rdi, %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    /* 15 pop sonrasi: f[15]=yer tutucu, f[16]=yer tutucu, f[17]=vektor,
       f[18]=hata kodu. RIP f[19] = +32. */
    addq $32, %rsp
    iretq
.size sched_iret, . - sched_iret

.section .bss
.align 16
.global user_rsp_save
user_rsp_save:
    .skip 8
.global current_user_rsp
current_user_rsp:
    .skip 8
.global current_kernel_top
current_kernel_top:
    .skip 8
.global sys_nr
sys_nr:
    .skip 8
.global sys_rip
sys_rip:
    .skip 8
.global sys_rfl
sys_rfl:
    .skip 8
.global sys_a1
sys_a1:
    .skip 8
.global sys_a2
sys_a2:
    .skip 8
.global sys_a3
sys_a3:
    .skip 8
.global sys_a4
sys_a4:
    .skip 8
.global ap_kernel_top
ap_kernel_top:
    .skip 8
.global ap_user_rsp
ap_user_rsp:
    .skip 8
ap_sys_nr:
    .skip 8
ap_sys_rip:
    .skip 8
ap_sys_rfl:
    .skip 8
ap_sys_a1:
    .skip 8
ap_sys_a2:
    .skip 8
ap_sys_a3:
    .skip 8
ap_sys_a4:
    .skip 8
.align 4096
syscall_stack_bottom:
    .skip 16384
.global syscall_stack_top
syscall_stack_top:

/* 64-bit TSS: ring3'ten kesme gelince CPU RSP0'dan kernel yiginina gecer.
   Duzen: res0(4), rsp0/1/2(24), res1(8), ist1..7(56), res2(8), res3+iomap(4). */
.align 16
.global tss
tss:
    .skip 0x68
.global tss_end
tss_end:

/* AP'nin kendi TSS'i: ring3 -> ring0 kesme gecisinde kullanilir. */
.align 16
.global ap_tss
ap_tss:
    .skip 0x68
.global ap_tss_end
ap_tss_end:
