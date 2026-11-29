/*********************************************************************/
/*                                                                   */
/*  This Program Written By Paul Edwards and DeepSeek.               */
/*  Released to the public domain.                                   */
/*                                                                   */
/*********************************************************************/
/*********************************************************************/
/*                                                                   */
/*  pb386em - emulate a PC with 386 instructions                      */
/*                                                                   */
/*  PBEMUL version: loads a 32-bit OS executable via exeload and      */
/*  runs it with a flat 32-bit address space.                         */
/*  SIB, displacement, group 5 CALL/JMP, special calls, moffs fixed.  */
/*  Added REP prefix (F3) and MOVSD (A5) support.                     */
/*  Added Group 2 shift/rotate (C0 C1 D0 D1 D2 D3).                  */
/*  Added 0F prefix: MOVZX, MOVSX, conditional jumps (0F 8x),        */
/*  SETcc (0F 90..0F 9F).                                            */
/*  Fixed 0F prefix length double-count, C90 compliant.               */
/*  Fixed opcode table entries for A2/A3 (wrong dst_reg/src_reg).     */
/*  Fixed byte register selection from ModR/M reg field (8A 02, etc.) */
/*  Fixed byte register read/write out-of-bounds crash.               */
/*  Fixed instruction length calculation for 0F-prefixed opcodes.     */
/*  Fixed immediate operand offset to account for displacement.        */
/*  Fixed immediate length for group 3 opcodes (F6/F7) -- no immediate */
/*    except TEST.                                                    */
/*  Implemented C90-compatible signed 64-bit / 32-bit division for    */
/*    IDIV.                                                           */
/*  Fixed operand size not set for register operands in               */
/*    decode_rm_operand.                                              */
/*  Corrected group 3 dispatch: reg=4 is MUL (unsigned), reg=5 IMUL,  */
/*    reg=6 DIV, reg=7 IDIV.                                          */
/*  Fixed byte register r/m operand mapping in decode_rm_operand so   */
/*    that byte operations like TEST AL,AL work correctly.            */
/*  Added 0x66 operand-size override prefix support.                  */
/*  Fixed 32-bit MUL and IMUL to compute the full 64-bit product.     */
/*  Fixed LEA when SIB has no base register (mod=00 base=101).        */
/*                                                                   */
/*  Fixed addresses used by the pseudobios:                           */
/*    0x40  - command line string (NUL-terminated).                   */
/*    0x7C  - pointer to the guest OS's main function (filled by     */
/*            the guest after startup).                               */
/*    0x80  - reserved (unused at present).                           */
/*    0x84  - argv array (first element points to cmdline, then NULL) */
/*                                                                   */
/*********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include <exeload.h>   /* for exeloadDoload */

extern int use_arbitrary;
extern unsigned long arbitrary_base;


/* ------------------------------------------------------------------ */
/*  Configuration                                                     */
/* ------------------------------------------------------------------ */

#define MEMSIZE (8 * 1024 * 1024)   /* 8 MB for 32-bit OS */

/* ------------------------------------------------------------------ */
/*  Basic types (C90 compatible)                                       */
/* ------------------------------------------------------------------ */

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;

/* ------------------------------------------------------------------ */
/*  Register enumeration                                               */
/* ------------------------------------------------------------------ */

enum {
    REG_EAX, REG_ECX, REG_EDX, REG_EBX,
    REG_ESP, REG_EBP, REG_ESI, REG_EDI,
    REG_ES,  REG_CS,  REG_SS,  REG_DS,
    REG_COUNT
};

enum {
    REG_AX = 0, REG_CX = 1, REG_DX = 2, REG_BX = 3,
    REG_SP = 4, REG_BP = 5, REG_SI = 6, REG_DI = 7,
    REG_AH = 8, REG_AL = 9, REG_CH = 10, REG_CL = 11,
    REG_DH = 12, REG_DL = 13, REG_BH = 14, REG_BL = 15
};

/* ------------------------------------------------------------------ */
/*  Register file                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    u32 r[REG_COUNT];          /* 32-bit general registers + segment regs */
    u32 eip;
    u32 eflags;
} cpu_t;

static cpu_t cpu;

#define REG32(idx)  (cpu.r[idx])
#define REG16(idx)  ((u16)(cpu.r[idx] & 0xFFFFu))
#define REG8L(idx)  ((u8)(cpu.r[idx] & 0xFFu))
#define REG8H(idx)  ((u8)((cpu.r[idx] >> 8) & 0xFFu))
#define SETREG32(idx,v) (cpu.r[idx] = (v))
#define SETREG16(idx,v) (cpu.r[idx] = (cpu.r[idx] & 0xFFFF0000u) | (v))
#define SETREG8L(idx,v) (cpu.r[idx] = (cpu.r[idx] & 0xFFFFFF00u) | (v))
#define SETREG8H(idx,v) (cpu.r[idx] = (cpu.r[idx] & 0xFFFF00FFu) | ((u32)(v) << 8))

#define SEGREG(idx) (cpu.r[idx] & 0xFFFFu)
#define SETSEGREG(idx,v) (cpu.r[idx] = (v))

/* ------------------------------------------------------------------ */
/*  Emulator memory (flat 32-bit)                                       */
/* ------------------------------------------------------------------ */

static u8 *memory;

static u8  mem_read8 (u32 addr) { return memory[addr]; }
static u16 mem_read16(u32 addr) { return (u16)memory[addr] | ((u16)memory[addr+1] << 8); }
static u32 mem_read32(u32 addr) { return (u32)memory[addr] | ((u32)memory[addr+1] << 8) | ((u32)memory[addr+2] << 16) | ((u32)memory[addr+3] << 24); }

static void mem_write8 (u32 addr, u8  v) { memory[addr] = v; }
static void mem_write16(u32 addr, u16 v) { memory[addr] = (u8)v; memory[addr+1] = (u8)(v >> 8); }
static void mem_write32(u32 addr, u32 v) { memory[addr] = (u8)v; memory[addr+1] = (u8)(v >> 8); memory[addr+2] = (u8)(v >> 16); memory[addr+3] = (u8)(v >> 24); }

/* ------------------------------------------------------------------ */
/*  Flags                                                              */
/* ------------------------------------------------------------------ */

enum {
    FLAG_CF = 1,
    FLAG_ZF = 2,
    FLAG_SF = 4,
    FLAG_OF = 8
};

static int flag_cf(void) { return (cpu.eflags & FLAG_CF) != 0; }
static int flag_zf(void) { return (cpu.eflags & FLAG_ZF) != 0; }
static int flag_sf(void) { return (cpu.eflags & FLAG_SF) != 0; }
static int flag_of(void) { return (cpu.eflags & FLAG_OF) != 0; }
static void set_cf(int v) { if(v) cpu.eflags |= FLAG_CF; else cpu.eflags &= ~FLAG_CF; }
static void set_zf(int v) { if(v) cpu.eflags |= FLAG_ZF; else cpu.eflags &= ~FLAG_ZF; }
static void set_sf(int v) { if(v) cpu.eflags |= FLAG_SF; else cpu.eflags &= ~FLAG_SF; }
static void set_of(int v) { if(v) cpu.eflags |= FLAG_OF; else cpu.eflags &= ~FLAG_OF; }

static void flags_add(u32 a, u32 b, u32 res, int size) {
    u32 mask = (size == 1) ? 0xFFu : (size == 2) ? 0xFFFFu : 0xFFFFFFFFu;
    res &= mask; a &= mask; b &= mask;
    set_cf(res < a);
    set_zf(res == 0);
    set_sf((res >> (size*8 - 1)) & 1);
    set_of(((a ^ b ^ mask) & (a ^ res)) >> (size*8 - 1) & 1);
}
static void flags_sub(u32 a, u32 b, u32 res, int size) {
    u32 mask = (size == 1) ? 0xFFu : (size == 2) ? 0xFFFFu : 0xFFFFFFFFu;
    res &= mask; a &= mask; b &= mask;
    set_cf(a < b);
    set_zf(res == 0);
    set_sf((res >> (size*8 - 1)) & 1);
    set_of(((a ^ b) & (a ^ res)) >> (size*8 - 1) & 1);
}
static void flags_logic(u32 res, int size) {
    u32 mask = (size == 1) ? 0xFFu : (size == 2) ? 0xFFFFu : 0xFFFFFFFFu;
    res &= mask;
    set_cf(0);
    set_of(0);
    set_zf(res == 0);
    set_sf((res >> (size*8 - 1)) & 1);
}
static void flags_cmp(u32 a, u32 b, int size) {
    u32 mask = (size == 1) ? 0xFFu : (size == 2) ? 0xFFFFu : 0xFFFFFFFFu;
    u32 res = (a - b) & mask;
    set_cf(a < b);
    set_zf(res == 0);
    set_sf((res >> (size*8 - 1)) & 1);
    set_of(((a ^ b) & (a ^ (a - b))) >> (size*8 - 1) & 1);
}

/* Map ModR/M reg field (0-7) to byte register enum (REG_AL .. REG_BH) */
static const int byte_reg_lookup[8] = {
    REG_AL, REG_CL, REG_DL, REG_BL, REG_AH, REG_CH, REG_DH, REG_BH
};

static void run_emulation(void);


/* ------------------------------------------------------------------ */
/*  File handle table and boot name                                     */
/* ------------------------------------------------------------------ */

static FILE *handles[FOPEN_MAX];
static char *boot_name = NULL;   /* disk image name from command line */


/* ------------------------------------------------------------------ */
/*  Special API call stubs                                             */
/* ------------------------------------------------------------------ */

