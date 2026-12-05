#include "diag.h"
#include "lib.h"
#include "uart.h"
#include "mmu.h"
#include "pmm.h"
#include "syscall.h"
#include "fs.h"
#include "elf64.h"
#include "fdt.h"

/* These diagnostics install a scratch address space on the current CPU and
 * touch user VAs directly. A timer IRQ in the middle would schedule the shell
 * away and restore the kernel TTBR0, so the test must run with IRQs masked. */
static inline unsigned long diag_irq_save(void)
{
    unsigned long f;
    __asm__ volatile("mrs %0, daif" : "=r"(f) :: "memory");
    __asm__ volatile("msr daifset, #2" ::: "memory");
    return f;
}
static inline void diag_irq_restore(unsigned long f)
{
    __asm__ volatile("msr daif, %0" :: "r"(f) : "memory");
}

static unsigned long parse_hex(const char *s, int *ok)
{
    unsigned long v=0; int any=0;
    if(s[0]=='0' && (s[1]=='x'||s[1]=='X')) s+=2;
    while(*s){
        char c=*s++;
        unsigned d;
        if(c>='0'&&c<='9') d=c-'0';
        else if(c>='a'&&c<='f') d=10+c-'a';
        else if(c>='A'&&c<='F') d=10+c-'A';
        else break;
        v=(v<<4)|d; any=1;
    }
    if(ok) *ok=any;
    return v;
}

static unsigned long parse_num(const char *s, int *ok)
{
    if(s[0]=='0' && (s[1]=='x'||s[1]=='X')) return parse_hex(s,ok);
    unsigned long v=0; int any=0;
    while(*s>='0'&&*s<='9'){ v=v*10+(*s-'0'); s++; any=1; }
    if(ok) *ok=any;
    return v;
}

void cmd_mem(const char *args)
{
    while(*args==' ') args++;
    if(!*args){ kprintf("mem: usage: mem <addr> [len]\n"); return; }
    char a1[32]={0}, a2[32]={0};
    int i=0; while(args[i] && args[i]!=' ' && i<31){ a1[i]=args[i]; i++; } a1[i]=0;
    while(args[i]==' ') i++;
    int j=0; while(args[i] && args[i]!=' ' && j<31){ a2[j]=args[i]; i++; j++; } a2[j]=0;
    int ok=0; unsigned long addr=parse_num(a1,&ok);
    if(!ok){ kprintf("mem: bad addr\n"); return; }
    unsigned long len=64;
    if(a2[0]){ int ok2=0; len=parse_num(a2,&ok2); if(!ok2) len=64; }
    if(len>256) len=256;
    volatile unsigned char *p=(volatile unsigned char*)addr;
    for(unsigned long off=0; off<len; off+=16){
        kprintf("%lx: ", addr+off);
        for(unsigned long k=0;k<16 && off+k<len;k++) {
            unsigned int b=p[off+k];
            const char *hx="0123456789abcdef";
            uart_putc(hx[(b>>4)&0xF]); uart_putc(hx[b&0xF]); uart_putc(' ');
        }
        uart_putc('\n');
    }
}

void cmd_hexdump(const char *args)
{
    cmd_mem(args);
}

void cmd_memtest(void)
{
    static unsigned int buf[256];
    unsigned int bad=0;
    for(int i=0;i<256;i++) buf[i]=0xA5A50000u + (unsigned)i;
    for(int i=0;i<256;i++) if(buf[i]!=0xA5A50000u + (unsigned)i) bad++;
    for(int i=0;i<256;i++) buf[i]=~buf[i];
    for(int i=0;i<256;i++) if(buf[i]!=~(0xA5A50000u + (unsigned)i)) bad++;
    kprintf("memtest: %s (%u errors, 1KB pattern)\n", bad?"FAIL":"OK", bad);
}

