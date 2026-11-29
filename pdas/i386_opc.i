# 1 "src/i386_opc.tbl"
# 1 "<built-in>" 1
# 1 "<built-in>" 3
# 427 "<built-in>" 3
# 1 "<command line>" 1
# 1 "<built-in>" 2
# 1 "src/i386_opc.tbl" 2
# 49 "src/i386_opc.tbl"
"mov", 0xA0, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | D | W, { DISP16 | DISP32 | DISP64 | Byte | Word | Dword | Qword, ACC | Byte | Word | Dword | Qword }
"mov", 0x88, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"mov", 0xB0, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W | SHORT_FORM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword }
"mov", 0xC6, 0, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }



"mov", 0x8C, NONE, 0, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { SEGMENT1, Reg | Word | Reg | Dword | Reg | Qword | INV_MEM }
"mov", 0x8C, NONE, 0, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { SEGMENT1, DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"mov", 0x8C, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { SEGMENT2, Reg | Word | Reg | Dword | Reg | Qword | INV_MEM }
"mov", 0x8C, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE | NO_REX_W, { SEGMENT2, DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"mov", 0x8E, NONE, 0, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE | NO_REX_W, { Reg | Word | Reg | Dword | Reg | Qword | INV_MEM, SEGMENT1 }
"mov", 0x8E, NONE, 0, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word, SEGMENT1 }
"mov", 0x8E, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE | NO_REX_W, { Reg | Word | Reg | Dword | Reg | Qword | INV_MEM, SEGMENT2 }
"mov", 0x8E, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word, SEGMENT2 }


"mov", 0x0F20, NONE, CPU_386 | CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { CONTROL, Reg | Dword | INV_MEM }
"mov", 0x0F20, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | D | MODRM | NO_REX_W, { CONTROL, Reg | Qword | INV_MEM }
"mov", 0x0F21, NONE, CPU_386 | CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { DEBUG, Reg | Dword | INV_MEM }
"mov", 0x0F21, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | D | MODRM | NO_REX_W, { DEBUG, Reg | Qword | INV_MEM }
"mov", 0x0F24, NONE, CPU_386 | CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { TEST, Reg | Dword | INV_MEM }


"mov", 0xB8, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | SHORT_FORM, { IMM64, Reg | Qword }
"movabs", 0xA0, NONE, CPU_64, NO_SSUF | NO_INTELSUF | D | W, { DISP64 | Byte | Word | Dword | Qword, ACC | Byte | Word | Dword | Qword }
"movabs", 0xB8, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | SHORT_FORM, { IMM64, Reg | Qword }



"movsbl", 0x0FBE, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte, Reg | Dword }
"movsbw", 0x0FBE, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte, Reg | Word }
"movswl", 0x0FBF, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word, Reg | Dword }
"movsbq", 0x0FBE, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | SIZE64, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte, Reg | Qword }
"movswq", 0x0FBF, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | SIZE64, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word, Reg | Qword }
"movslq", 0x63, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | SIZE64, { Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, Reg | Qword }


"movsx", 0x0FBE, NONE, CPU_386, NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word, Reg | Word | Reg | Dword | Reg | Qword }
"movsx", 0x63, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, Reg | Dword | Reg | Qword }


"movzb", 0x0FB6, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte, Reg | Word | Reg | Dword | Reg | Qword }
"movzw", 0x0FB7, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word, Reg | Dword | Reg | Qword }


"movzx", 0x0FB6, NONE, CPU_386, NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word, Reg | Word | Reg | Dword | Reg | Qword }


"push", 0x50, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { Reg | Word | Reg | Dword }
"push", 0xFF, 6, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM, { Reg | Word | Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }
"push", 0x6A, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM8S }
"push", 0x68, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM16 | IMM32 }

"push", 0x06, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM, { SEGMENT1 }
"push", 0x0FA0, NONE, CPU_386 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM, { SEGMENT2 }

"push", 0x50, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | SHORT_FORM | NO_REX_W, { Reg | Word | Reg | Qword }
"push", 0xFF, 6, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM | NO_REX_W, { Reg | Word | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Qword }
"push", 0x6A, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, { IMM8S }
"push", 0x68, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, { IMM16 | IMM32S }

"push", 0x0FA0, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM | NO_REX_W, { SEGMENT2 }

"pusha", 0x60, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}


"pop", 0x58, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { Reg | Word | Reg | Dword }
"pop", 0x8F, 0, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM, { Reg | Word | Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"pop", 0x07, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM, { SEGMENT1 }
"pop", 0x0FA1, NONE, CPU_386 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM, { SEGMENT2 }

"pop", 0x58, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | SHORT_FORM | NO_REX_W, { Reg | Word | Reg | Qword }
"pop", 0x8F, 0, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM | NO_REX_W, { Reg | Word | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Qword }

"pop", 0x0FA1, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | SEGSHORTFORM | NO_REX_W, { SEGMENT2 }

"popa", 0x61, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}


"xchg", 0x90, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | SHORT_FORM, { Reg | Word | Reg | Dword | Reg | Qword, ACC | Word | Dword | Qword }
"xchg", 0x90, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | SHORT_FORM, { ACC | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"xchg", 0x86, NONE, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"xchg", 0x86, NONE, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword }


"in", 0xE4, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { IMM8, ACC | Byte | Word | Dword }
"in", 0xEC, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { PORT, ACC | Byte | Word | Dword }
"in", 0xE4, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { IMM8 }
"in", 0xEC, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { PORT }