static void spec_call(u32 val)
{
    u32 sp = REG32(REG_ESP);

#if 0
    printf("got a special call %u\n", val);
#endif

    if (val == 14) /* fwrite */
    {
        char *buf;
        size_t sz;
        size_t num;
        FILE *fq;

        buf = (char *)memory + (size_t)mem_read32(sp + sizeof(u32));
        sz  = (size_t)mem_read32(sp + sizeof(u32)*2);
        num = (size_t)mem_read32(sp + sizeof(u32)*3);
        fq  = handles[mem_read32(sp + sizeof(u32)*4)];

#if 0
        printf("fwrite buf=%p sz=%x num=%x fq=%p\n",
               (void *)buf, (unsigned)sz, (unsigned)num, (void *)fq);
#endif

        if (fq == stdout || fq == stderr)
        {
            size_t tot = sz * num;
            size_t x;
            for (x = 0; x < tot; x++)
            {
                fputc(buf[x], fq);
                fflush(fq);
            }
        }
        else if (fq != NULL)
        {
            fwrite(buf, sz, num, fq);
        }
    }
    else if (val == 10) /* fopen */
    {
        char *fname, *mode;
        int i;

        fname = (char *)memory + (size_t)mem_read32(sp + sizeof(u32));
        mode  = (char *)memory + (size_t)mem_read32(sp + sizeof(u32)*2);

#if 0
        printf("fopen %s %s\n", fname, mode);
#endif

        if (strcmp(fname, "!BOOT") == 0 && boot_name != NULL)
            fname = boot_name;

        /* find a free slot (skip 0-2 which are reserved) */
        for (i = 3; i < FOPEN_MAX; i++)
        {
            if (handles[i] == NULL)
            {
                handles[i] = fopen(fname, mode);
                if (handles[i] != NULL)
                {
                    SETREG32(REG_EAX, i);
                    return;
                }
            }
        }
        SETREG32(REG_EAX, 0);
    }
    else if (val == 13) /* fclose */
    {
        int idx = (int)mem_read32(sp + sizeof(u32));
        if (idx >= 3 && idx < FOPEN_MAX && handles[idx] != NULL)
        {
            fclose(handles[idx]);
            handles[idx] = NULL;
        }
        SETREG32(REG_EAX, 0);
    }
    else if (val == 11) /* fseek */
    {
        int idx = (int)mem_read32(sp + sizeof(u32));
        long off = (long)(signed)mem_read32(sp + sizeof(u32)*2);
        int whence = (int)mem_read32(sp + sizeof(u32)*3);
        if (idx >= 0 && idx < FOPEN_MAX && handles[idx] != NULL)
            SETREG32(REG_EAX, fseek(handles[idx], off, whence));
        else
            SETREG32(REG_EAX, -1);
    }
    else if (val == 12) /* fread */
    {
        char *ptr;
        size_t sz, nr;
        int idx;

        ptr = (char *)memory + (size_t)mem_read32(sp + sizeof(u32));
        sz  = (size_t)mem_read32(sp + sizeof(u32)*2);
        nr  = (size_t)mem_read32(sp + sizeof(u32)*3);
        idx = (int)mem_read32(sp + sizeof(u32)*4);

        if (idx == FOPEN_MAX)   /* unbuffered stdin (as in mfemul) */
        {
            idx = 0;
            sz = 1;
            nr = 1;
        }
        if (idx >= 0 && idx < FOPEN_MAX && handles[idx] != NULL)
            SETREG32(REG_EAX, fread(ptr, sz, nr, handles[idx]));
        else
            SETREG32(REG_EAX, 0);
    }
    else if (val == 23) /* fflush */
    {
        /* ignore for now */
    }
    else if (val == 24) /* setvbuf */
    {
        /* ignore for now */
    }
    else if (val == 40) /* free */
    {
        /* ignore for now */
    }
    else if (val == 7) /* malloc */
    {
        /* they will be doing a single alloc - point them to
           the 3 MiB location */
        SETREG32(REG_EAX, 3 * 1024 * 1024L);
    }
    else if (val == 1)   /* start - launch the guest OS's main() */
    {
        u32 main_addr;
        u32 saved_eip;   /* address of the sentinel CALL instruction */

        main_addr = mem_read32(0x7C);
#if 0
        printf("start: calling main at %08X\n", main_addr);
#endif

        /* Save the current EIP - this is the address of the
           CALL r/m32 instruction that triggered this spec_call.
           The outer loop will add its instruction length (2)
           to this value after we return. */
        saved_eip = cpu.eip;

        /* Build a standard C startup stack frame for main()
           with a return address of 0 so that the inner
           run_emulation loop exits when main() returns. */
        {
            u32 sp = REG32(REG_ESP);
            sp -= 4; mem_write32(sp, 0x84);   /* argv */
            sp -= 4; mem_write32(sp, 0);      /* argc = 0 */
            sp -= 4; mem_write32(sp, 0);      /* return address = 0 -> break */
            SETREG32(REG_ESP, sp);
        }

        cpu.eip = main_addr;
        run_emulation();   /* runs until main() returns to 0 */

#if 0
        printf("main returned, exit code %d\n", REG32(REG_EAX));
#endif

        /* restore the calling context so that the outer loop
           can continue after the CALL instruction */
        cpu.eip = saved_eip;

        /* The outer loop will now do:
               cpu.eip += 2;   (ilen = 2 for 0xFF 0x10)
           which lands exactly on the next instruction.
           We don't need to exit - just fall through. */
    }

    else
    {
        printf("unknown special call %d\n", val);
        exit(EXIT_FAILURE);
    }
}

/* ------------------------------------------------------------------ */
/*  Operand abstraction                                                */
/* ------------------------------------------------------------------ */

typedef enum { OP_NONE, OP_REG, OP_MEM, OP_IMM } op_kind_t;

typedef struct {
    op_kind_t kind;
    int reg;          /* register index, or base register for memory */
    int seg;          /* default segment register */
    int size;         /* 1, 2, or 4 */
    u32 disp;         /* displacement (for memory) */
    int have_disp;
    int index_reg;    /* index register for SIB, -1 if none */
    int scale;        /* scale 1,2,4,8 */
    u32 imm;          /* immediate value */
} operand_t;

static u32 read_operand(const operand_t *op) {
    switch(op->kind) {
        case OP_REG:
            if (op->size == 1) {
                if (op->reg >= REG_AH && op->reg <= REG_BL) {
                    int base = (op->reg - REG_AH) / 2;   /* 0 for AX, 1 for CX, 2 for DX, 3 for BX */
                    if ((op->reg - REG_AH) % 2 == 0) {
                        return REG8H(base);   /* high byte: AH, CH, DH, BH */
                    } else {
                        return REG8L(base);   /* low byte: AL, CL, DL, BL */
                    }
                }
                return 0;  /* fallback */
            } else if (op->size == 2) return REG16(op->reg);
            else return REG32(op->reg);
        case OP_MEM: {
            u32 addr;
            u32 base_val = (op->reg == -1) ? 0 : REG32(op->reg);
            u32 index_val = 0;
            if (op->index_reg != -1)
                index_val = REG32(op->index_reg) * op->scale;
            addr = base_val + index_val + (op->have_disp ? op->disp : 0);
            if (op->size == 1) return mem_read8(addr);
            else if (op->size == 2) return mem_read16(addr);
            else return mem_read32(addr);
        }
        case OP_IMM: return op->imm;
        default: return 0;
    }
}

static void write_operand(const operand_t *op, u32 val) {
    switch(op->kind) {
        case OP_REG:
            if (op->size == 1) {
                if (op->reg >= REG_AH && op->reg <= REG_BL) {
                    int base = (op->reg - REG_AH) / 2;
                    if ((op->reg - REG_AH) % 2 == 0) {
                        SETREG8H(base, val);   /* high byte */
                    } else {
                        SETREG8L(base, val);   /* low byte */
                    }
                }
            } else if (op->size == 2) SETREG16(op->reg, (u16)val);
            else SETREG32(op->reg, val);
            break;
        case OP_MEM: {
            u32 addr;
            u32 base_val = (op->reg == -1) ? 0 : REG32(op->reg);
            u32 index_val = 0;
            if (op->index_reg != -1)
                index_val = REG32(op->index_reg) * op->scale;
            addr = base_val + index_val + (op->have_disp ? op->disp : 0);
            if (op->size == 1) mem_write8(addr, (u8)val);
            else if (op->size == 2) mem_write16(addr, (u16)val);
            else mem_write32(addr, val);
            break;
        }
        default: break;
    }
}

/* Helper to compute the effective address of a memory operand (for debug) */
static u32 get_effective_addr(const operand_t *op) {
    u32 base_val = (op->reg == -1) ? 0 : REG32(op->reg);
    u32 index_val = 0;
    if (op->index_reg != -1)
        index_val = REG32(op->index_reg) * op->scale;
    return base_val + index_val + (op->have_disp ? op->disp : 0);
}

/* ------------------------------------------------------------------ */
/*  Signed 64-bit / 32-bit division (C90 compliant)                    */
/* ------------------------------------------------------------------ */

static void signed_div64(u32 high, u32 low, u32 div, u32 *q, u32 *r) {
    int sign_q;
    u32 abs_high, abs_low, abs_div;
    int i;
    
    sign_q = ((signed long)high < 0) ^ ((signed long)div < 0);
    
    /* absolute value of dividend */
    if ((signed long)high < 0) {
        /* negate 64-bit: -(high:low) = ~high:low + 1 */
        if (low == 0) {
            abs_high = ~high + 1;
            abs_low = 0;
        } else {
            abs_low = -low;
            abs_high = ~high;
        }
    } else {
        abs_high = high;
        abs_low = low;
    }
    abs_div = ((signed long)div < 0) ? -div : div;
    
    if (abs_div == 0) {
        printf("Division by zero\n");
        exit(1);
    }
    /* overflow if quotient won't fit 32 bits */
    if (abs_high >= abs_div) {
        printf("Division overflow\n");
        exit(1);
    }
    
    /* unsigned 64/32 division using shift-and-subtract */
    {
        u32 cur_high = 0;
        u32 cur_low = 0;
        
        for (i = 0; i < 64; i++) {
            /* shift abs_high:abs_low left by 1, bit carried into cur */
            u32 carry = (abs_high >> 31) & 1;
            abs_high = (abs_high << 1) | (abs_low >> 31);
            abs_low = abs_low << 1;
            
            cur_high = (cur_high << 1) | (cur_low >> 31);
            cur_low  = (cur_low << 1) | carry;
            
            if (cur_high >= abs_div) {
                cur_high -= abs_div;
                cur_low |= 1;
            }
        }
        *q = cur_low;
        *r = cur_high;
    }
    
    /* apply sign to quotient */
    if (sign_q) *q = -(signed)*q;
    /* remainder sign is same as dividend */
    if ((signed long)high < 0) *r = -(signed)*r;
}

