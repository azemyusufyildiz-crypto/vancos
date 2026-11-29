/*
 * kernel/x64/efi_main.c -- x86_64 UEFI ELF yükleyici (ikiz B).
 *
 * Paylaşılan boot/efi_main.c akışını kullanır; farklar: hedef makine
 * EM_X86_64 (62) ve ESP'deki uzantısız ELF dosyası \kernel'dur.
 * UEFI x86_64 Win64 (ms_abi) çağrı kuralıyla derlenir.
 */

#define UCA_ELF_MACHINE 62
#define UCA_BOOT_FILE   u"\\kernel"

#include "../../boot/efi_main.c"