void cmd_mmutest(void)
{
    mmu_as_t a, b;
    void *pa = pmm_alloc_page();
    void *pb = pmm_alloc_page();
    if(!pa || !pb) {
        if(pa) pmm_free_page(pa);
        if(pb) pmm_free_page(pb);
        kprintf("mmutest: FAIL (alloc)\n");
        return;
    }
    kmemset(pa, 0, 4096);
    kmemset(pb, 0, 4096);
    unsigned long va = MMU_USER_VA_BASE;
    if(mmu_as_create(&a, 0) != 0 || mmu_as_create(&b, 0) != 0) {
        if(a.active) mmu_as_destroy(&a);
        if(b.active) mmu_as_destroy(&b);
        pmm_free_page(pa); pmm_free_page(pb);
        kprintf("mmutest: FAIL (AS alloc)\n");
        return;
    }
    int ok = 1;
    if(mmu_as_map(&a, va, (unsigned long)pa, 1, 0) != 0 ||
       mmu_as_map(&b, va, (unsigned long)pb, 1, 0) != 0) ok = 0;

    mmu_as_t *saved = mmu_current_as();
    unsigned long irq_flags = diag_irq_save();
    mmu_as_switch(&a);
    *(volatile unsigned long*)va = 0xAAAA5555UL;
    if(*(volatile unsigned long*)va != 0xAAAA5555UL) ok = 0;
    mmu_as_switch(&b);
    if(*(volatile unsigned long*)va != 0UL) ok = 0; /* must not see task A page */
    *(volatile unsigned long*)va = 0xBBBB6666UL;
    mmu_as_switch(&a);
    if(*(volatile unsigned long*)va != 0xAAAA5555UL) ok = 0;
    mmu_as_switch(saved);
    diag_irq_restore(irq_flags);

    mmu_as_destroy(&a);
    mmu_as_destroy(&b);
    kprintf(ok ? "mmutest: PASS (same VA, different ASID, isolated)\n"
               : "mmutest: FAIL (isolation)\n");
}


void cmd_mmaptest(void)
{
    pmm_stats_t before; pmm_get_stats(&before);
    unsigned int asid_before = mmu_asid_in_use();
    mmu_as_t as;
    if(mmu_as_create(&as, 0) != 0) { kprintf("mmaptest: FAIL (AS alloc)\n"); return; }
    mmu_as_t *saved = mmu_current_as();
    unsigned long irq_flags = diag_irq_save();
    mmu_as_switch(&as);

    int ok = 1;
    unsigned long brk0 = syscall_dispatch(SYS_BRK, 0, 0, 0, 0, (trap_frame_t*)0);
    if(brk0 != MMU_USER_BRK_BASE) ok = 0;
    unsigned long brk1 = brk0 + 3UL * MMU_PAGE_SIZE;
    if(syscall_dispatch(SYS_BRK, brk1, 0, 0, 0, (trap_frame_t*)0) != brk1) ok = 0;
    for(unsigned long p=brk0; p<brk1; p+=MMU_PAGE_SIZE)
        if(!mmu_as_present(&as, p)) ok = 0;
    *(volatile unsigned long*)(brk0 + 2UL*MMU_PAGE_SIZE) = 0xBEEF1234UL;
    if(*(volatile unsigned long*)(brk0 + 2UL*MMU_PAGE_SIZE) != 0xBEEF1234UL) ok = 0;

    unsigned long len = 2UL * MMU_PAGE_SIZE;
    unsigned long va = syscall_dispatch(SYS_MMAP, 0, len, 3, 0, (trap_frame_t*)0);
    if(!va || va < MMU_USER_MMAP_BASE || va >= MMU_USER_MMAP_END) ok = 0;
    else {
        for(unsigned long p=va; p<va+len; p+=MMU_PAGE_SIZE)
            if(!mmu_as_present(&as, p)) ok = 0;
        *(volatile unsigned long*)(va + MMU_PAGE_SIZE) = 0xCAFED00DUL;
        if(*(volatile unsigned long*)(va + MMU_PAGE_SIZE) != 0xCAFED00DUL) ok = 0;
        if(syscall_dispatch(SYS_MUNMAP, va, len, 0, 0, (trap_frame_t*)0) != 0) ok = 0;
        for(unsigned long p=va; p<va+len; p+=MMU_PAGE_SIZE)
            if(mmu_as_present(&as, p)) ok = 0;
    }

    if(syscall_dispatch(SYS_BRK, brk0, 0, 0, 0, (trap_frame_t*)0) != brk0) ok = 0;
    for(unsigned long p=brk0; p<brk1; p+=MMU_PAGE_SIZE)
        if(mmu_as_present(&as, p)) ok = 0;

    mmu_as_switch(saved);
    diag_irq_restore(irq_flags);
    mmu_as_destroy(&as);
    pmm_stats_t after; pmm_get_stats(&after);
    if(after.used != before.used) ok = 0;
    if(mmu_asid_in_use() != asid_before) ok = 0;
    kprintf(ok ? "mmaptest: PASS (brk/mmap/munmap, pages+ASID reclaimed)\n"
               : "mmaptest: FAIL (VA or reclaim)\n");
}