/* ------------------------------------------------------------------ */
/*  32x32 -> 64 bit unsigned multiply (C90 compliant)                  */
/* ------------------------------------------------------------------ */
static u32 mul32_64(u32 a, u32 b, u32 *lo) {
    u32 a_lo = (u16)a;
    u32 a_hi = a >> 16;
    u32 b_lo = (u16)b;
    u32 b_hi = b >> 16;
    u32 t, w3, w2, w1, k;

    t = a_lo * b_lo;
    w3 = t & 0xFFFFu;
    k  = t >> 16;

    t = a_hi * b_lo + k;
    w2 = t & 0xFFFFu;
    w1 = t >> 16;

    t = a_lo * b_hi + w2;
    k  = t >> 16;

    *lo = (t << 16) | w3;
    return a_hi * b_hi + w1 + k;
}

/* ------------------------------------------------------------------ */
/*  Instruction decode tables                                          */
/* ------------------------------------------------------------------ */

typedef void (*instr_handler_t)(const operand_t *dst, const operand_t *src);

typedef struct {
    u8 opcode;
    int size;
    instr_handler_t handler;
    op_kind_t dst_kind, src_kind;
    int dst_reg, src_reg;
} opcode_info_t;

static void h_mov (const operand_t *d, const operand_t *s);
static void h_add (const operand_t *d, const operand_t *s);
static void h_adc (const operand_t *d, const operand_t *s);
static void h_sub (const operand_t *d, const operand_t *s);
static void h_sbb (const operand_t *d, const operand_t *s);
static void h_cmp (const operand_t *d, const operand_t *s);
static void h_and (const operand_t *d, const operand_t *s);
static void h_or  (const operand_t *d, const operand_t *s);
static void h_xor (const operand_t *d, const operand_t *s);
static void h_test(const operand_t *d, const operand_t *s);
static void h_mul (const operand_t *d, const operand_t *s);
static void h_imul(const operand_t *d, const operand_t *s);
static void h_div (const operand_t *d, const operand_t *s);
static void h_idiv(const operand_t *d, const operand_t *s);
static void h_inc (const operand_t *d, const operand_t *s);
static void h_dec (const operand_t *d, const operand_t *s);
static void h_push(const operand_t *d, const operand_t *s);
static void h_pop (const operand_t *d, const operand_t *s);
static void h_lea (const operand_t *d, const operand_t *s);
static void h_xchg(const operand_t *d, const operand_t *s);
static void h_shl (const operand_t *d, const operand_t *s);
static void h_shr (const operand_t *d, const operand_t *s);
static void h_sar (const operand_t *d, const operand_t *s);
static void h_cld (const operand_t *d, const operand_t *s);
static void h_cli (const operand_t *d, const operand_t *s);
static void h_sti (const operand_t *d, const operand_t *s);
static void h_clc (const operand_t *d, const operand_t *s);
static void h_nop (const operand_t *d, const operand_t *s);
static void h_cwd (const operand_t *d, const operand_t *s);
static void h_leave(const operand_t *d, const operand_t *s);
static void h_movzx(const operand_t *d, const operand_t *s);
static void h_movsx(const operand_t *d, const operand_t *s);
static void h_setcc(const operand_t *d, const operand_t *s);
static void h_imul2(const operand_t *d, const operand_t *s);

/* Group dispatchers */
static void dispatch_group1(const operand_t *dst, const operand_t *src, u8 reg);
static void dispatch_group2(const operand_t *dst, const operand_t *src, u8 reg);
static void dispatch_group3(const operand_t *dst, const operand_t *src, u8 reg);
static void dispatch_group5(const operand_t *dst, const operand_t *src, u8 reg);

static const opcode_info_t opcode_table[] = {
    { 0x00,1,h_add, OP_REG,OP_REG,-1,-1 },
    { 0x01,4,h_add, OP_REG,OP_REG,-1,-1 },
    { 0x02,1,h_add, OP_REG,OP_REG,-1,-1 },
    { 0x03,4,h_add, OP_REG,OP_REG,-1,-1 },
    { 0x04,1,h_add, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x05,4,h_add, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x06,2,h_push,OP_REG,OP_NONE,REG_ES,-1 },
    { 0x07,2,h_pop, OP_REG,OP_NONE,REG_ES,-1 },
    { 0x08,1,h_or,  OP_REG,OP_REG,-1,-1 },
    { 0x09,4,h_or,  OP_REG,OP_REG,-1,-1 },
    { 0x0A,1,h_or,  OP_REG,OP_REG,-1,-1 },
    { 0x0B,4,h_or,  OP_REG,OP_REG,-1,-1 },
    { 0x0C,1,h_or,  OP_REG,OP_IMM,REG_AL,-1 },
    { 0x0D,4,h_or,  OP_REG,OP_IMM,REG_EAX,-1 },
    { 0x0E,2,h_push,OP_REG,OP_NONE,REG_CS,-1 },

    { 0x10,1,h_adc, OP_REG,OP_REG,-1,-1 },
    { 0x11,4,h_adc, OP_REG,OP_REG,-1,-1 },
    { 0x12,1,h_adc, OP_REG,OP_REG,-1,-1 },
    { 0x13,4,h_adc, OP_REG,OP_REG,-1,-1 },
    { 0x14,1,h_adc, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x15,4,h_adc, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x18,1,h_sbb, OP_REG,OP_REG,-1,-1 },
    { 0x19,4,h_sbb, OP_REG,OP_REG,-1,-1 },
    { 0x1A,1,h_sbb, OP_REG,OP_REG,-1,-1 },
    { 0x1B,4,h_sbb, OP_REG,OP_REG,-1,-1 },
    { 0x1C,1,h_sbb, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x1D,4,h_sbb, OP_REG,OP_IMM,REG_EAX,-1 },
    { 0x1E,2,h_push,OP_REG,OP_NONE,REG_DS,-1 },
    { 0x1F,2,h_pop, OP_REG,OP_NONE,REG_DS,-1 },

    { 0x20,1,h_and, OP_REG,OP_REG,-1,-1 },
    { 0x21,4,h_and, OP_REG,OP_REG,-1,-1 },
    { 0x22,1,h_and, OP_REG,OP_REG,-1,-1 },
    { 0x23,4,h_and, OP_REG,OP_REG,-1,-1 },
    { 0x24,1,h_and, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x25,4,h_and, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x28,1,h_sub, OP_REG,OP_REG,-1,-1 },
    { 0x29,4,h_sub, OP_REG,OP_REG,-1,-1 },
    { 0x2A,1,h_sub, OP_REG,OP_REG,-1,-1 },
    { 0x2B,4,h_sub, OP_REG,OP_REG,-1,-1 },
    { 0x2C,1,h_sub, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x2D,4,h_sub, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x30,1,h_xor, OP_REG,OP_REG,-1,-1 },
    { 0x31,4,h_xor, OP_REG,OP_REG,-1,-1 },
    { 0x32,1,h_xor, OP_REG,OP_REG,-1,-1 },
    { 0x33,4,h_xor, OP_REG,OP_REG,-1,-1 },
    { 0x34,1,h_xor, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x35,4,h_xor, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x38,1,h_cmp, OP_REG,OP_REG,-1,-1 },
    { 0x39,4,h_cmp, OP_REG,OP_REG,-1,-1 },
    { 0x3A,1,h_cmp, OP_REG,OP_REG,-1,-1 },
    { 0x3B,4,h_cmp, OP_REG,OP_REG,-1,-1 },
    { 0x3C,1,h_cmp, OP_REG,OP_IMM,REG_AL,-1 },
    { 0x3D,4,h_cmp, OP_REG,OP_IMM,REG_EAX,-1 },

    { 0x40,4,h_inc, OP_REG,OP_NONE,REG_EAX,-1 },
    { 0x41,4,h_inc, OP_REG,OP_NONE,REG_ECX,-1 },
    { 0x42,4,h_inc, OP_REG,OP_NONE,REG_EDX,-1 },
    { 0x43,4,h_inc, OP_REG,OP_NONE,REG_EBX,-1 },
    { 0x44,4,h_inc, OP_REG,OP_NONE,REG_ESP,-1 },
    { 0x45,4,h_inc, OP_REG,OP_NONE,REG_EBP,-1 },
    { 0x46,4,h_inc, OP_REG,OP_NONE,REG_ESI,-1 },
    { 0x47,4,h_inc, OP_REG,OP_NONE,REG_EDI,-1 },

    { 0x48,4,h_dec, OP_REG,OP_NONE,REG_EAX,-1 },
    { 0x49,4,h_dec, OP_REG,OP_NONE,REG_ECX,-1 },
    { 0x4A,4,h_dec, OP_REG,OP_NONE,REG_EDX,-1 },
    { 0x4B,4,h_dec, OP_REG,OP_NONE,REG_EBX,-1 },
    { 0x4C,4,h_dec, OP_REG,OP_NONE,REG_ESP,-1 },
    { 0x4D,4,h_dec, OP_REG,OP_NONE,REG_EBP,-1 },
    { 0x4E,4,h_dec, OP_REG,OP_NONE,REG_ESI,-1 },
    { 0x4F,4,h_dec, OP_REG,OP_NONE,REG_EDI,-1 },

    { 0x50,4,h_push,OP_REG,OP_NONE,REG_EAX,-1 },
    { 0x51,4,h_push,OP_REG,OP_NONE,REG_ECX,-1 },
    { 0x52,4,h_push,OP_REG,OP_NONE,REG_EDX,-1 },
    { 0x53,4,h_push,OP_REG,OP_NONE,REG_EBX,-1 },
    { 0x54,4,h_push,OP_REG,OP_NONE,REG_ESP,-1 },
    { 0x55,4,h_push,OP_REG,OP_NONE,REG_EBP,-1 },
    { 0x56,4,h_push,OP_REG,OP_NONE,REG_ESI,-1 },
    { 0x57,4,h_push,OP_REG,OP_NONE,REG_EDI,-1 },

    { 0x58,4,h_pop, OP_REG,OP_NONE,REG_EAX,-1 },
    { 0x59,4,h_pop, OP_REG,OP_NONE,REG_ECX,-1 },
    { 0x5A,4,h_pop, OP_REG,OP_NONE,REG_EDX,-1 },
    { 0x5B,4,h_pop, OP_REG,OP_NONE,REG_EBX,-1 },
    { 0x5C,4,h_pop, OP_REG,OP_NONE,REG_ESP,-1 },
    { 0x5D,4,h_pop, OP_REG,OP_NONE,REG_EBP,-1 },
    { 0x5E,4,h_pop, OP_REG,OP_NONE,REG_ESI,-1 },
    { 0x5F,4,h_pop, OP_REG,OP_NONE,REG_EDI,-1 },

    { 0x68,4,h_push,OP_IMM,OP_NONE,-1,-1 },
    { 0x6A,4,h_push,OP_IMM,OP_NONE,-1,-1 },

    { 0x80,1,NULL, OP_REG,OP_IMM,-1,-1 },
    { 0x81,4,NULL, OP_REG,OP_IMM,-1,-1 },
    { 0x83,4,NULL, OP_REG,OP_IMM,-1,-1 },

    /* Group 2 shift/rotate */
    { 0xC0,1,NULL, OP_REG,OP_IMM,-1,-1 },  /* Grp2 Eb,Ib */
    { 0xC1,4,NULL, OP_REG,OP_IMM,-1,-1 },  /* Grp2 Ev,Ib */
    { 0xD0,1,NULL, OP_REG,OP_IMM,-1,-1 },  /* Grp2 Eb,1  */
    { 0xD1,4,NULL, OP_REG,OP_IMM,-1,-1 },  /* Grp2 Ev,1  */
    { 0xD2,1,NULL, OP_REG,OP_REG,-1,REG_CL },  /* Grp2 Eb,CL */
    { 0xD3,4,NULL, OP_REG,OP_REG,-1,REG_CL },  /* Grp2 Ev,CL */

    { 0x84,1,h_test,OP_REG,OP_REG,-1,-1 },
    { 0x85,4,h_test,OP_REG,OP_REG,-1,-1 },

    { 0x88,1,h_mov, OP_REG,OP_REG,-1,-1 },
    { 0x89,4,h_mov, OP_REG,OP_REG,-1,-1 },
    { 0x8A,1,h_mov, OP_REG,OP_REG,-1,-1 },
    { 0x8B,4,h_mov, OP_REG,OP_REG,-1,-1 },

    { 0x8D,4,h_lea, OP_REG,OP_MEM,-1,-1 },
    { 0x8E,2,h_mov, OP_REG,OP_REG,-1,-1 },

    { 0x90,4,h_nop, OP_NONE,OP_NONE,-1,-1 },

    { 0x91,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_ECX },
    { 0x92,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_EDX },
    { 0x93,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_EBX },
    { 0x94,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_ESP },
    { 0x95,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_EBP },
    { 0x96,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_ESI },
    { 0x97,4,h_xchg,OP_REG,OP_REG,REG_EAX,REG_EDI },

    { 0x99,4,h_cwd, OP_NONE,OP_NONE,-1,-1 },
    { 0x9C,4,h_push,OP_REG,OP_NONE,-1,-1 },
    { 0x9D,4,h_pop, OP_REG,OP_NONE,-1,-1 },

    { 0xA0,1,h_mov, OP_REG,OP_MEM,REG_AL,-1 },
    { 0xA1,4,h_mov, OP_REG,OP_MEM,REG_EAX,-1 },
    { 0xA2,1,h_mov, OP_MEM,OP_REG,-1,REG_AL },
    { 0xA3,4,h_mov, OP_MEM,OP_REG,-1,REG_EAX },

    { 0xB0,1,h_mov, OP_REG,OP_IMM,REG_AL,-1 },
    { 0xB1,1,h_mov, OP_REG,OP_IMM,REG_CL,-1 },
    { 0xB2,1,h_mov, OP_REG,OP_IMM,REG_DL,-1 },
    { 0xB3,1,h_mov, OP_REG,OP_IMM,REG_BL,-1 },
    { 0xB4,1,h_mov, OP_REG,OP_IMM,REG_AH,-1 },
    { 0xB5,1,h_mov, OP_REG,OP_IMM,REG_CH,-1 },
    { 0xB6,1,h_mov, OP_REG,OP_IMM,REG_DH,-1 },
    { 0xB7,1,h_mov, OP_REG,OP_IMM,REG_BH,-1 },

    { 0xB8,4,h_mov, OP_REG,OP_IMM,REG_EAX,-1 },
    { 0xB9,4,h_mov, OP_REG,OP_IMM,REG_ECX,-1 },
    { 0xBA,4,h_mov, OP_REG,OP_IMM,REG_EDX,-1 },
    { 0xBB,4,h_mov, OP_REG,OP_IMM,REG_EBX,-1 },
    { 0xBC,4,h_mov, OP_REG,OP_IMM,REG_ESP,-1 },
    { 0xBD,4,h_mov, OP_REG,OP_IMM,REG_EBP,-1 },
    { 0xBE,4,h_mov, OP_REG,OP_IMM,REG_ESI,-1 },
    { 0xBF,4,h_mov, OP_REG,OP_IMM,REG_EDI,-1 },

    { 0xC6,1,h_mov, OP_REG,OP_IMM,-1,-1 },
    { 0xC7,4,h_mov, OP_REG,OP_IMM,-1,-1 },

    { 0xF6,1,NULL, OP_REG,OP_IMM,-1,-1 },
    { 0xF7,4,NULL, OP_REG,OP_IMM,-1,-1 },
    { 0xF8,0,h_clc, OP_NONE,OP_NONE,-1,-1 },
    { 0xFA,0,h_cli, OP_NONE,OP_NONE,-1,-1 },
    { 0xFB,0,h_sti, OP_NONE,OP_NONE,-1,-1 },
    { 0xFC,0,h_cld, OP_NONE,OP_NONE,-1,-1 },
    { 0xFF,4,NULL, OP_REG,OP_NONE,-1,-1 },

    { 0,0,NULL, OP_NONE,OP_NONE,-1,-1 }
};