"out", 0xE6, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { ACC | Byte | Word | Dword, IMM8 }
"out", 0xEE, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { ACC | Byte | Word | Dword, PORT }
"out", 0xE6, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { IMM8 }
"out", 0xEE, NONE, 0, NO_SSUF | NO_QSUF | NO_INTELSUF | W, { PORT }


"lea", 0x8D, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, Reg | Word | Reg | Dword | Reg | Qword }


"lds", 0xC5, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword, Reg | Word | Reg | Dword }
"les", 0xC4, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword, Reg | Word | Reg | Dword }
"lfs", 0x0FB4, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword, Reg | Word | Reg | Dword }
"lgs", 0x0FB5, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword, Reg | Word | Reg | Dword }
"lss", 0x0FB2, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword, Reg | Word | Reg | Dword }


"cmc", 0xF5, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"clc", 0xF8, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"stc", 0xF9, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"cli", 0xFA, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"sti", 0xFB, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"cld", 0xFC, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"std", 0xFD, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"clts", 0x0F06, NONE, CPU_286, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"lahf", 0x9F, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"sahf", 0x9E, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"pushf", 0x9C, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"pushf", 0x9C, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, {}
"popf", 0x9D, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"popf", 0x9D, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, {}


"add", 0x00, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"add", 0x83, 0, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"add", 0x04, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"add", 0x80, 0, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"inc", 0x40, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { Reg | Word | Reg | Dword }
"inc", 0xFE, 0, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"sub", 0x28, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sub", 0x83, 5, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"sub", 0x2C, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"sub", 0x80, 5, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"dec", 0x48, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { Reg | Word | Reg | Dword }
"dec", 0xFE, 1, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"sbb", 0x18, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sbb", 0x83, 3, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"sbb", 0x1C, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"sbb", 0x80, 3, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"cmp", 0x38, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"cmp", 0x83, 7, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"cmp", 0x3C, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"cmp", 0x80, 7, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"test", 0x84, NONE, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword }
"test", 0x84, NONE, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"test", 0xA8, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"test", 0xF6, 0, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"and", 0x20, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"and", 0x83, 4, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"and", 0x24, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"and", 0x80, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"or", 0x08, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"or", 0x83, 1, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"or", 0x0C, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"or", 0x80, 1, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"xor", 0x30, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"xor", 0x83, 6, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"xor", 0x34, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"xor", 0x80, 6, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"clr", 0x30, NONE, 0, NO_SSUF | NO_INTELSUF | W | MODRM | REG_DUPLICATION, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword }

"adc", 0x10, NONE, 0, NO_SSUF | NO_INTELSUF | D | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"adc", 0x83, 2, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"adc", 0x14, NONE, 0, NO_SSUF | NO_INTELSUF | W, { IMM8 | IMM16 | IMM32 | IMM32S, ACC | Byte | Word | Dword | Qword }
"adc", 0x80, 2, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8 | IMM16 | IMM32 | IMM32S, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"neg", 0xF6, 3, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"not", 0xF6, 2, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"aaa", 0x37, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"aas", 0x3F, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"daa", 0x27, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"das", 0x2F, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"aad", 0xD50A, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"aad", 0xD5, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, { IMM8 }

"aam", 0xD40A, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"aam", 0xD4, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, { IMM8 }


"cbw", 0x98, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE16, {}
"cwde", 0x98, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE32, {}
"cdqe", 0x98, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE64, {}
"cwd", 0x99, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE16, {}
"cdq", 0x99, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE32, {}
"cqo", 0x99, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE64, {}


"cbtw", 0x98, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE16, {}
"cwtl", 0x98, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE32, {}
"cltq", 0x98, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE64, {}
"cwtd", 0x99, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE16, {}
"cltd", 0x99, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE32, {}
"cqto", 0x99, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SIZE64, {}

"mul", 0xF6, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"imul", 0xF6, 5, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"imul", 0x0FAF, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"imul", 0x6B, NONE, CPU_186, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"imul", 0x69, NONE, CPU_186, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM16 | IMM32 | IMM32S, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"imul", 0x6B, NONE, CPU_186, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM | REG_DUPLICATION, { IMM8S, Reg | Word | Reg | Dword | Reg | Qword }
"imul", 0x69, NONE, CPU_186, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM | REG_DUPLICATION, { IMM16 | IMM32 | IMM32S, Reg | Word | Reg | Dword | Reg | Qword }

"div", 0xF6, 6, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"div", 0xF6, 6, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword, ACC | Byte | Word | Dword | Qword }

"idiv", 0xF6, 7, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"idiv", 0xF6, 7, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword, ACC | Byte | Word | Dword | Qword }

"rol", 0xC0, 0, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rol", 0xD2, 0, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rol", 0xD0, 0, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"ror", 0xC0, 1, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"ror", 0xD2, 1, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"ror", 0xD0, 1, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"rcl", 0xC0, 2, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rcl", 0xD2, 2, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rcl", 0xD0, 2, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"rcr", 0xC0, 3, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rcr", 0xD2, 3, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"rcr", 0xD0, 3, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"sal", 0xC0, 4, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sal", 0xD2, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sal", 0xD0, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"shl", 0xC0, 4, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"shl", 0xD2, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"shl", 0xD0, 4, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"shr", 0xC0, 5, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"shr", 0xD2, 5, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"shr", 0xD0, 5, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"sar", 0xC0, 7, CPU_186, NO_SSUF | NO_INTELSUF | W | MODRM, { IMM8, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sar", 0xD2, 7, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { SHIFT_COUNT, Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }
"sar", 0xD0, 7, 0, NO_SSUF | NO_INTELSUF | W | MODRM, { Reg | Byte | Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte | Word | Dword | Qword }