typedef struct __attribute__((packed)) {
    unsigned char ident[16];
    unsigned short type, machine;
    unsigned int version;
    unsigned long entry, phoff, shoff;
    unsigned int flags;
    unsigned short ehsize, phentsize, phnum;
    unsigned short shentsize, shnum, shstrndx;
} test_ehdr_t;

typedef struct __attribute__((packed)) {
    unsigned int type, flags;
    unsigned long offset, vaddr, paddr, filesz, memsz, align;
} test_phdr_t;

static void elftest_hdr(unsigned char *buf, unsigned long entry, unsigned short phnum)
{
    kmemset(buf, 0, 256);
    test_ehdr_t *eh = (test_ehdr_t*)buf;
    eh->ident[0]=0x7f; eh->ident[1]='E'; eh->ident[2]='L'; eh->ident[3]='F';
    eh->ident[4]=2; eh->ident[5]=1; eh->ident[6]=1;
    eh->type=2; eh->machine=183; eh->version=1;
    eh->entry=entry;
    eh->phoff=64; eh->ehsize=64; eh->phentsize=sizeof(test_phdr_t); eh->phnum=phnum;
}

static test_phdr_t *elftest_ph(unsigned char *buf, unsigned int i)
{
    return (test_phdr_t*)(buf + 64 + i*sizeof(test_phdr_t));
}

static int elftest_run(const char *path, unsigned char *buf, unsigned int len)
{
    if(fs_write(path, (const char*)buf, len, 0) != 0) return 1; /* treat write fail as failure */
    int r = elf64_exec_ramfs(path);
    fs_rm(path);
    return r;
}

/* Negative ELF loader tests: each image must be rejected and must not leak
 * pages/ASIDs. Covers filesz>memsz, entry outside an executable segment,
 * entry inside a non-executable segment, and a strict-W^X (RWX) rejection. */