/* Two-byte opcode table (0x0F prefix) */
static const opcode_info_t opcode0F_table[] = {
    { 0xB6,4,h_movzx, OP_REG,OP_REG,-1,-1 },  /* MOVZX r32, r/m8  */
    { 0xB7,4,h_movzx, OP_REG,OP_REG,-1,-1 },  /* MOVZX r32, r/m16 */
    { 0xBE,4,h_movsx, OP_REG,OP_REG,-1,-1 },  /* MOVSX r32, r/m8  */
    { 0xBF,4,h_movsx, OP_REG,OP_REG,-1,-1 },  /* MOVSX r32, r/m16 */
    { 0xAF,4,h_imul2,OP_REG,OP_REG,-1,-1 },    /* IMUL r32, r/m32 */
    /* SETcc (0F 90..0F 9F) */
    { 0x90,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x91,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x92,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x93,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x94,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x95,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x96,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x97,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x98,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x99,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9A,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9B,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9C,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9D,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9E,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0x9F,1,h_setcc, OP_REG,OP_NONE,-1,-1 },
    { 0,0,NULL, OP_NONE,OP_NONE,-1,-1 }
};

/* ------------------------------------------------------------------ */
/*  Decoding the r/m operand from ModR/M (now with SIB support)       */
/* ------------------------------------------------------------------ */

