#ifndef VANCOS_ARM64_ELF64_H
#define VANCOS_ARM64_ELF64_H
/* Minimal ELF64 loader (EXPERIMENTAL). Static ET_EXEC/ET_DYN-ish fixed VA only,
 * AArch64, no interpreter, no relocations, no arg/env, no fork/wait. */
int elf64_exec_ramfs(const char *path);
void cmd_execelf(const char *path);
#endif