void cmd_elftest(void)
{
    unsigned char buf[256];
    pmm_stats_t before; pmm_get_stats(&before);
    unsigned int asid_before = mmu_asid_in_use();
    mmu_as_t *before_as = mmu_current_as();
    int fails = 0;

    /* 1: second segment has filesz > memsz (malformed). */
    elftest_hdr(buf, MMU_USER_VA_BASE, 2);
    test_phdr_t *p = elftest_ph(buf, 0);
    p->type=1; p->flags=5; p->offset=176; p->vaddr=MMU_USER_VA_BASE;
    p->filesz=8; p->memsz=MMU_PAGE_SIZE; p->align=1;
    p = elftest_ph(buf, 1);
    p->type=1; p->flags=4; p->offset=184; p->vaddr=MMU_USER_VA_BASE + MMU_PAGE_SIZE;
    p->filesz=16; p->memsz=8; p->align=1;
    kmemset(buf + 176, 0x90, 8);
    if(elftest_run("/tmp/badelf0", buf, 200) >= 0) fails++;

    /* 2: entry lies outside every PT_LOAD segment. */
    elftest_hdr(buf, MMU_USER_VA_BASE + 0x2000, 1);
    p = elftest_ph(buf, 0);
    p->type=1; p->flags=5; p->offset=176; p->vaddr=MMU_USER_VA_BASE;
    p->filesz=8; p->memsz=8; p->align=1;
    kmemset(buf + 176, 0x90, 8);
    if(elftest_run("/tmp/badelf1", buf, 200) >= 0) fails++;

    /* 3: entry lies inside a non-executable (RW) segment. */
    elftest_hdr(buf, MMU_USER_VA_BASE + MMU_PAGE_SIZE, 2);
    p = elftest_ph(buf, 0);
    p->type=1; p->flags=5; p->offset=176; p->vaddr=MMU_USER_VA_BASE;
    p->filesz=8; p->memsz=8; p->align=1;
    p = elftest_ph(buf, 1);
    p->type=1; p->flags=4; p->offset=184; p->vaddr=MMU_USER_VA_BASE + MMU_PAGE_SIZE;
    p->filesz=8; p->memsz=8; p->align=1;
    kmemset(buf + 176, 0x90, 8);
    if(elftest_run("/tmp/badelf2", buf, 200) >= 0) fails++;

    /* 4: RWX segment must be rejected (strict W^X), not silently de-Xed. */
    elftest_hdr(buf, MMU_USER_VA_BASE, 1);
    p = elftest_ph(buf, 0);
    p->type=1; p->flags=7; p->offset=176; p->vaddr=MMU_USER_VA_BASE;
    p->filesz=8; p->memsz=8; p->align=1;
    kmemset(buf + 176, 0x90, 8);
    if(elftest_run("/tmp/badelf3", buf, 200) >= 0) fails++;

    pmm_stats_t after; pmm_get_stats(&after);
    int ok = (fails == 0) && (after.used == before.used) &&
             (mmu_asid_in_use() == asid_before) && (mmu_current_as() == before_as);
    kprintf(ok ? "elftest: PASS (bad ELF rejected, no page/ASID leak)\n"
               : "elftest: FAIL (acceptance or rollback leak)\n");
}


void cmd_fdt(void)
{
    unsigned long b = fdt_base(), total = fdt_total_size();
    unsigned long mem = 0, msz = 0;
    kprintf("FDT: base=%lx total=%lu available=%d\n", b, total, fdt_available());
    kprintf("FDT: fw_cfg RAM size=%lu MB\n", fdt_fwcfg_ram_size() / (1024UL*1024UL));
    kprintf("FDT: fw_cfg sig=%x id=%x dir=%x\n", fdt_fwcfg_debug(0x0000), fdt_fwcfg_debug(0x0001), fdt_fwcfg_debug(0x0020));
    if(fdt_memory_range(&mem, &msz) == 0)
        kprintf("FDT: memory %lx..%lx (%lu MB)\n", mem, mem + msz - 1, msz / (1024UL*1024UL));
    else
        kprintf("FDT: no usable /memory reg\n");
}

void cmd_asidtest(void)
{
    static mmu_as_t ases[256];
    unsigned int made = 0;
    unsigned int start_gen = mmu_asid_generation();
    for(unsigned int i=0;i<256;i++) {
        if(mmu_as_create(&ases[i], 0) != 0) break;
        made++;
    }
    unsigned int gen = mmu_asid_generation();
    unsigned int live = mmu_asid_live();
    for(unsigned int i=0;i<made;i++) mmu_as_destroy(&ases[i]);
    unsigned int after = mmu_asid_live();

    int ok = made >= 256 && gen > start_gen && after == 0;
    kprintf("asidtest: %s (made=%u start_gen=%u gen=%u live_before_free=%u live_after=%u)\n",
            ok ? "PASS" : "FAIL", made, start_gen, gen, live, after);
}