static void decode_rm_operand(u8 modrm, int size, operand_t *op,
                              u8 sib_byte, int have_sib) {
    u8 mod = (modrm >> 6) & 3;
    u8 rm  = modrm & 7;

    op->index_reg = -1;
    op->scale = 1;

    if (mod == 3) {
        op->kind = OP_REG;
        /* Map the 3-bit register number to the correct byte register enum for size==1 */
        if (size == 1) {
            op->reg = byte_reg_lookup[rm];
        } else {
            op->reg = rm;
        }
        op->size = size;
    } else {
        op->kind = OP_MEM;
        op->seg = 0;
        op->size = size;
        op->have_disp = 0;

        if (have_sib) {
            u8 scale_field = (sib_byte >> 6) & 3;
            u8 index_field = (sib_byte >> 3) & 7;
            u8 base_field  = sib_byte & 7;

            op->scale = 1 << scale_field;
            op->index_reg = (index_field == 4) ? -1 : index_field;

            if (base_field == 5 && mod == 0) {
                op->reg = -1;
                op->have_disp = 1;
            } else {
                op->reg = base_field;
                if (mod == 1)      op->have_disp = 1;
                else if (mod == 2) op->have_disp = 1;
            }
        } else {
            op->reg = rm;
            if (mod == 0 && rm == 5) {
                op->reg = -1;
                op->have_disp = 1;
            } else if (mod == 1) {
                op->have_disp = 1;
            } else if (mod == 2) {
                op->have_disp = 1;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Instruction length calculator                                      */
/* ------------------------------------------------------------------ */

static int get_instr_len(u8 opcode, u8 modrm, int imm_bytes,
                         int has_modrm, int is_0f) {
    int len = 1;

    if (is_0f) len++;    /* the 0x0F prefix byte */

    if (has_modrm) {
        len++;
    }
    len += imm_bytes;

    /* Only apply single-byte opcode overrides when NOT a two-byte opcode */
    if (!is_0f) {
        switch (opcode) {
            case 0x68: return 5;    /* push imm32 */
            case 0x6A: return 2;    /* push imm8 */
            case 0xE8: return 5;    /* call rel32 */
            case 0xE9: return 5;    /* jmp rel32 */
            case 0xEB: return 2;    /* jmp short */
            case 0xCD: return 2;    /* int */
            case 0xB8: case 0xB9: case 0xBA: case 0xBB:
            case 0xBC: case 0xBD: case 0xBE: case 0xBF:
                return 5;           /* mov r32, imm32 */
            case 0xA0: case 0xA1: return 5;  /* mov al/ax/eax, moffs */
            case 0xA2: case 0xA3: return 5;  /* mov moffs, al/ax/eax */
        }
    }

    return len;
}

/* ------------------------------------------------------------------ */
/*  Handlers                                                           */
/* ------------------------------------------------------------------ */

static void h_mov(const operand_t *d, const operand_t *s) {
    write_operand(d, read_operand(s));
}
static void h_add(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), b = read_operand(s), res = a + b;
    write_operand(d, res);
    flags_add(a, b, res, d->size);
}
static void h_adc(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), b = read_operand(s) + (flag_cf() ? 1 : 0), res = a + b;
    write_operand(d, res);
    flags_add(a, b, res, d->size);
}
static void h_sub(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), b = read_operand(s), res = a - b;
    write_operand(d, res);
    flags_sub(a, b, res, d->size);
}
static void h_sbb(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), b = read_operand(s) + (flag_cf() ? 1 : 0), res = a - b;
    write_operand(d, res);
    flags_sub(a, b, res, d->size);
}
static void h_cmp(const operand_t *d, const operand_t *s) {
    flags_cmp(read_operand(d), read_operand(s), d->size);
}
static void h_and(const operand_t *d, const operand_t *s) {
    u32 res = read_operand(d) & read_operand(s);
    write_operand(d, res);
    flags_logic(res, d->size);
}
static void h_or(const operand_t *d, const operand_t *s) {
    u32 res = read_operand(d) | read_operand(s);
    write_operand(d, res);
    flags_logic(res, d->size);
}
static void h_xor(const operand_t *d, const operand_t *s) {
    u32 res = read_operand(d) ^ read_operand(s);
    write_operand(d, res);
    flags_logic(res, d->size);
}
static void h_test(const operand_t *d, const operand_t *s) {
    flags_logic(read_operand(d) & read_operand(s), d->size);
}
static void h_mul(const operand_t *d, const operand_t *s) {
    u32 b = read_operand(s);
    if (d->size == 1) {
        u16 res = REG8L(REG_AX) * (u8)b;
        SETREG16(REG_AX, res);
        set_cf(res > 0xFFu); set_of(res > 0xFFu);
    } else if (d->size == 2) {
        u32 res = (u32)REG16(REG_AX) * (u16)b;
        SETREG16(REG_AX, (u16)res);
        SETREG16(REG_DX, (u16)(res >> 16));
        set_cf((res >> 16) != 0); set_of((res >> 16) != 0);
    } else {
        u32 lo, hi;
        hi = mul32_64(REG32(REG_EAX), b, &lo);
        SETREG32(REG_EAX, lo);
        SETREG32(REG_EDX, hi);
        set_cf(hi != 0);
        set_of(hi != 0);
    }
}
static void h_imul(const operand_t *d, const operand_t *s) {
    u32 b = read_operand(s);
    if (d->size == 1) {
        short res = (signed char)REG8L(REG_AX) * (signed char)b;
        SETREG16(REG_AX, (u16)res);
        set_cf(res != (signed char)res); set_of(res != (signed char)res);
    } else if (d->size == 2) {
        long res = (signed short)REG16(REG_AX) * (signed short)b;
        SETREG16(REG_AX, (u16)res);
        SETREG16(REG_DX, (u16)(res >> 16));
        set_cf(res != (signed short)res); set_of(res != (signed short)res);
    } else {
        u32 a = REG32(REG_EAX);
        int sign_a = ((signed long)a < 0);
        int sign_b = ((signed long)b < 0);
        u32 lo, hi;

        u32 abs_a = sign_a ? -a : a;
        u32 abs_b = sign_b ? -b : b;
        hi = mul32_64(abs_a, abs_b, &lo);

        if (sign_a ^ sign_b) {
            if (lo == 0) {
                hi = ~hi + 1;
            } else {
                lo = -lo;
                hi = ~hi;
            }
        }
        SETREG32(REG_EAX, lo);
        SETREG32(REG_EDX, hi);
        {
            u32 sign_ext = ((signed long)lo < 0) ? 0xFFFFFFFFu : 0;
            set_cf(hi != sign_ext);
            set_of(hi != sign_ext);
        }
    }
}
static void h_div(const operand_t *d, const operand_t *s) {
    u32 b = read_operand(s);
    if(!b) { printf("Div by zero\n"); exit(1); }
    if(d->size == 1) {
        u16 a = REG16(REG_AX), q = a/(u8)b, r = a%(u8)b;
        if(q > 0xFF) { printf("Div overflow\n"); exit(1); }
        SETREG16(REG_AX, (r << 8) | q);
    } else if(d->size == 2) {
        u32 a = ((u32)REG16(REG_DX) << 16) | REG16(REG_AX);
        u32 q = a/(u16)b, r = a%(u16)b;
        if(q > 0xFFFF) { printf("Div overflow\n"); exit(1); }
        SETREG16(REG_AX, (u16)q); SETREG16(REG_DX, (u16)r);
    } else {
        u32 high=REG32(REG_EDX), low=REG32(REG_EAX);
        if(high) { printf("64-bit div not impl\n"); exit(1); }
        SETREG32(REG_EAX, low/b); SETREG32(REG_EDX, low%b);
    }
}
static void h_idiv(const operand_t *d, const operand_t *s) {
    u32 b = read_operand(s);
    if(!b) { printf("Div by zero\n"); exit(1); }
    if(d->size == 1) {
        short a = (short)REG16(REG_AX);
        short q = a / (signed char)b;
        short r = a % (signed char)b;
        SETREG16(REG_AX, (u16)((r << 8) | (q & 0xFF)));
    } else if(d->size == 2) {
        long a = ((long)(short)REG16(REG_DX) << 16) | (u16)REG16(REG_AX);
        long q = a / (short)b;
        long r = a % (short)b;
        SETREG16(REG_AX, (u16)q);
        SETREG16(REG_DX, (u16)r);
    } else {
        u32 high = REG32(REG_EDX);
        u32 low  = REG32(REG_EAX);
        u32 q, r;
        signed_div64(high, low, b, &q, &r);
        SETREG32(REG_EAX, q);
        SETREG32(REG_EDX, r);
    }
}
static void h_inc(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), res = a + 1, mask;
    write_operand(d, res);
    mask = (d->size==1)?0xFFu:(d->size==2)?0xFFFFu:0xFFFFFFFFu;
    res &= mask;
    set_zf(res==0); set_sf((res>>(d->size*8-1))&1);
    set_of((a^res)>>(d->size*8-1)&1);
}
static void h_dec(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d), res = a - 1, mask;
    write_operand(d, res);
    mask = (d->size==1)?0xFFu:(d->size==2)?0xFFFFu:0xFFFFFFFFu;
    res &= mask;
    set_zf(res==0); set_sf((res>>(d->size*8-1))&1);
    set_of((a^res)>>(d->size*8-1)&1);
}
static void h_push(const operand_t *d, const operand_t *s) {
    u32 val = (d->kind==OP_REG && d->reg==-1) ? cpu.eflags : read_operand(d);
    u32 sp = REG32(REG_ESP) - 4;
    SETREG32(REG_ESP, sp);
    mem_write32(sp, val);
}
static void h_pop(const operand_t *d, const operand_t *s) {
    u32 sp = REG32(REG_ESP), val = mem_read32(sp);
    SETREG32(REG_ESP, sp + 4);
    if(d->kind==OP_REG && d->reg==-1) cpu.eflags = val;
    else write_operand(d, val);
}
static void h_lea(const operand_t *d, const operand_t *s) {
    u32 addr;
    if (s->index_reg == -1) {
        addr = (s->reg == -1) ? s->disp : REG32(s->reg) + (s->have_disp ? s->disp : 0);
    } else {
        u32 base_val = (s->reg == -1) ? 0 : REG32(s->reg);
        addr = base_val + REG32(s->index_reg) * s->scale + (s->have_disp ? s->disp : 0);
    }
    write_operand(d, addr);
}
static void h_xchg(const operand_t *d, const operand_t *s) {
    u32 tmp = read_operand(d);
    write_operand(d, read_operand(s));
    write_operand(s, tmp);
}
static void h_shl(const operand_t *d, const operand_t *s) {
    u32 val = read_operand(d);
    u8 cnt = (u8)read_operand(s);
    u32 res = val << cnt;
    write_operand(d, res);
    if(cnt==1) set_cf((val>>(d->size*8-1))&1); else set_cf(0);
    set_zf(res==0); set_sf((res>>(d->size*8-1))&1);
}
static void h_shr(const operand_t *d, const operand_t *s) {
    u32 val = read_operand(d);
    u8 cnt = (u8)read_operand(s);
    u32 res = val >> cnt;
    write_operand(d, res);
    if(cnt==1) set_cf(val&1); else set_cf(0);
    set_zf(res==0); set_sf(0);
}
static void h_sar(const operand_t *d, const operand_t *s) {
    u32 val = read_operand(d);
    u8 cnt = (u8)read_operand(s);
    u32 mask = (d->size==1)?0x80u:(d->size==2)?0x8000u:0x80000000u;
    u32 sign = val & mask;
    u32 res = (val >> cnt) | (sign ? (0xFFFFFFFFu << (d->size*8 - cnt)) : 0);
    write_operand(d, res);
    if(cnt==1) set_cf(val&1); else set_cf(0);
    set_zf(res==0); set_sf((res>>(d->size*8-1))&1);
}
static void h_cld(const operand_t *d, const operand_t *s) { cpu.eflags &= ~0x400; }
static void h_cli(const operand_t *d, const operand_t *s) {}
static void h_sti(const operand_t *d, const operand_t *s) {}
static void h_clc(const operand_t *d, const operand_t *s) { set_cf(0); }
static void h_nop(const operand_t *d, const operand_t *s) {}
static void h_cwd(const operand_t *d, const operand_t *s) {
    u32 ax = REG16(REG_AX);
    if(ax & 0x8000u) SETREG16(REG_DX, 0xFFFFu); else SETREG16(REG_DX, 0);
}
static void h_leave(const operand_t *d, const operand_t *s) {
    u32 sp = REG32(REG_EBP);
    SETREG32(REG_ESP, sp);
    SETREG32(REG_EBP, mem_read32(sp));
    SETREG32(REG_ESP, sp + 4);
}
static void h_movzx(const operand_t *d, const operand_t *s) {
    u32 val = read_operand(s);
    write_operand(d, val);
}
static void h_movsx(const operand_t *d, const operand_t *s) {
    u32 val = read_operand(s);
    if (s->size == 1) {
        val = (u32)(signed char)val;
    } else if (s->size == 2) {
        val = (u32)(signed short)val;
    }
    write_operand(d, val);
}
static void h_imul2(const operand_t *d, const operand_t *s) {
    u32 a = read_operand(d);
    u32 b = read_operand(s);
    if (d->size == 1) {
        short res = (signed char)a * (signed char)b;
        write_operand(d, (u16)res & 0xFF);
        set_cf(res != (signed char)res); set_of(res != (signed char)res);
    } else if (d->size == 2) {
        long res = (signed short)a * (signed short)b;
        write_operand(d, (u16)res);
        set_cf(res != (signed short)res); set_of(res != (signed short)res);
    } else {
        int sign_a = ((signed long)a < 0);
        int sign_b = ((signed long)b < 0);
        u32 lo, hi;
        u32 abs_a = sign_a ? -a : a;
        u32 abs_b = sign_b ? -b : b;
        hi = mul32_64(abs_a, abs_b, &lo);
        if (sign_a ^ sign_b) {
            if (lo == 0) {
                hi = ~hi + 1;
            } else {
                lo = -lo;
                hi = ~hi;
            }
        }
        write_operand(d, lo);
        {
            u32 sign_ext = ((signed long)lo < 0) ? 0xFFFFFFFFu : 0;
            set_cf(hi != sign_ext);
            set_of(hi != sign_ext);
        }
    }
}

