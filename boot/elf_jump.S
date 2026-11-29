/* AArch64 UEFI -> ELF girdi noktasi. x0 = entry, x1 = image base.
   ExitBootServices sonrasi cagrilir; geri donus yoktur. COFF uyumlu. */

.text
.global uefi_jump_to_elf
uefi_jump_to_elf:
    mov     x2, #0
    mov     x3, #0
    br      x0