"shld", 0x0FA4, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"shld", 0x0FA5, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { SHIFT_COUNT, Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"shld", 0x0FA5, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }

"shrd", 0x0FAC, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"shrd", 0x0FAD, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { SHIFT_COUNT, Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"shrd", 0x0FAD, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }


"call", 0xE8, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | CALL, { DISP16 | DISP32 }
"call", 0xE8, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | CALL | NO_REX_W, { DISP16 | DISP32S }
"call", 0xFF, 2, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM, { Reg | Word | Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | JUMP_ABSOLUTE }
"call", 0xFF, 2, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM | NO_REX_W, { Reg | Word | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Qword | JUMP_ABSOLUTE }
"call", 0x9A, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | JUMPINTERSEGMENT, { IMM16, IMM16 | IMM32 }
"call", 0xFF, 3, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | DEFAULT_SIZE | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword | JUMP_ABSOLUTE }


"lcall", 0x9A, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | JUMPINTERSEGMENT, { IMM16, IMM16 | IMM32 }
"lcall", 0xFF, 3, 0, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | JUMP_ABSOLUTE }

"jmp", 0xEB, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jmp", 0xFF, 4, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | JUMP_ABSOLUTE }
"jmp", 0xFF, 4, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { Reg | Word | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Qword | JUMP_ABSOLUTE }
"jmp", 0xEA, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPINTERSEGMENT, { IMM16, IMM16 | IMM32 }
"jmp", 0xFF, 5, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Fword | JUMP_ABSOLUTE }


"ljmp", 0xEA, NONE, 0, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPINTERSEGMENT, { IMM16, IMM16 | IMM32 }
"ljmp", 0xFF, 5, 0, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | JUMP_ABSOLUTE }

"ret", 0xC3, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"ret", 0xC2, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM16 }
"ret", 0xC3, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, {}
"ret", 0xC2, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, { IMM16 }
"retf", 0xCB, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"retf", 0xCA, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM16 }
"lret", 0xCB, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"lret", 0xCA, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM16 }

"enter", 0xC8, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, { IMM16, IMM8 }
"enter", 0xC8, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, { IMM16, IMM8 }
"leave", 0xC9, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | DEFAULT_SIZE, {}
"leave", 0xC9, NONE, CPU_64, NO_BSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | DEFAULT_SIZE | NO_REX_W, {}



"jo", 0x70, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jno", 0x71, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jb", 0x72, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jc", 0x72, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnae", 0x72, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnb", 0x73, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnc", 0x73, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jae", 0x73, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"je", 0x74, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jz", 0x74, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jne", 0x75, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnz", 0x75, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jbe", 0x76, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jna", 0x76, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"ja", 0x77, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnbe", 0x77, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"js", 0x78, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jns", 0x79, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jp", 0x7A, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jpe", 0x7A, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnp", 0x7B, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jpo", 0x7B, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jl", 0x7C, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnge", 0x7C, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jge", 0x7D, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnl", 0x7D, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jle", 0x7E, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jng", 0x7E, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jg", 0x7F, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }
"jnle", 0x7F, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMP, { DISP8 | DISP16 | DISP32 | DISP32S }

"jcxz", 0xE3, NONE, CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE | SIZE16, { DISP8 }
"jecxz", 0xE3, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE | SIZE32, { DISP8 }
"jrcxz", 0xE3, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE | SIZE64 | NO_REX_W, { DISP8 }


"loop", 0xE2, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE, { DISP8 }
"loop", 0xE2, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | JUMPBYTE | NO_REX_W, { DISP8 }
"loopz", 0xE1, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE, { DISP8 }
"loopz", 0xE1, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | JUMPBYTE | NO_REX_W, { DISP8 }
"loope", 0xE1, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE, { DISP8 }
"loope", 0xE1, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | JUMPBYTE | NO_REX_W, { DISP8 }
"loopnz", 0xE0, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE, { DISP8 }
"loopnz", 0xE0, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | JUMPBYTE | NO_REX_W, { DISP8 }
"loopne", 0xE0, NONE, CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | JUMPBYTE, { DISP8 }
"loopne", 0xE0, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | JUMPBYTE | NO_REX_W, { DISP8 }




"seto", 0x0F90, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setno", 0x0F91, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setb", 0x0F92, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setc", 0x0F92, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnae", 0x0F92, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnb", 0x0F93, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnc", 0x0F93, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setae", 0x0F93, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"sete", 0x0F94, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setz", 0x0F94, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setne", 0x0F95, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnz", 0x0F95, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setbe", 0x0F96, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setna", 0x0F96, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnbe", 0x0F97, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"seta", 0x0F97, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"sets", 0x0F98, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setns", 0x0F99, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setp", 0x0F9A, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setpe", 0x0F9A, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnp", 0x0F9B, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setpo", 0x0F9B, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setl", 0x0F9C, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnge", 0x0F9C, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnl", 0x0F9D, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setge", 0x0F9D, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setle", 0x0F9E, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setng", 0x0F9E, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setnle", 0x0F9F, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }
"setg", 0x0F9F, 0, CPU_386, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Byte | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Byte }