/* Global to pass the current opcode to h_setcc without changing handler signature */
static u8 g_opcode;

static void h_setcc(const operand_t *d, const operand_t *s) {
    int cond = g_opcode - 0x90;   /* low nibble of the SETcc opcode */
    int val;

    switch (cond) {
        case 0x0: val = flag_of(); break;                     /* SETO  */
        case 0x1: val = !flag_of(); break;                     /* SETNO */
        case 0x2: val = flag_cf(); break;                     /* SETB/NAE */
        case 0x3: val = !flag_cf(); break;                     /* SETNB/AE */
        case 0x4: val = flag_zf(); break;                     /* SETZ/E  */
        case 0x5: val = !flag_zf(); break;                     /* SETNZ/NE */
        case 0x6: val = flag_cf() || flag_zf(); break;        /* SETBE/NA */
        case 0x7: val = !flag_cf() && !flag_zf(); break;       /* SETA/NBE */
        case 0x8: val = flag_sf(); break;                     /* SETS  */
        case 0x9: val = !flag_sf(); break;                     /* SETNS */
        case 0xA: val = flag_of(); break;                     /* SETP/PE */
        case 0xB: val = !flag_of(); break;                     /* SETNP/PO */
        case 0xC: val = flag_sf() != flag_of(); break;         /* SETL/NGE */
        case 0xD: val = flag_sf() == flag_of(); break;         /* SETGE/NL */
        case 0xE: val = flag_zf() || (flag_sf() != flag_of()); break; /* SETLE/NG */
        case 0xF: val = !flag_zf() && (flag_sf() == flag_of()); break; /* SETG/NLE */
        default:  val = 0; break;
    }
    write_operand(d, val ? 1 : 0);
}

/* ------------------------------------------------------------------ */
/*  Group dispatch tables                                              */
/* ------------------------------------------------------------------ */

static void dispatch_group1(const operand_t *dst, const operand_t *src, u8 reg) {
    switch (reg) {
        case 0: h_add(dst, src); break;
        case 1: h_or (dst, src); break;
        case 2: h_adc(dst, src); break;
        case 3: h_sbb(dst, src); break;
        case 4: h_and(dst, src); break;
        case 5: h_sub(dst, src); break;
        case 6: h_xor(dst, src); break;
        case 7: h_cmp(dst, src); break;
    }
}

static void dispatch_group2(const operand_t *dst, const operand_t *src, u8 reg) {
    switch (reg) {
        case 0: { /* ROL */
            u32 val = read_operand(dst);
            u8 cnt = (u8)read_operand(src) & (dst->size*8 - 1);
            if (cnt) {
                u32 res = (val << cnt) | (val >> (dst->size*8 - cnt));
                write_operand(dst, res);
                set_cf(res & 1);
                set_of(0);
            }
            break;
        }
        case 1: { /* ROR */
            u32 val = read_operand(dst);
            u8 cnt = (u8)read_operand(src) & (dst->size*8 - 1);
            if (cnt) {
                u32 res = (val >> cnt) | (val << (dst->size*8 - cnt));
                write_operand(dst, res);
                set_cf((res >> (dst->size*8 - 1)) & 1);
                set_of(0);
            }
            break;
        }
        case 2: printf("RCL not implemented\n"); exit(1);
        case 3: printf("RCR not implemented\n"); exit(1);
        case 4: h_shl(dst, src); break;   /* SHL/SAL */
        case 5: h_shr(dst, src); break;
        case 7: h_sar(dst, src); break;
        default: printf("Unhandled group 2 variant %d\n", reg); exit(1);
    }
}

static void dispatch_group3(const operand_t *dst, const operand_t *src, u8 reg) {
    switch (reg) {
        case 0: h_test(dst, src); break;          /* TEST */
        case 1: /* unused */ break;
        case 2: /* NOT */ break;
        case 3: /* NEG */ break;
        case 4: h_mul(dst, dst); break;           /* MUL */
        case 5: h_imul(dst, dst); break;          /* IMUL */
        case 6: h_div(dst, dst); break;           /* DIV */
        case 7: h_idiv(dst, dst); break;          /* IDIV */
    }
}

static void dispatch_group5(const operand_t *dst, const operand_t *src, u8 reg) {
    switch (reg) {
        case 0: h_inc(dst, src); break;
        case 1: h_dec(dst, src); break;
        case 6: h_push(dst, NULL); break;
        default: printf("Unhandled group 5 variant %d\n", reg); exit(1);
    }
}

/* ------------------------------------------------------------------ */
/*  Main emulation loop                                                */
/* ------------------------------------------------------------------ */

