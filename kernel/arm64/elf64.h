#ifndef VANCOS_ARM64_ELF64_H
#define VANCOS_ARM64_ELF64_H
#include "trap.h"
/* Minimal ELF64 loader (EXPERIMENTAL). Static ET_EXEC AArch64 only, no
 * interpreter, no relocations, no argv/env. fork/wait/spawn/exec exist but
 * polymorphism (ET_DYN) and dynamic linking do not. */
int elf64_exec_ramfs(const char *path);
int elf64_exec_replace(const char *path, trap_frame_t *tf);
void cmd_execelf(const char *path);
#endif