"cmps", 0xA6, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"scmp", 0xA6, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"ins", 0x6C, NONE, CPU_186, NO_SSUF | NO_QSUF | NO_INTELSUF | W | IS_STRING, {}
"outs", 0x6E, NONE, CPU_186, NO_SSUF | NO_QSUF | NO_INTELSUF | W | IS_STRING, {}
"lods", 0xAC, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"slod", 0xAC, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"movs", 0xA4, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"smov", 0xA4, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"scas", 0xAE, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"ssca", 0xAE, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"stos", 0xAA, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"ssto", 0xAA, NONE, 0, NO_SSUF | NO_INTELSUF | W | IS_STRING, {}
"xlat", 0xD7, NONE, 0, NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_STRING, {}


"bsf", 0x0FBC, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"bsr", 0x0FBD, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"bt", 0x0FA3, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"bt", 0x0FBA, 4, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"btc", 0x0FBB, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"btc", 0x0FBA, 7, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"btr", 0x0FB3, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"btr", 0x0FBA, 6, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"bts", 0x0FAB, NONE, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }
"bts", 0x0FBA, 5, CPU_386, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { IMM8, Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword }


"int", 0xCD, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, { IMM8 }
"int1", 0xF1, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"int3", 0xCC, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"into", 0xCE, NONE, CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"iret", 0xCF, NONE, 0, NO_BSUF | NO_SSUF | NO_INTELSUF | DEFAULT_SIZE, {}

"rsm", 0x0FAA, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"bound", 0x62, NONE, CPU_186 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword, DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword },

"hlt", 0xF4, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"nop", 0x90, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"arpl", 0x63, NONE, CPU_286 | CPU_NO64, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word, Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"lar", 0x0F02, NONE, CPU_286, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"lgdt", 0x0F01, 2, CPU_286 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Fword }
"lgdt", 0x0F01, 2, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"lidt", 0x0F01, 3, CPU_286 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Fword }
"lidt", 0x0F01, 3, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"lldt", 0x0F00, 2, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"lmsw", 0x0F01, 6, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"lsl", 0x0F03, NONE, CPU_286, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"ltr", 0x0F00, 3, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }

"sgdt", 0x0F01, 0, CPU_286 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Fword }
"sgdt", 0x0F01, 0, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"sidt", 0x0F01, 1, CPU_286 | CPU_NO64, NO_BSUF | NO_SSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Fword }
"sidt", 0x0F01, 1, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"sldt", 0x0F00, 0, CPU_286, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | INV_MEM }
"sldt", 0x0F00, 0, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"smsw", 0x0F01, 4, CPU_286, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | INV_MEM }
"smsw", 0x0F01, 4, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"str", 0x0F00, 1, CPU_286, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | INV_MEM }
"str", 0x0F00, 1, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }

"verr", 0x0F00, 4, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"verw", 0x0F00, 5, CPU_286, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE, { Reg | Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }



"fld", 0xD9C0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fld", 0xD9, 0, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fld", 0xDB, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"fild", 0xDF, 0, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }
"fild", 0xDF, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword }
"fildll", 0xDF, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fldt", 0xDB, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fbld", 0xDF, 4, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }

"fst", 0xDDD0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fst", 0xD9, 2, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fist", 0xDF, 2, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }


"fstp", 0xDDD8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fstp", 0xD9, 3, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fstp", 0xDB, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }
"fistp", 0xDF, 3, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }
"fistp", 0xDF, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM | NO_REX_W, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword }
"fistpll", 0xDF, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fstpt", 0xDB, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fbstp", 0xDF, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Tbyte }


"fxch", 0xD9C8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }

"fxch", 0xD9C9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fcom", 0xD8D0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fcom", 0xD8D1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fcom", 0xD8, 2, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"ficom", 0xDE, 2, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }


"fcomp", 0xD8D8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fcomp", 0xD8D9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fcomp", 0xD8, 3, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"ficomp", 0xDE, 3, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }
"fcompp", 0xDED9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fucom", 0xDDE0, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fucom", 0xDDE1, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fucomp", 0xDDE8, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fucomp", 0xDDE9, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fucompp", 0xDAE9, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"ftst", 0xD9E4, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fxam", 0xD9E5, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fld1", 0xD9E8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldl2t", 0xD9E9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldl2e", 0xD9EA, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldpi", 0xD9EB, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldlg2", 0xD9EC, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldln2", 0xD9ED, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fldz", 0xD9EE, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}



"fadd", 0xD8C0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fadd", 0xD8C0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fadd", 0xD8, 0, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fiadd", 0xDE, 0, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"faddp", 0xDEC0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"faddp", 0xDEC0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"faddp", 0xDEC1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fsub", 0xD8E0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fsub", 0xD8E0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fsub", 0xD8, 4, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fisub", 0xDE, 4, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"fsubp", 0xDEE0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"fsubp", 0xDEE0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fsubp", 0xDEE1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fsubr", 0xD8E8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fsubr", 0xD8E8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fsubr", 0xD8, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fisubr", 0xDE, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"fsubrp", 0xDEE8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"fsubrp", 0xDEE8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fsubrp", 0xDEE9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fmul", 0xD8C8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fmul", 0xD8C8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fmul", 0xD8, 1, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fimul", 0xDE, 1, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"fmulp", 0xDEC8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"fmulp", 0xDEC8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fmulp", 0xDEC9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fdiv", 0xD8F0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fdiv", 0xD8F0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fdiv", 0xD8, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fidiv", 0xDE, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"fdivp", 0xDEF0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"fdivp", 0xDEF0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fdivp", 0xDEF1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fdivr", 0xD8F8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_REG, FLOAT_ACC }
"fdivr", 0xD8F8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fdivr", 0xD8, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword }
"fidivr", 0xDE, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | FLOAT_MF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword }

"fdivrp", 0xDEF8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | FLOAT_D, { FLOAT_ACC, FLOAT_REG }
"fdivrp", 0xDEF8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fdivrp", 0xDEF9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"f2xm1", 0xD9F0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fyl2x", 0xD9F1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fptan", 0xD9F2, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fpatan", 0xD9F3, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fxtract", 0xD9F4, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fprem1", 0xD9F5, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fdecstp", 0xD9F6, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fincstp", 0xD9F7, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fprem", 0xD9F8, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fyl2xp1", 0xD9F9, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fsqrt", 0xD9FA, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fsincos", 0xD9FB, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"frndint", 0xD9FC, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fscale", 0xD9FD, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fsin", 0xD9FE, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fcos", 0xD9FF, NONE, CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fchs", 0xD9E0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fabs", 0xD9E1, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"fninit", 0xDBE3, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"finit", 0xDBE3, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT, {}
"fldcw", 0xD9, 5, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"fnstcw", 0xD9, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"fstcw", 0xD9, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | ADD_FWAIT | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }

"fnstsw", 0xDFE0, NONE, CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE, { ACC | Word }
"fnstsw", 0xDD, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"fnstsw", 0xDFE0, NONE, CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"fstsw", 0xDFE0, NONE, CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT | IGNORE_SIZE, { ACC | Word }
"fstsw", 0xDD, 7, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | ADD_FWAIT | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word }
"fstsw", 0xDFE0, NONE, CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT, {}

"fnclex", 0xDBE2, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fclex", 0xDBE2, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT, {}

"fnstenv", 0xD9, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fstenv", 0xD9, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fldenv", 0xD9, 4, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fnsave", 0xDD, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fsave", 0xDD, 6, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"frstor", 0xDD, 4, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_QSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }


"fneni", 0xDBE0, NONE, CPU_8087, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"feni", 0xDBE0, NONE, CPU_8087, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT, {}
"fndisi", 0xDBE1, NONE, CPU_8087, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fdisi", 0xDBE1, NONE, CPU_8087, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | ADD_FWAIT, {}

"ffree", 0xDDC0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"ffreep", 0xDFC0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fnop", 0xD9D0, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"fwait", 0x9B, NONE, CPU_8087 | CPU_287 | CPU_387, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"addr16", 0x67, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE16 | IGNORE_SIZE, {}
"addr32", 0x67, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE32 | IGNORE_SIZE, {}
"aword", 0x67, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE16 | IGNORE_SIZE, {}
"adword", 0x67, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE32 | IGNORE_SIZE, {}

"data16", 0x66, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE16 | IGNORE_SIZE, {}
"data32", 0x66, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE32 | IGNORE_SIZE, {}
"word", 0x66, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE16 | IGNORE_SIZE, {}
"dword", 0x66, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX | SIZE32 | IGNORE_SIZE, {}

"cs", 0x2E, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"ds", 0x3E, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"es", 0x26, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"fs", 0x64, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"gs", 0x65, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"ss", 0x36, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}

"repne", 0xF2, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"repnz", 0xF2, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"rep", 0xF3, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"repe", 0xF3, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}
"repz", 0xF3, NONE, 0, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}

"rex.w", 0x48, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_PREFIX, {}


"bswap", 0x0FC8, NONE, CPU_486, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | SHORT_FORM, { Reg | Dword | Reg | Qword }


"fxsave", 0x0FAE, 0, CPU_FXSR, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fxsave64", 0x0FAE, 0, CPU_FXSR | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | SIZE64, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fxrstor", 0x0FAE, 1, CPU_FXSR, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_INTELSUF | MODRM, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }
"fxrstor64", 0x0FAE, 1, CPU_FXSR | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | SIZE64, { DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX }


"ud2", 0x0F0B, NONE, CPU_186, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"sysenter", 0x0F34, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"sysenter", 0x0F34, NONE, CPU_686 | CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"sysexit", 0x0F35, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF, {}
"sysexit", 0x0F35, NONE, CPU_686 | CPU_NO64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"cmovo", 0x0F40, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovno", 0x0F41, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovb", 0x0F42, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovc", 0x0F42, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnae", 0x0F42, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnb", 0x0F43, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnc", 0x0F43, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovae", 0x0F43, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmove", 0x0F44, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovz", 0x0F44, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovne", 0x0F45, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnz", 0x0F45, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovbe", 0x0F46, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovna", 0x0F46, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmova", 0x0F47, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnbe", 0x0F47, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovs", 0x0F48, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovns", 0x0F49, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovp", 0x0F4A, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovpe", 0x0F4A, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnp", 0x0F4B, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovpo", 0x0F4B, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovl", 0x0F4C, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnge", 0x0F4C, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovge", 0x0F4D, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnl", 0x0F4D, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovle", 0x0F4E, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovng", 0x0F4E, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovg", 0x0F4F, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }
"cmovnle", 0x0F4F, NONE, CPU_CMOV, NO_BSUF | NO_SSUF | NO_INTELSUF | MODRM, { Reg | Word | Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Word | Dword | Qword, Reg | Word | Reg | Dword | Reg | Qword }