static void run_emulation(void) {
    int i, has_modrm, imm_bytes;
    u8 *ip, opcode;
    const opcode_info_t *entry;
    operand_t dst, src;
    u8 modrm, mod, reg, rm;
    int have_sib, disp_len, ilen;
    u8 sib_byte;
    u32 watching_addr = 0;
    static int rep_prefix = 0;
    static int opsize_prefix = 0;   /* 0x66 operand-size override */
    int is_0f = 0;
    const opcode_info_t *table;
    int table_size;
    int base_off;
    int taken;
    u32 rel, offset, val;
    u32 cx, sp;
    u32 target;
    int df, inc;
    u32 addr;
    operand_t *op_disp;
    int disp_offset;
    int effective_size;  /* size after applying prefixes */

    for (;;) {
        ip = memory + cpu.eip;
        opcode = ip[0];

#if DEBUG
        printf("\nRAW: %02X %02X %02X %02X %02X %02X  instr %02X at EIP=%08X  ",
               ip[0], ip[1], ip[2], ip[3], ip[4], ip[5], opcode, cpu.eip);
        if (watching_addr)
            printf("watch %08X: %02X %02X %02X %02X %02X %02X %02X %02X ",
                   watching_addr,
                   mem_read8(watching_addr), mem_read8(watching_addr+1),
                   mem_read8(watching_addr+2), mem_read8(watching_addr+3),
                   mem_read8(watching_addr+4), mem_read8(watching_addr+5),
                   mem_read8(watching_addr+6), mem_read8(watching_addr+7));
        printf("\neax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X ebp %08X esp %08X\n",
               REG32(REG_EAX), REG32(REG_EBX), REG32(REG_ECX), REG32(REG_EDX),
               REG32(REG_ESI), REG32(REG_EDI), REG32(REG_EBP), REG32(REG_ESP));
#endif

        /* ----- Prefix handling ----- */
        if (opcode == 0xF3) {
            rep_prefix = 1;
            cpu.eip++;
            continue;
        }
        if (opcode == 0x66) {
            opsize_prefix = 1;
            cpu.eip++;
            continue;
        }
        /* (0x67 address-size prefix not yet implemented) */

        /* ----- 0x0F prefix: handle in same iteration ----- */
        if (opcode == 0x0F) {
            is_0f = 1;
            opcode = ip[1];
            base_off = 1;
        } else {
            is_0f = 0;
            base_off = 0;
        }

        /* ----- String instructions (only MOVSD for now) ----- */
        if (!is_0f && opcode == 0xA5) {
            df = (cpu.eflags & 0x400) ? 1 : 0;
            inc = df ? -4 : 4;
            if (rep_prefix) {
                while (REG32(REG_ECX) != 0) {
                    val = mem_read32(REG32(REG_ESI));
                    mem_write32(REG32(REG_EDI), val);
                    SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                    SETREG32(REG_EDI, REG32(REG_EDI) + inc);
                    SETREG32(REG_ECX, REG32(REG_ECX) - 1);
                }
                rep_prefix = 0;
            } else {
                val = mem_read32(REG32(REG_ESI));
                mem_write32(REG32(REG_EDI), val);
                SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                SETREG32(REG_EDI, REG32(REG_EDI) + inc);
            }
            cpu.eip += 1;
            opsize_prefix = 0;
            continue;
        }

        /* ----- String instruction CMPSB ----- */
        if (!is_0f && opcode == 0xA6)
        {
            df = (cpu.eflags & 0x400) ? 1 : 0;
            inc = df ? -1 : 1;
            if (rep_prefix)
            {
                while (REG32(REG_ECX) != 0)
                {
                    u8 v1 = mem_read8(REG32(REG_ESI));
                    u8 v2 = mem_read8(REG32(REG_EDI));
                    flags_sub(v1, v2, v1 - v2, 1);
                    SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                    SETREG32(REG_EDI, REG32(REG_EDI) + inc);
                    SETREG32(REG_ECX, REG32(REG_ECX) - 1);
                    if (!flag_zf()) break;  /* REPE stops on mismatch */
                }
                rep_prefix = 0;
            }
            else
            {
                u8 v1 = mem_read8(REG32(REG_ESI));
                u8 v2 = mem_read8(REG32(REG_EDI));
                flags_sub(v1, v2, v1 - v2, 1);
                SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                SETREG32(REG_EDI, REG32(REG_EDI) + inc);
            }
            cpu.eip += 1;
            opsize_prefix = 0;
            continue;
        }

        /* ----- String instruction MOVSB ----- */
        if (!is_0f && opcode == 0xA4)
        {
            df = (cpu.eflags & 0x400) ? 1 : 0;
            inc = df ? -1 : 1;
            if (rep_prefix)
            {
                while (REG32(REG_ECX) != 0)
                {
                    u8 v = mem_read8(REG32(REG_ESI));
                    mem_write8(REG32(REG_EDI), v);
                    SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                    SETREG32(REG_EDI, REG32(REG_EDI) + inc);
                    SETREG32(REG_ECX, REG32(REG_ECX) - 1);
                }
                rep_prefix = 0;
            }
            else
            {
                u8 v = mem_read8(REG32(REG_ESI));
                mem_write8(REG32(REG_EDI), v);
                SETREG32(REG_ESI, REG32(REG_ESI) + inc);
                SETREG32(REG_EDI, REG32(REG_EDI) + inc);
            }
            cpu.eip += 1;
            opsize_prefix = 0;
            continue;
        }

        /* ----- String instruction STOSD ----- */
        if (!is_0f && opcode == 0xAB)
        {
            df = (cpu.eflags & 0x400) ? 1 : 0;
            inc = df ? -4 : 4;
            if (rep_prefix)
            {
                while (REG32(REG_ECX) != 0)
                {
                    mem_write32(REG32(REG_EDI), REG32(REG_EAX));
                    SETREG32(REG_EDI, REG32(REG_EDI) + inc);
                    SETREG32(REG_ECX, REG32(REG_ECX) - 1);
                }
                rep_prefix = 0;
            }
            else
            {
                mem_write32(REG32(REG_EDI), REG32(REG_EAX));
                SETREG32(REG_EDI, REG32(REG_EDI) + inc);
            }
            cpu.eip += 1;
            opsize_prefix = 0;
            continue;
        }

        /* ----- Control flow handled directly (one-byte opcodes only) ----- */
        if (!is_0f && opcode == 0xE8) {
            rel = mem_read32(cpu.eip + 1);
            sp = REG32(REG_ESP) - 4;
            SETREG32(REG_ESP, sp);
            mem_write32(sp, cpu.eip + 5);
            cpu.eip += 5 + rel;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xE9) {
            rel = mem_read32(cpu.eip + 1);
            cpu.eip += 5 + rel;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xEB) {
            rel = (signed char)ip[1];
            cpu.eip += 2 + rel;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xC3) {
            sp = REG32(REG_ESP);
            cpu.eip = mem_read32(sp);
            SETREG32(REG_ESP, sp + 4);
            if (cpu.eip == 0) break;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xCB) {
            sp = REG32(REG_ESP);
            cpu.eip = mem_read32(sp);
            SETSEGREG(REG_CS, (u16)mem_read32(sp+4));
            SETREG32(REG_ESP, sp + 8);
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode >= 0x70 && opcode <= 0x7F) {
            taken = 0;
            rel = (signed char)ip[1];
            switch (opcode) {
                case 0x70: taken = flag_of(); break;
                case 0x71: taken = !flag_of(); break;
                case 0x72: taken = flag_cf(); break;
                case 0x73: taken = !flag_cf(); break;
                case 0x74: taken = flag_zf(); break;
                case 0x75: taken = !flag_zf(); break;
                case 0x76: taken = flag_cf() || flag_zf(); break;
                case 0x77: taken = !flag_cf() && !flag_zf(); break;
                case 0x78: taken = flag_sf(); break;
                case 0x79: taken = !flag_sf(); break;
                case 0x7A: taken = flag_of(); break;
                case 0x7B: taken = !flag_of(); break;
                case 0x7C: taken = flag_sf() != flag_of(); break;
                case 0x7D: taken = flag_sf() == flag_of(); break;
                case 0x7E: taken = flag_zf() || (flag_sf() != flag_of()); break;
                case 0x7F: taken = !flag_zf() && (flag_sf() == flag_of()); break;
            }
            cpu.eip += taken ? (2 + rel) : 2;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xE2) {
            cx = REG16(REG_CX);
            cx--; SETREG16(REG_CX, (u16)cx);
            cpu.eip += cx ? (2 + (signed char)ip[1]) : 2;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xCD) {
            printf("BIOS interrupt %02X (unhandled)\n", ip[1]);
            cpu.eip += 2;
            opsize_prefix = 0;
            continue;
        }
        if (!is_0f && opcode == 0xF4) {
            printf("HLT -- exiting.\n");
            exit(0);
        }
        if (!is_0f && opcode == 0xC9) {
            h_leave(NULL, NULL);
            cpu.eip += 1;
            opsize_prefix = 0;
            continue;
        }

        /* ----- 0F conditional jumps (0F 8x) with 32-bit displacement ----- */
        if (is_0f && opcode >= 0x80 && opcode <= 0x8F) {
            rel = (signed)mem_read32(cpu.eip + 2);
            taken = 0;
            switch (opcode) {
                case 0x80: taken = flag_of(); break;
                case 0x81: taken = !flag_of(); break;
                case 0x82: taken = flag_cf(); break;
                case 0x83: taken = !flag_cf(); break;
                case 0x84: taken = flag_zf(); break;
                case 0x85: taken = !flag_zf(); break;
                case 0x86: taken = flag_cf() || flag_zf(); break;
                case 0x87: taken = !flag_cf() && !flag_zf(); break;
                case 0x88: taken = flag_sf(); break;
                case 0x89: taken = !flag_sf(); break;
                case 0x8A: taken = flag_of(); break;
                case 0x8B: taken = !flag_of(); break;
                case 0x8C: taken = flag_sf() != flag_of(); break;
                case 0x8D: taken = flag_sf() == flag_of(); break;
                case 0x8E: taken = flag_zf() || (flag_sf() != flag_of()); break;
                case 0x8F: taken = !flag_zf() && (flag_sf() == flag_of()); break;
            }
            if (taken) {
                cpu.eip += 6 + rel;
            } else {
                cpu.eip += 6;
            }
            is_0f = 0;
            opsize_prefix = 0;
            continue;
        }

        /* ----- Determine which table to use ----- */
        table = opcode_table;
        table_size = sizeof(opcode_table)/sizeof(opcode_table[0]);

        if (is_0f) {
            table = opcode0F_table;
            table_size = sizeof(opcode0F_table)/sizeof(opcode0F_table[0]);
        }

        /* ----- Table lookup ----- */
        entry = NULL;
        for (i = 0; i < table_size && (table[i].handler || table[i].opcode); i++) {
            if (table[i].opcode == opcode) {
                entry = &table[i];
                break;
            }
        }
        if (!entry) {
            printf("Unknown opcode %s%02X at EIP=%08X\n", is_0f ? "0F " : "", opcode, cpu.eip);
            exit(1);
        }

        /* Determine effective operand size after prefixes */
        effective_size = entry->size;
        if (opsize_prefix && effective_size == 4) {
            effective_size = 2;   /* 32-bit -> 16-bit */
        }
        /* (future: size 2 -> 4 for 66h in 16-bit mode, not needed here) */

        /* ----- Build operands ----- */
        memset(&dst, 0, sizeof dst); memset(&src, 0, sizeof src);
        dst.kind = OP_NONE; src.kind = OP_NONE;
        if (entry->dst_kind == OP_REG && entry->dst_reg != -1) {
            dst.kind = OP_REG; dst.reg = entry->dst_reg; dst.size = effective_size;
        }
        if (entry->src_kind == OP_REG && entry->src_reg != -1) {
            src.kind = OP_REG; src.reg = entry->src_reg; src.size = effective_size;
        }

        has_modrm = 0;
        have_sib = 0;
        sib_byte = 0;
        modrm = 0;
        mod = 0; reg = 0; rm = 0;
        disp_len = 0;

        /* ----- ModR/M detection ----- */
        if (!is_0f) {
            switch (opcode) {
                case 0x00: case 0x01: case 0x02: case 0x03:
                case 0x08: case 0x09: case 0x0A: case 0x0B:
                case 0x10: case 0x11: case 0x12: case 0x13:
                case 0x18: case 0x19: case 0x1A: case 0x1B:
                case 0x20: case 0x21: case 0x22: case 0x23:
                case 0x28: case 0x29: case 0x2A: case 0x2B:
                case 0x30: case 0x31: case 0x32: case 0x33:
                case 0x38: case 0x39: case 0x3A: case 0x3B:
                case 0x80: case 0x81: case 0x83:
                case 0x84: case 0x85:
                case 0x88: case 0x89: case 0x8A: case 0x8B:
                case 0x8D: case 0x8E:
                case 0xC6: case 0xC7:
                case 0xC0: case 0xC1: case 0xD0: case 0xD1:
                case 0xD2: case 0xD3:
                case 0xF6: case 0xF7:
                case 0xFF:
                    has_modrm = 1;
                    break;
            }
        } else {
            has_modrm = 1;
        }

        if (has_modrm) {
            modrm = ip[1 + base_off];
            mod = (modrm >> 6) & 3;
            reg = (modrm >> 3) & 7;
            rm  = modrm & 7;

            if (rm == 4 && mod != 3) {
                have_sib = 1;
                sib_byte = ip[2 + base_off];
            }

            disp_len = 0;
            if (have_sib) {
                u8 base = sib_byte & 7;
                if (mod == 0 && base == 5)      disp_len = 4;
                else if (mod == 1)              disp_len = 1;
                else if (mod == 2)              disp_len = 4;
            } else {
                if (mod == 0 && rm == 5) disp_len = 4;
                else if (mod == 1)       disp_len = 1;
                else if (mod == 2)       disp_len = 4;
            }

            /* For 0F MOVZX/MOVSX, source is r/m, destination is the reg field */
            if (is_0f && (opcode == 0xB6 || opcode == 0xB7 || opcode == 0xBE || opcode == 0xBF)) {
                int src_size = (opcode == 0xB6 || opcode == 0xBE) ? 1 : 2;
                decode_rm_operand(modrm, src_size, &src, sib_byte, have_sib);
                dst.kind = OP_REG;
                dst.reg = reg;
                dst.size = 4;
            }
            /* For 0F AF: IMUL r32, r/m32 */
            else if (is_0f && opcode == 0xAF) {
                decode_rm_operand(modrm, 4, &src, sib_byte, have_sib);
                dst.kind = OP_REG;
                dst.reg = reg;
                dst.size = 4;
                src.size = 4;
            }
            /* For SETcc (0F 90..0F 9F), destination is r/m, byte-sized */
            else if (is_0f && opcode >= 0x90 && opcode <= 0x9F) {
                decode_rm_operand(modrm, 1, &dst, sib_byte, have_sib);
                dst.size = 1;
                src.kind = OP_NONE;
            }
            /* placeholder for other 0F instructions */
            else if (is_0f) {
                /* nothing yet */
            }
            else {
                /* Standard ModR/M handling - use effective_size */
                switch (opcode) {
                    case 0x00: case 0x01:
                    case 0x08: case 0x09:
                    case 0x10: case 0x11:
                    case 0x18: case 0x19:
                    case 0x20: case 0x21:
                    case 0x28: case 0x29:
                    case 0x30: case 0x31:
                    case 0x38: case 0x39:
                    case 0x84: case 0x85:
                    case 0x88: case 0x89:
                    case 0x8E:
                        decode_rm_operand(modrm, effective_size, &dst, sib_byte, have_sib);
                        src.kind = OP_REG;
                        src.reg = (effective_size == 1) ? byte_reg_lookup[reg] : reg;
                        src.size = effective_size;
                        break;

                    case 0x02: case 0x03:
                    case 0x0A: case 0x0B:
                    case 0x12: case 0x13:
                    case 0x1A: case 0x1B:
                    case 0x22: case 0x23:
                    case 0x2A: case 0x2B:
                    case 0x32: case 0x33:
                    case 0x3A: case 0x3B:
                    case 0x8A: case 0x8B:
                        decode_rm_operand(modrm, effective_size, &src, sib_byte, have_sib);
                        dst.kind = OP_REG;
                        dst.reg = (effective_size == 1) ? byte_reg_lookup[reg] : reg;
                        dst.size = effective_size;
                        break;

                    case 0x8D:
                        decode_rm_operand(modrm, effective_size, &src, sib_byte, have_sib);
                        dst.kind = OP_REG;
                        dst.reg = reg;
                        dst.size = effective_size;
                        break;

                    case 0x80: case 0x81: case 0x83:
                    case 0xC0: case 0xC1: case 0xD0: case 0xD1:
                    case 0xD2: case 0xD3:
                    case 0xC6: case 0xC7:
                    case 0xF6: case 0xF7:
                    case 0xFF:
                        decode_rm_operand(modrm, effective_size, &dst, sib_byte, have_sib);
                        break;
                }
            }

            if (disp_len > 0) {
                op_disp = NULL;
                if (dst.kind == OP_MEM && dst.have_disp) op_disp = &dst;
                else if (src.kind == OP_MEM && src.have_disp) op_disp = &src;
                if (op_disp) {
                    disp_offset = 2 + (have_sib ? 1 : 0) + base_off;
                    if (disp_len == 1) {
                        op_disp->disp = (u32)(signed char)ip[disp_offset];
                    } else {
                        op_disp->disp = ip[disp_offset] | ((u32)ip[disp_offset+1] << 8)
                                      | ((u32)ip[disp_offset+2] << 16) | ((u32)ip[disp_offset+3] << 24);
                    }
                }
            }
        }

        /* Handle moffs instructions (A0, A1, A2, A3) - not 0F */
        if (!is_0f && (opcode == 0xA0 || opcode == 0xA1 || opcode == 0xA2 || opcode == 0xA3)) {
            addr = ip[1] | ((u32)ip[2] << 8) | ((u32)ip[3] << 16) | ((u32)ip[4] << 24);
            if (opcode == 0xA0 || opcode == 0xA1) {
                src.kind = OP_MEM;
                src.reg = -1;
                src.have_disp = 1;
                src.disp = addr;
                src.size = effective_size;
            } else {
                dst.kind = OP_MEM;
                dst.reg = -1;
                dst.have_disp = 1;
                dst.disp = addr;
                dst.size = effective_size;
            }
        }

#if DEBUG
        /* ----- Debug: memory addresses ----- */
        if (dst.kind == OP_MEM) {
            printf("  dst mem addr = %08X\n", get_effective_addr(&dst));
        }
        if (src.kind == OP_MEM) {
            printf("  src mem addr = %08X\n", get_effective_addr(&src));
        }
#endif

        /* ----- Immediate operand handling (using effective_size) ----- */
        imm_bytes = 0;
        if (!is_0f && (entry->dst_kind == OP_IMM || entry->src_kind == OP_IMM)) {
            if (opcode == 0x83 || opcode == 0x6A)
                imm_bytes = 1;
            else if (opcode == 0x80 || opcode == 0xC6)
                imm_bytes = 1;
            else if (opcode == 0x81 || opcode == 0xC7)
                imm_bytes = (effective_size == 2) ? 2 : 4;
            else if (opcode == 0xF6 || opcode == 0xF7) {
                /* Only TEST (reg == 0) has an immediate */
                if (reg == 0)
                    imm_bytes = (opcode == 0xF6) ? 1 : (effective_size == 2 ? 2 : 4);
                else
                    imm_bytes = 0;
            } else if (opcode == 0xC0 || opcode == 0xC1)
                imm_bytes = 1;
            else if (opcode == 0xD0 || opcode == 0xD1)
                imm_bytes = 0;
            else
                imm_bytes = effective_size;

            /* Correct offset: after opcode, ModR/M, SIB (if any), and displacement */
            offset = has_modrm ? (2 + (have_sib ? 1 : 0) + disp_len + base_off) : 1;
            val = ip[offset];
            if (imm_bytes >= 2)
                val |= ((u32)ip[offset+1] << 8);
            if (imm_bytes >= 4)
                val |= ((u32)ip[offset+2] << 16) | ((u32)ip[offset+3] << 24);

            if (opcode == 0x83 || opcode == 0x6A)
                val = (u32)(signed char)val;
            if (opcode == 0xD0 || opcode == 0xD1)
                val = 1;

            /* Only set immediate operands when there actually is an immediate */
            if (imm_bytes > 0) {
                if (entry->dst_kind == OP_IMM) {
                    dst.kind = OP_IMM;
                    dst.imm = val;
                } else {
                    src.kind = OP_IMM;
                    src.imm = val;
                }
            }
        }

        /* ----- Compute total instruction length ----- */
        ilen = get_instr_len(opcode, modrm, imm_bytes, has_modrm, is_0f);
        if (has_modrm) {
            ilen += disp_len;
            if (have_sib) ilen += 1;
        }

        /* ----- Group 5 CALL/JMP handling (not 0F) ----- */
        if (!is_0f && opcode == 0xFF) {
            if (reg == 2) {   /* CALL r/m32 */
                target = read_operand(&dst);
                if (target < 1000) {
                    sp = REG32(REG_ESP) - 4;
                    SETREG32(REG_ESP, sp);
                    spec_call(target);
                    SETREG32(REG_ESP, sp + 4);
                    cpu.eip += ilen;
                } else {
                    sp = REG32(REG_ESP) - 4;
                    SETREG32(REG_ESP, sp);
                    mem_write32(sp, cpu.eip + ilen);
                    cpu.eip = target;
                }
                opsize_prefix = 0;
                continue;
            } else if (reg == 4) { /* JMP r/m32 */
                cpu.eip = read_operand(&dst);
                opsize_prefix = 0;
                continue;
            }
        }

        /* ----- Execute the instruction ----- */
        g_opcode = opcode;
        if (opcode == 0x80 || opcode == 0x81 || opcode == 0x83) {
            dispatch_group1(&dst, &src, reg);
        } else if (opcode == 0xC0 || opcode == 0xC1 ||
                   opcode == 0xD0 || opcode == 0xD1 ||
                   opcode == 0xD2 || opcode == 0xD3) {
            dispatch_group2(&dst, &src, reg);
        } else if (opcode == 0xF6 || opcode == 0xF7) {
            dispatch_group3(&dst, &src, reg);
        } else if (opcode == 0xFF) {
            dispatch_group5(&dst, &src, reg);
        } else if (entry->handler) {
            entry->handler(&dst, &src);
        }

        cpu.eip += ilen;
        is_0f = 0;
        rep_prefix = 0;
        opsize_prefix = 0;
    }

    printf("Emulation ended normally.\n");
}

