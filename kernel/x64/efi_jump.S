/* x64 UEFI -> ELF64 girdi noktasi. Win64 ABI: RCX=entry, RDX=image base,
   R8=GOP framebuffer bilgisi. R8 SysV'de de korunur; cekirdek girisi
   uefi_kernel_start bu isareciye gore framebuffer'ı eşler. Geri donus yok. */

.text
.globl uefi_jump_to_elf
uefi_jump_to_elf:
    movq    %rcx, %r10          /* entry (RAX marker icin kullanilamaz) */
    movl    $0x5543424F, %eax   /* 'UCBO': cekirdek boot.S UEFI yolunu secer */
    xorl    %edi, %edi          /* SysV argc = 0 */
    xorl    %esi, %esi          /* SysV argv = NULL */
    andq    $-16, %rsp          /* 16-byte hizalama */
    subq    $8, %rsp            /* SysV callee girisi: RSP % 16 == 8 */
    jmp     *%r10