"fcmovb", 0xDAC0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovnae", 0xDAC0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmove", 0xDAC8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovbe", 0xDAD0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovna", 0xDAD0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovu", 0xDAD8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovae", 0xDBC0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovnb", 0xDBC0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovne", 0xDBC8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmova", 0xDBD0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovnbe", 0xDBD0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcmovnu", 0xDBD8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }

"fcomi", 0xDBF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcomi", 0xDBF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fcomi", 0xDBF1, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"fucomi", 0xDBE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fucomi", 0xDBE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fucomi", 0xDBE9, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"fcomip", 0xDFF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcomip", 0xDFF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fcomip", 0xDFF1, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fcompi", 0xDFF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fcompi", 0xDFF0, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fcompi", 0xDFF1, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}

"fucomip", 0xDFE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fucomip", 0xDFE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fucomip", 0xDFE9, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"fucompi", 0xDFE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG, FLOAT_ACC }
"fucompi", 0xDFE8, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM, { FLOAT_REG }
"fucompi", 0xDFE9, NONE, CPU_687, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}


"addps", 0x0F58, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"addss", 0xF30F58, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"andnps", 0x0F55, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"andps", 0x0F54, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }

"comiss", 0x0F2F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }

"cvtsi2ss", 0xF30F2A, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword, REG_XMM }

"cvtss2si", 0xF30F2D, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM | TO_QWORD, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, Reg | Dword | Reg | Qword }

"cvttss2si", 0xF30F2C, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM | TO_QWORD, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, Reg | Dword | Reg | Qword }
"divps", 0x0F5E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"divss", 0xF30F5E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }

"maxps", 0x0F5F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"maxss", 0xF30F5F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"minps", 0x0F5D, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"minss", 0xF30F5D, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"movaps", 0x0F28, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"movhlps", 0x0F12, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM, REG_XMM }
"movhps", 0x0F16, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"movlhps", 0x0F16, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM, REG_XMM }
"movlps", 0x0F12, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"movss", 0xF30F10, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }

"movups", 0x0F10, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"mulps", 0x0F59, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"mulss", 0xF30F59, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"orps", 0x0F56, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }

"psadbw", 0x660FF6, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"rcpps", 0x0F53, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"rcpss", 0xF30F53, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"rsqrtps", 0x0F52, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"rsqrtss", 0xF30F52, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"sfence", 0x0FAEF8, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"shufps", 0x0FC6, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"sqrtps", 0x0F51, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"sqrtss", 0xF30F51, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"subps", 0x0F5C, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"subss", 0xF30F5C, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"ucomiss", 0x0F2E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword, REG_XMM }
"unpckhps", 0x0F15, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"unpcklps", 0x0F14, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"xorps", 0x0F57, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }


"paddusb", 0x660FDC, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"paddusw", 0x660FDD, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pand", 0x660FDB, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pandn", 0x660FDF, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpeqb", 0x660F74, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpeqw", 0x660F75, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpeqd", 0x660F76, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpgtb", 0x660F64, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpgtw", 0x660F65, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pcmpgtd", 0x660F66, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"punpcklbw", 0x660F60, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"punpcklwd", 0x660F61, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"punpckldq", 0x660F62, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"punpcklqdq", 0x660F6C, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"punpckhqdq", 0x660F6D, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"por", 0x660FEB, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pxor", 0x660FEF, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"paddb", 0x660FFC, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"paddw", 0x660FFD, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"paddd", 0x660FFE, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"paddq", 0x660FD4, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"movapd", 0x660F28, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"movsd", 0xF20F10, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }

"movsd", 0xA5, NONE, CPU_386, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | IS_STRING | SIZE32, {}

"comisd", 0x660F2F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }

"cvtsi2sd", 0xF20F2A, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM, { Reg | Dword | Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Dword | Qword, REG_XMM }

"cvtsd2si", 0xF20F2D, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM | TO_DWORD, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, Reg | Dword | Reg | Qword }
"cvtsd2ss", 0xF20F5A, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cvtss2sd", 0xF30F5A, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IGNORE_SIZE | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cvttsd2si", 0xF20F2C, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF | IGNORE_SIZE | MODRM | TO_DWORD, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, Reg | Dword | Reg | Qword }

"movdqa", 0x660F6F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"movdqu", 0xF30F6F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }

"andpd", 0x660F54, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"andnpd", 0x660F55, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"orpd", 0x660F56, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"addsd", 0xF20F58, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"mulsd", 0xF20F59, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"subsd", 0xF20F5C, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"minsd", 0xF20F5D, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"divsd", 0xF20F5E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"maxsd", 0xF20F5F, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"sqrtsd", 0xF20F51, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }

"ucomisd", 0x660F2E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"xorpd", 0x660F57, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }

"pinsrw", 0x660FC4, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE | NO_REX_W, { IMM8, Reg | Dword | Reg | Qword, REG_XMM },
"pinsrw", 0x660FC4, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { IMM8, Word | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM },

"shufpd", 0x660FC6, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"pshufd", 0x660F70, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pshuflw", 0xF20F70, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }
"pshufhw", 0xF30F70, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM | Xmmword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM }

"pslldq", 0x660F73, 7, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM }
"psrldq", 0x660F73, 3, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM, { IMM8, REG_XMM }

"movd", 0x660F6E, NONE, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | IGNORE_SIZE, { Reg | Dword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM },
"movd", 0x660F6E, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | SIZE64, { Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX, REG_XMM },

"movq", 0xF30F7E, NONE, CPU_SSE , NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | NO_REX_W, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword | Xmmword, REG_XMM }
"movq", 0x660F6E, NONE, CPU_SSE | CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | SIZE64, { Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM },

"movq", 0xA1, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | SIZE64, { DISP64 | Qword, ACC | Qword }
"movq", 0x89, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | SIZE64, { Reg | Qword, Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword }
"movq", 0xC7, 0, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | D | MODRM | SIZE64, { IMM32S, Reg | Qword | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword }
"movq", 0xB8, NONE, CPU_64, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | SHORT_FORM | SIZE64, { IMM64, Reg | Qword }





"cmpeqpd", 0x660FC2, 0, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpltpd", 0x660FC2, 1, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmplepd", 0x660FC2, 2, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpunordpd", 0x660FC2, 3, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpneqpd", 0x660FC2, 4, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpnltpd", 0x660FC2, 5, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpnlepd", 0x660FC2, 6, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }
"cmpordpd", 0x660FC2, 7, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Xmmword, REG_XMM }

"cmpeqsd", 0xF20FC2, 0, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpltsd", 0xF20FC2, 1, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmplesd", 0xF20FC2, 2, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpunordsd", 0xF20FC2, 3, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpneqsd", 0xF20FC2, 4, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpnltsd", 0xF20FC2, 5, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpnlesd", 0xF20FC2, 6, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }
"cmpordsd", 0xF20FC2, 7, CPU_SSE, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF | MODRM | IMMEXT, { REG_XMM | DISP8 | DISP16 | DISP32 | DISP32S | DISP64 | BASE_INDEX | Qword, REG_XMM }


"syscall", 0x0F05, NONE, CPU_SYSCALL, NO_BSUF | NO_WSUF | NO_SSUF | NO_LSUF | NO_QSUF | NO_INTELSUF, {}
"sysret", 0x0F07, NONE, CPU_SYSCALL, NO_BSUF | NO_WSUF | NO_SSUF | NO_INTELSUF, {}

===REGISTER TABLE===


"al", Reg | Byte | ACC, 0
"cl", Reg | Byte | SHIFT_COUNT, 1
"dl", Reg | Byte, 2
"bl", Reg | Byte, 3
"ah", Reg | Byte, 4
"ch", Reg | Byte, 5
"dh", Reg | Byte, 6
"bh", Reg | Byte, 7
"axl", Reg | Byte | REG_REX64, 0
"cxl", Reg | Byte | REG_REX64, 1
"dxl", Reg | Byte | REG_REX64, 2
"bxl", Reg | Byte | REG_REX64, 3
"spl", Reg | Byte | REG_REX64, 4
"bpl", Reg | Byte | REG_REX64, 5
"sil", Reg | Byte | REG_REX64, 6
"dil", Reg | Byte | REG_REX64, 7
"r8b", Reg | Byte | REG_REX | REG_REX64, 0
"r9b", Reg | Byte | REG_REX | REG_REX64, 1
"r10b", Reg | Byte | REG_REX | REG_REX64, 2
"r11b", Reg | Byte | REG_REX | REG_REX64, 3
"r12b", Reg | Byte | REG_REX | REG_REX64, 4
"r13b", Reg | Byte | REG_REX | REG_REX64, 5
"r14b", Reg | Byte | REG_REX | REG_REX64, 6
"r15b", Reg | Byte | REG_REX | REG_REX64, 7


"ax", Reg | Word | ACC, 0
"cx", Reg | Word, 1
"dx", Reg | Word | PORT, 2
"bx", Reg | Word | BASE_INDEX, 3
"sp", Reg | Word, 4
"bp", Reg | Word | BASE_INDEX, 5
"si", Reg | Word | BASE_INDEX, 6
"di", Reg | Word | BASE_INDEX, 7
"r8w", Reg | Word | REG_REX, 0
"r9w", Reg | Word | REG_REX, 1
"r10w", Reg | Word | REG_REX, 2
"r11w", Reg | Word | REG_REX, 3
"r12w", Reg | Word | REG_REX, 4
"r13w", Reg | Word | REG_REX, 5
"r14w", Reg | Word | REG_REX, 6
"r15w", Reg | Word | REG_REX, 7


"eax", Reg | Dword | BASE_INDEX | ACC, 0
"ecx", Reg | Dword | BASE_INDEX, 1
"edx", Reg | Dword | BASE_INDEX, 2
"ebx", Reg | Dword | BASE_INDEX, 3
"esp", Reg | Dword, 4
"ebp", Reg | Dword | BASE_INDEX, 5
"esi", Reg | Dword | BASE_INDEX, 6
"edi", Reg | Dword | BASE_INDEX, 7
"r8d", Reg | Dword | BASE_INDEX | REG_REX, 0
"r9d", Reg | Dword | BASE_INDEX | REG_REX, 1
"r10d", Reg | Dword | BASE_INDEX | REG_REX, 2
"r11d", Reg | Dword | BASE_INDEX | REG_REX, 3
"r12d", Reg | Dword | BASE_INDEX | REG_REX, 4
"r13d", Reg | Dword | BASE_INDEX | REG_REX, 5
"r14d", Reg | Dword | BASE_INDEX | REG_REX, 6
"r15d", Reg | Dword | BASE_INDEX | REG_REX, 7