/* ------------------------------------------------------------------ */
/*  Main program                                                       */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    unsigned char *entry_point;
    unsigned char *p;
    int x;

    if (argc < 2) {
        printf("usage: pb386em <os-exe> [disk-image]\n");
        return 1;
    }

    memory = calloc(MEMSIZE, 1);
    if (!memory) { printf("Out of memory\n"); return 1; }

    /* initialise file-handle table */
    for (x = 0; x < FOPEN_MAX; x++) handles[x] = NULL;
    handles[0] = stdin;
    handles[1] = stdout;
    handles[2] = stderr;

    if (argc >= 3) boot_name = argv[2];

    p = memory + 1024 * 1024;
    /* Pre-fill the stack: the first word is a pointer to the OS structure.
       When the guest entry point is called, it will find this pointer as
       its first argument (the `OS *bios_parm` parameter of __crt0). */
    *((u32 *)p - 1) = 1024 * 1024;
    for (x = 1; x < 257; x++) {
        *(u32 *)p = x;
        p += sizeof(u32);
    }
    *((u32 *)(memory + 1024 * 1024) + 5) = 0x7c;

    /* Set mem_amt to available memory size (total - 3 MiB) */
    *((u32 *)(memory + 1024 * 1024) + 1) = MEMSIZE - 3 * 1024 * 1024L;

    /* Set stdin, stdout, stderr handle indices in the OS structure
       (same layout as mfemul.c) */
    *((u32 *)(memory + 1024 * 1024) + 7)  = FOPEN_MAX;   /* stdin  */
    *((u32 *)(memory + 1024 * 1024) + 8)  = 1;            /* stdout */
    *((u32 *)(memory + 1024 * 1024) + 38) = 2;            /* stderr */

    /* Set cmd_line pointer (offset 12 from OS base) to 0x40 */
    *(u32 *)(memory + 1024 * 1024 + 12) = 0x40;
    /* Copy the hard-coded command line "prog" to address 0x40
       (we omit !BOOT for now to avoid calling fopen). */
    strncpy((char *)memory + 0x40, "prog", 0x3C - 1);
    if (boot_name != NULL) {
        strncat((char *)memory + 0x40, " !BOOT", 0x3C - 1);
    }
    memory[0x40 + 0x3C - 1] = '\0';

    /* Build a minimal argv array at 0x84:
       argv[0] = NULL (0)
    */
    *(u32 *)(memory + 0x84) = 0;      /* argv[0] = NULL */

    printf("about to load\n");
    arbitrary_base = p - memory;
    use_arbitrary = 1;
    if (exeloadDoload(&entry_point, argv[1], &p) != 0) {
        printf("Failed to load %s\n", argv[1]);
        free(memory);
        return 1;
    }

    memset(&cpu, 0, sizeof cpu);
    SETREG32(REG_ESP, 1024 * 1024 - 8);
    cpu.eip = (u32)(entry_point - memory);

    run_emulation();

    printf("Return code = %08X\n", REG32(REG_EAX));
    free(memory);
    return 0;
}