"rax", Reg | Qword | BASE_INDEX | ACC, 0
"rcx", Reg | Qword | BASE_INDEX, 1
"rdx", Reg | Qword | BASE_INDEX, 2
"rbx", Reg | Qword | BASE_INDEX, 3
"rsp", Reg | Qword, 4
"rbp", Reg | Qword | BASE_INDEX, 5
"rsi", Reg | Qword | BASE_INDEX, 6
"rdi", Reg | Qword | BASE_INDEX, 7
"r8", Reg | Qword | BASE_INDEX | REG_REX, 0
"r9", Reg | Qword | BASE_INDEX | REG_REX, 1
"r10", Reg | Qword | BASE_INDEX | REG_REX, 2
"r11", Reg | Qword | BASE_INDEX | REG_REX, 3
"r12", Reg | Qword | BASE_INDEX | REG_REX, 4
"r13", Reg | Qword | BASE_INDEX | REG_REX, 5
"r14", Reg | Qword | BASE_INDEX | REG_REX, 6
"r15", Reg | Qword | BASE_INDEX | REG_REX, 7


"es", SEGMENT1, 0
"cs", SEGMENT1, 1
"ss", SEGMENT1, 2
"ds", SEGMENT1, 3
"fs", SEGMENT2, 4
"gs", SEGMENT2, 5


"flat", SEGMENT1, REG_FLAT_NUMBER


"cr0", CONTROL, 0
"cr1", CONTROL, 1
"cr2", CONTROL, 2
"cr3", CONTROL, 3
"cr4", CONTROL, 4
"cr5", CONTROL, 5
"cr6", CONTROL, 6
"cr7", CONTROL, 7


"db0", DEBUG, 0
"db1", DEBUG, 1
"db2", DEBUG, 2
"db3", DEBUG, 3
"db4", DEBUG, 4
"db5", DEBUG, 5
"db6", DEBUG, 6
"db7", DEBUG, 7


"dr0", DEBUG, 0
"dr1", DEBUG, 1
"dr2", DEBUG, 2
"dr3", DEBUG, 3
"dr4", DEBUG, 4
"dr5", DEBUG, 5
"dr6", DEBUG, 6
"dr7", DEBUG, 7


"tr0", TEST, 0
"tr1", TEST, 1
"tr2", TEST, 2
"tr3", TEST, 3
"tr4", TEST, 4
"tr5", TEST, 5
"tr6", TEST, 6
"tr7", TEST, 7



"rip", REG_REX64, REG_IP_NUMBER

"xmm0", REG_XMM, 0
"xmm1", REG_XMM, 1
"xmm2", REG_XMM, 2
"xmm3", REG_XMM, 3
"xmm4", REG_XMM, 4
"xmm5", REG_XMM, 5
"xmm6", REG_XMM, 6
"xmm7", REG_XMM, 7
"xmm8", REG_XMM | REG_REX, 0
"xmm9", REG_XMM | REG_REX, 1
"xmm10", REG_XMM | REG_REX, 2
"xmm11", REG_XMM | REG_REX, 3
"xmm12", REG_XMM | REG_REX, 4
"xmm13", REG_XMM | REG_REX, 5
"xmm14", REG_XMM | REG_REX, 6
"xmm15", REG_XMM | REG_REX, 7


"st", FLOAT_REG | FLOAT_ACC, 0
"st(1)", FLOAT_REG, 1
"st(2)", FLOAT_REG, 2
"st(3)", FLOAT_REG, 3
"st(4)", FLOAT_REG, 4
"st(5)", FLOAT_REG, 5
"st(6)", FLOAT_REG, 6
"st(7)", FLOAT_REG, 7

===CPU FLAGS INITIALIZERS===
# 1122 "src/i386_opc.tbl"
CPU_GENERIC32_FLAGS_INITIALIZER, CPU_186 | CPU_286 | CPU_386
CPU_GENERIC64_FLAGS_INITIALIZER, CPU_186 | CPU_286 | CPU_386 | CPU_486 | CPU_387 | CPU_686 | CPU_687 | CPU_CMOV | CPU_FXSR | CPU_LONG_MODE | CPU_SSE | CPU_SYSCALL

CPU_I8086_FLAGS_INITIALIZER, 0
CPU_I186_FLAGS_INITIALIZER, CPU_186
CPU_I286_FLAGS_INITIALIZER, CPU_186 | CPU_286
CPU_I386_FLAGS_INITIALIZER, CPU_186 | CPU_286 | CPU_386
CPU_I486_FLAGS_INITIALIZER, CPU_186 | CPU_286 | CPU_386 | CPU_486 | CPU_387
CPU_I686_FLAGS_INITIALIZER, CPU_186 | CPU_286 | CPU_386 | CPU_486 | CPU_387 | CPU_686 | CPU_687 | CPU_CMOV | CPU_FXSR


CPU_8087_INITIALIZER, CPU_8087
CPU_287_INITIALIZER, CPU_287
CPU_387_INITIALIZER, CPU_387
CPU_687_INITIALIZER, CPU_387 | CPU_687
CPU_CMOV_INITIALIZER, CPU_CMOV
CPU_FXSR_INITIALIZER, CPU_FXSR
CPU_SSE_INITIALIZER, CPU_SSE
CPU_SYSCALL_INITIALIZER, CPU_SYSCALL

CPU_NO87_INITIALIZER, CPU_8087 | CPU_287 | CPU_387 | CPU_687
CPU_NO687_INITIALIZER, CPU_687

===OPERAND TYPE INITIALIZERS===

IMM8_INITIALIZER, imm8
IMM8S_INITIALIZER, imm8s
IMM16_INITIALIZER, imm16
IMM32_INITIALIZER, imm32
IMM32S_INITIALIZER, imm32s
IMM64_INITIALIZER, imm64
IMM16_32_INITIALIZER, imm16 | imm32
