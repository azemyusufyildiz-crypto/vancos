/* VancOs çekirdek B (x86_64): VGA + COM1, ELF64 yükleyici, RAM fs, syscall.
   ARM host üzerinden clang --target=x86_64 ile cross-derlenir. */

#include "ramfs.h"
#include "diskfs.h"
#include "kmalloc.h"
#include "smp.h"
#include "drivers.h"
#include "screen.h"
#include "keyboard.h"
#include "mouse.h"
#include "speaker.h"
#include "net.h"
#include "audio.h"
#include "../../compat/ucabi.h"   /* A ve B ile paylasilan syscall numalari */

void kernel_main(void);
extern void enter_user(unsigned long entry, unsigned long rsp);
extern void syscall_entry(void);
extern void sched_iret(unsigned long *frame);
extern void isr_0(void);
extern void isr_6(void);
extern void isr_13(void);
extern void isr_14(void);
extern void isr_0x20(void);
extern void isr_0x21(void);
extern void isr_0x2c(void);
extern void isr_0x25(void);
extern void ap_isr_0x06(void);
extern void ap_isr_0x0d(void);
extern void ap_isr_0x0e(void);
extern void ap_isr_0x20(void);
extern void ap_isr_0x30(void);
extern void ap_isr_0x31(void);
extern void ap_syscall_entry(void);
extern char syscall_stack_top[];

struct tss64
{
    unsigned int res0;
    unsigned long rsp0, rsp1, rsp2, res1;
    unsigned long ist[7];
    unsigned long res2;
    unsigned short res3, iomap;
} __attribute__((packed));

extern struct tss64 tss;
extern struct tss64 ap_tss;
extern unsigned long ap_kernel_top;   /* usermode.S: AP syscall yigini */
extern unsigned long gdt[];          /* pvh32.S: 0x38/0x40 TSS girisleri */
extern unsigned long pt0[512], pt1[512];  /* pvh32.S: 0-4MB kernel PT'leri */
/* UEFI yolu da pvh32.S'in sayfa tablolarini kullanir; semboller global. */
extern unsigned long pml4[512], pdpt[512], pd[512];
extern unsigned long pd_apic[512], pt_apic[512];  /* smp_trampoline.S */
extern unsigned long pt2[512], pt3[512], pt4[512], pt5[512];
extern unsigned long uefi_fbinfo_ptr;   /* uefi_entry.S: R8'den kaydedilir */

struct uca_fbinfo
{
    unsigned int magic, version;
    unsigned long base, size;
    unsigned int pitch, width, height, bpp, format, reserved;
};

#define UCA_FB_MAGIC 0x55434246UL
static struct uca_fbinfo fb_copy;
static struct uca_fbinfo *fb_info;
static unsigned int fb_pml4_index, fb_pdpt_index;
static int fb_extra_map;   /* 12MB ustu FB icin ek sayfa tablosu kuruldu */
static unsigned long __attribute__((aligned(4096))) fb_pdpt[512];
static unsigned long __attribute__((aligned(4096))) fb_pd[512];

struct idt_gate
{
    unsigned short off_lo, sel, type, off_mid;
    unsigned int off_hi, res;
} __attribute__((packed));

struct idtr
{
    unsigned short limit;
    unsigned long base;
} __attribute__((packed));

#define USER_REGION_LO 0x400000UL     /* toplam user sanal havuzu basi */
#define USER_REGION_HI 0x800000UL     /* 4 surec x 1MB */
#define USER_VBASE(n) (USER_REGION_LO + (unsigned long)(n) * USER_VSPAN)
#define USER_VSPAN    0x100000UL      /* surec basina sanal pencere */
#define USTACK_BASE   0x47F000UL      /* pencere icindeki yigin ofseti */
#define USTACK_OFF    0x7F000UL       /* vbase + USTACK_OFF */
#define ARGV_BASE     0x408000UL      /* argv dizgesinin fiziksel ofseti */
#define HEAP_OFF      0x10000UL       /* brk baslangic ofseti */
#define KSTACK0_TOP   0x1D0000UL   /* BSS/sector_buf disinda, 0-2MB identity icinde */
#define KSTACK1_TOP   0x1D4000UL
#define KSTACK(n)     (KSTACK0_TOP + (unsigned long)(n) * KSTACK_STRIDE)
#define MAX_PROCS     4
#define KSTACK_STRIDE 0x4000UL
#define USER_PAGE_SPAN 0x200000UL     /* surec basina 2MB fiziksel */
#define FRAME_SIZE   152UL       /* 17 qword cerceve + vektor + hata kodu */
#define FRAME_AREA   192UL       /* + CPU'nun 5 qword'I */
#define FRAME_SAFE_OFF 0x2000UL  /* syscall yiginindan uzak, guvenli cerceve */

#define MAX_FDS 4

/* Soket adresi: AF_INET=2, port 2 bayt buyuk-endian, IP 4 bayt.
   Toplam 16 bayt; libc kullanilmadigi icin standart sockaddr_in ile
   ayni alan duzenini kullanan sabit bir yapidir. */
struct sockaddr_in
{
    unsigned short family;
    unsigned char port[2];
    unsigned char ip[4];
    unsigned char pad[8];
} __attribute__((packed));

struct fdent
{
    int file;                    /* RAM fs dizin indeksi, -1 = kapali */
    int disk;                    /* 1 = FAT16 disk dosyasi */
    int sock;                    /* 1 = TCP socket fd */
    unsigned long disk_cluster;  /* disk dosyasinin ilk kumesi */
    unsigned long disk_size;     /* disk dosyasinin bayt uzunlugu */
    unsigned long disk_dirindex; /* 8.3 girdi indeksi (buyume icin) */
    unsigned long disk_dircluster; /* ust dizin kumesi, 0 = kok */
    unsigned long off;           /* dosya icindeki konum */
};

struct proc
{
    unsigned long *frame;
    unsigned long kernel_top;
    unsigned long user_rsp;
    unsigned long cr3;           /* surecin PML4 fiziksel adresi */
    unsigned long vbase;         /* PIE user ELF'in sanal tabani (ASLR) */
    unsigned long phys_off;      /* sanal user -> fiziksel user ofseti */
    unsigned long brk;           /* sanal heap siniri */
    int state;                   /* 1 = kosuyor, 0 = bitti, 2 = wait'te */
    int exit_code;               /* wait için çıkış kodu */
    int parent;                  /* fork eden sürecin indeksi */
    int wait_pid;                /* beklenen çocuk */
    struct fdent fds[MAX_FDS];   /* surec basina dosya tanimlayicilari */
};

static struct proc procs[MAX_PROCS];

/* AP'nin kullanici cercevesi BSP zamanlayicisinin disinda tutulur; Boylece
   fork() icin 4. slot bos kalir ve AP kendi CR3'unu kullanir. */
static struct proc ap_proc;

/* Surec basina sayfa tablolari: PML4 -> PDPT -> PD -> PT(user 4-6MB).
   0-4MB kernel girisleri butun sureclerde ortak (pt0/pt1). */
static unsigned long __attribute__((aligned(4096))) proc_pml4[MAX_PROCS][512];
static unsigned long __attribute__((aligned(4096))) proc_pdpt[MAX_PROCS][512];
static unsigned long __attribute__((aligned(4096))) proc_pd[MAX_PROCS][512];
static unsigned long __attribute__((aligned(4096))) proc_pt_lo[MAX_PROCS][512];
static unsigned long __attribute__((aligned(4096))) proc_pt_hi[MAX_PROCS][512];
static unsigned long __attribute__((aligned(4096))) ap_pml4[512], ap_pdpt[512];
static unsigned long __attribute__((aligned(4096))) ap_pd[512];
static unsigned long __attribute__((aligned(4096))) ap_pt_lo[512], ap_pt_hi[512];
static struct proc *current;
static unsigned long boot_cr3;
extern unsigned long current_user_rsp, current_kernel_top;
extern unsigned long sys_rip, sys_rfl;
static void put_hex(unsigned long v);
static void prepare_user_stack(unsigned long argv_base, const char *name,
                               unsigned long phys_off, unsigned long vbase);

static void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "d"(port));
}

static unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "d"(port));
    return v;
}

/* PIT sayacindan boot zamani entropisi: qemu'da her acilista degisir. */
static unsigned short boot_entropy(void)
{
    unsigned short v;
    outb(0x43, 0x00);             /* latch ch0 count */
    v = inb(0x40);
    v |= (unsigned short)inb(0x40) << 8;
    return v;
}

static volatile int serial_lock;

static unsigned long serial_write(const char *s, unsigned long n)
{
    unsigned long i = 0, fl;

    /* Kesme icinden de cagrildigi icin kilit surenca yerel kesmeleri kapat. */
    __asm__ volatile("pushfq; popq %0" : "=r"(fl));
    __asm__ volatile("cli");
    while (__sync_lock_test_and_set(&serial_lock, 1))
    {
        __asm__ volatile("pause");
    }
    while (i < n)
    {
        /* LSR bit 5 = THRE. 0x3FD bir I/O portu; onceki kod burayi
           bellek gibi okudugu icin UEFI altinda sonsuz donguye giriyordu. */
        while (!(inb(0x3FD) & 0x20))
        {
            __asm__ volatile("pause");
        }
        outb(0x3F8, (unsigned char)s[i]);
        i++;
    }
    __sync_lock_release(&serial_lock);
    __asm__ volatile("pushq %0; popfq" : : "r"(fl));
    return n;
}

static void serial_puts(const char *s)
{
    unsigned long n = 0;
    while (s[n] != '\0')
    {
        n++;
    }
    serial_write(s, n);
}

static void puts(const char *s)
{
    screen_write(s);             /* VGA text sürücüsü üzerinden */
}

static unsigned long kstrlen(const char *s)
{
    unsigned long n = 0;
    while (s[n] != '\0')
    {
        n++;
    }
    return n;
}

/* Kullanici tampunu yalnizca kendi 1MB'lik sanal penceresinde kabul et. */
static int user_range_ok(struct proc *p, unsigned long addr, unsigned long len)
{
    unsigned long end = p->vbase + USER_VSPAN;
    return addr >= p->vbase && addr < end && len <= end - addr;
}

static void kmemcpy(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--)
    {
        *d++ = *s++;
    }
}

static void kmemzero(void *dst, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    while (n--)
    {
        *d++ = 0;
    }
}

static inline void load_cr3(unsigned long cr3)
{
    __asm__ volatile("movq %0, %%cr3" : : "r"(cr3) : "memory");
}

static inline unsigned long read_cr3(void)
{
    unsigned long v;
    __asm__ volatile("movq %%cr3, %0" : "=r"(v));
    return v;
}

static void fast_copy(void *dst, const void *src, unsigned long n)
{
    __asm__ volatile("cld; rep movsb"
                     :
                     : "D"(dst), "S"(src), "c"(n)
                     : "memory");
}

/* Her surece ayri user sayfa tablosu kurar. 0-4MB supervisor haritası
   ortak; 4-6MB sanal aralık surecin kendi fiziksel 2MB'sine gider. */
static void paging_init(void)
{
    unsigned int i, j, base_idx, win[MAX_PROCS], r;
    unsigned short seed = boot_entropy();
    unsigned long (*pt)[512];

    /* Sanal pencereleri rastgele permute et: her surec farkli pencerede,
       ama hangi pencerenin kime ait oldugu her acilista degisir. */
    for (i = 0; i < MAX_PROCS; i++)
    {
        win[i] = i;
    }
    r = (unsigned int)seed ^ ((unsigned int)seed >> 8);
    for (i = MAX_PROCS - 1; i > 0; i--)
    {
        unsigned int k = (r + i * 7U) % (i + 1U), t = win[i];
        win[i] = win[k];
        win[k] = t;
    }

    for (i = 0; i < MAX_PROCS; i++)
    {
        /* Rastgele vbase penceresi -> PD 2/3, ilgili 1MB'lik PT parcasi.
           Fiziksel hedef her zaman surecin kendi 2MB bolgesi. */
        pt = (win[i] < 2) ? &proc_pt_lo[i] : &proc_pt_hi[i];
        base_idx = (win[i] & 1U) * 256U;
        for (j = 0; j < 256; j++)
        {
            (*pt)[base_idx + j] =
                (USER_REGION_LO + i * USER_PAGE_SPAN +
                 ((unsigned long)j << 12)) | 7;
        }
        proc_pd[i][0] = (unsigned long)pt0 | 7;
        proc_pd[i][1] = (unsigned long)pt1 | 7;
        proc_pd[i][2] = (unsigned long)proc_pt_lo[i] | 7;
        proc_pd[i][3] = (unsigned long)proc_pt_hi[i] | 7;
        proc_pdpt[i][0] = (unsigned long)proc_pd[i] | 7;
        proc_pdpt[i][3] = (unsigned long)pd_apic | 7;  /* LAPIC MMIO */
        proc_pml4[i][0] = (unsigned long)proc_pdpt[i] | 7;
        if (fb_extra_map)
        {
            if (fb_pml4_index == 0U)
            {
                proc_pdpt[i][fb_pdpt_index] = (unsigned long)fb_pd | 7;
            }
            else
            {
                proc_pml4[i][fb_pml4_index] = (unsigned long)fb_pdpt | 7;
            }
        }

        procs[i].cr3 = (unsigned long)proc_pml4[i];
        procs[i].vbase = USER_VBASE(win[i]);
        procs[i].phys_off = i * USER_PAGE_SPAN;
        procs[i].brk = procs[i].vbase + HEAP_OFF;
        procs[i].parent = -1;
        procs[i].wait_pid = -1;
        for (j = 0; j < MAX_FDS; j++)
        {
            procs[i].fds[j].file = -1;
            procs[i].fds[j].disk = 0;
            procs[i].fds[j].disk_cluster = 0;
            procs[i].fds[j].disk_size = 0;
            procs[i].fds[j].disk_dirindex = 0;
            procs[i].fds[j].disk_dircluster = 0;
            procs[i].fds[j].off = 0;
        }
    }

    /* AP: BSP'nin 4 slotuna dokunmadan 6-8MB fiziksel bolgeyi kullanir.
       Sanal pencere 3 (0x700000), ozel PML4/PDPT/PD/PT zinciri. */
    pt = &ap_pt_hi;
    base_idx = 256;
    for (j = 0; j < 256; j++)
    {
        (*pt)[base_idx + j] =
            (USER_REGION_LO + (MAX_PROCS - 1U) * USER_PAGE_SPAN +
             ((unsigned long)j << 12)) | 7;
    }
    ap_pd[0] = (unsigned long)pt0 | 7;
    ap_pd[1] = (unsigned long)pt1 | 7;
    ap_pd[2] = (unsigned long)ap_pt_lo | 7;
    ap_pd[3] = (unsigned long)ap_pt_hi | 7;
    ap_pdpt[0] = (unsigned long)ap_pd | 7;
    ap_pdpt[3] = (unsigned long)pd_apic | 7;
    ap_pml4[0] = (unsigned long)ap_pdpt | 7;
    if (fb_extra_map)
    {
        if (fb_pml4_index == 0U)
        {
            ap_pdpt[fb_pdpt_index] = (unsigned long)fb_pd | 7;
        }
        else
        {
            ap_pml4[fb_pml4_index] = (unsigned long)fb_pdpt | 7;
        }
    }
    ap_proc.cr3 = (unsigned long)ap_pml4;
    ap_proc.vbase = USER_VBASE(MAX_PROCS - 1U);
    ap_proc.phys_off = (MAX_PROCS - 1U) * USER_PAGE_SPAN;
    ap_proc.brk = ap_proc.vbase + HEAP_OFF;
    ap_proc.parent = -1;
    ap_proc.wait_pid = -1;
    for (j = 0; j < MAX_FDS; j++)
    {
        ap_proc.fds[j].file = -1;
        ap_proc.fds[j].disk = 0;
        ap_proc.fds[j].disk_cluster = 0;
        ap_proc.fds[j].disk_size = 0;
        ap_proc.fds[j].disk_dirindex = 0;
        ap_proc.fds[j].disk_dircluster = 0;
        ap_proc.fds[j].off = 0;
    }
}

struct elf64_hdr
{
    unsigned char e_ident[16];
    unsigned short e_type;
    unsigned short e_machine;
    unsigned int e_version;
    unsigned long e_entry;
    unsigned long e_phoff;
    unsigned long e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize;
    unsigned short e_phentsize;
    unsigned short e_phnum;
    unsigned short e_shentsize;
    unsigned short e_shnum;
    unsigned short e_shstrndx;
};

struct elf64_phdr
{
    unsigned int p_type;
    unsigned int p_flags;
    unsigned long p_offset;
    unsigned long p_vaddr;
    unsigned long p_paddr;
    unsigned long p_filesz;
    unsigned long p_memsz;
    unsigned long p_align;
};

#define PT_LOAD 1

/* RAM fs'deki ELF'i surecin fiziksel user bolgesine yukler. Sanal adresler
   0x400000..0x600000; fiziksel adres = sanal + phys_off (CR3 bu eslemeyi
   kullanir). Cagri, boot CR3'u (PVH kimlik eşlemesi) hala aktifken yapilir. */
static int load_user_elf(const unsigned char *elf, unsigned long size,
                         unsigned long *entry_out, unsigned long phys_off,
                         unsigned long vbase)
{
    const struct elf64_hdr *h = (const struct elf64_hdr *)elf;
    const struct elf64_phdr *ph;
    unsigned long ph_end;
    unsigned int i;

    if (size < sizeof(struct elf64_hdr))
    {
        return -1;
    }
    if (h->e_ident[0] != 0x7F || h->e_ident[1] != 'E' ||
        h->e_ident[2] != 'L' || h->e_ident[3] != 'F' ||
        h->e_ident[4] != 2 || h->e_ident[5] != 1)
    {
        return -1;
    }
    if ((h->e_type != 2 && h->e_type != 3) || h->e_machine != 62 ||
        h->e_phentsize != 56 || h->e_phnum == 0)
    {
        return -1;
    }
    ph_end = h->e_phoff + (unsigned long)h->e_phnum * h->e_phentsize;
    if (ph_end < h->e_phoff || ph_end > size)
    {
        return -1;
    }

    ph = (const struct elf64_phdr *)(elf + h->e_phoff);
    for (i = 0; i < h->e_phnum; i++)
    {
        unsigned long v = ph[i].p_vaddr;
        unsigned long fs = ph[i].p_filesz;
        unsigned long ms = ph[i].p_memsz;

        if (ph[i].p_type != PT_LOAD)
        {
            continue;
        }
        if (ms == 0 || v + ms > USER_VSPAN || fs > ms ||
            ph[i].p_offset > size || fs > size - ph[i].p_offset)
        {
            return -1;
        }
        kmemcpy((void *)(USER_REGION_LO + phys_off + v),
                elf + ph[i].p_offset, fs);
        kmemzero((void *)(USER_REGION_LO + phys_off + v + fs), ms - fs);
    }

    if (h->e_entry >= USER_VSPAN)
    {
        return -1;
    }
    *entry_out = vbase + h->e_entry;
    return 0;
}

/* Isimle ELF yukleme: önce gömülü RAM fs, sonra gerçek FAT16 disk. */
static int load_named_elf(const char *name, unsigned long *entry_out,
                          unsigned long phys_off, unsigned long vbase)
{
    unsigned int idx;
    unsigned long len = kstrlen(name);
    const unsigned char *data;
    unsigned long size;

    if (ramfs_lookup(name, len, &idx) == 0)
    {
        return load_user_elf(ramfs_data(idx), ramfs_size(idx), entry_out,
                             phys_off, vbase);
    }
    if (diskfs_ready() && diskfs_load_elf(name, len, &data, &size) == 0)
    {
        return load_user_elf(data, size, entry_out, phys_off, vbase);
    }
    return -1;
}

/* fork sonrasi child, ebeveynin sanal tabanini miras alir; buna karsi
   fiziksel sayfalar child'in kendi 2MB bolgesine gelir. Page table'lari
   bu eslesmeye gore yeniden kurariz (CR3 degisimi TLB'yi de temizler). */
static void remap_proc_window(unsigned int idx, unsigned long vbase,
                              unsigned long phys_off)
{
    unsigned int win = (unsigned int)((vbase - USER_REGION_LO) / USER_VSPAN);
    unsigned int base_idx = (win & 1U) * 256U, j;
    unsigned long (*pt)[512];

    kmemzero(proc_pt_lo[idx], 4096);
    kmemzero(proc_pt_hi[idx], 4096);
    pt = (win < 2) ? &proc_pt_lo[idx] : &proc_pt_hi[idx];
    for (j = 0; j < 256; j++)
    {
        (*pt)[base_idx + j] =
            (USER_REGION_LO + phys_off + ((unsigned long)j << 12)) | 7;
    }
}

static struct idt_gate idt[256];
static volatile unsigned long timer_ticks;

/* Kesme cercevesiyle ayni duzende baslangic cercevesi kurar; iretq ring3'e
   donduguunde CPU f[19..23]'ten RIP/CS/RFLAGS/RSP/SS alir. */
static unsigned long *make_frame(struct proc *p, unsigned long entry,
                                 unsigned long ursp)
{
    unsigned long *f = (unsigned long *)(p->kernel_top - FRAME_SAFE_OFF - FRAME_AREA);
    unsigned int i;
    for (i = 0; i < 17; i++)
    {
        f[i] = 0;
    }
    f[17] = 0x20;                /* vektor (kullanilmiyor) */
    f[18] = 0;                   /* hata kodu */
    f[19] = entry;               /* RIP */
    f[20] = 0x33;                /* user code, RPL=3 */
    f[21] = 0x202;               /* RFLAGS: IF=1 */
    f[22] = ursp;                /* user RSP */
    f[23] = 0x2B;                /* user data, RPL=3 */
    return f;
}

/* Kullanici tarafindan kaydedilmis 15 GPR cercevesinden iretq cercevesi kurar.
   fork/wait donusunde RAX'i ayrica belirleriz (0 / çocuk çikis kodu). */
static unsigned long *frame_from_regs(struct proc *p, const unsigned long *regs,
                                      unsigned long rip, unsigned long rfl,
                                      unsigned long rsp, unsigned long rax)
{
    unsigned long *f = (unsigned long *)(p->kernel_top - FRAME_SAFE_OFF - FRAME_AREA);
    unsigned int i;

    for (i = 0; i < 15; i++)
    {
        f[i] = regs[i];
    }
    f[14] = rax;
    f[15] = 0;
    f[16] = 0;
    f[17] = 0x20;
    f[18] = 0;
    f[19] = rip;
    f[20] = 0x33;
    f[21] = rfl;
    f[22] = rsp;
    f[23] = 0x2B;
    return f;
}

/* Round-robin: onceki cerceveyi kaydet, siradaki kosan sureci sec. */
static unsigned long *next_frame(unsigned long *oldframe)
{
    unsigned int idx, n;

    if (oldframe != 0 && current != 0)
    {
        current->frame = oldframe;
    }
    idx = current ? (unsigned int)(current - procs) : (MAX_PROCS - 1);
    for (n = 0; n < MAX_PROCS; n++)
    {
        idx = (idx + 1) % MAX_PROCS;
        if (procs[idx].state == 1)
        {
            current = &procs[idx];
            tss.rsp0 = current->kernel_top;
            current_kernel_top = current->kernel_top;
            current_user_rsp = current->user_rsp;
            load_cr3(current->cr3);   /* adres uzayi degisiyor */
            return current->frame;
        }
    }
    for (;;)                     /* hicbir surec yok: bekle */
    {
        __asm__ volatile("hlt");
    }
}

static void put_hex(unsigned long v)
{
    static const char hex[] = "0123456789abcdef";
    int i;
    for (i = 60; i >= 0; i -= 4)
    {
        serial_write(&hex[(v >> i) & 0xF], 1);
    }
}

/* idt.S ortak cercevesi: [17]=vektor, [18]=hata kodu, [19]=RIP, [20]=CS. */
void isr_dispatch(unsigned long *f)
{
    unsigned long vec = f[17], err = f[18], rip = f[19], cs = f[20];

    if (vec == 0x20)                 /* PIT IRQ0 */
    {
        timer_ticks++;
        if ((timer_ticks % 50) == 0)
        {
            serial_puts("T");        /* ~0.5 saniyede bir */
        }
        if ((timer_ticks % 10) == 0)
        {
            apic_send_ipi(0x31U);    /* AP'ye ~10 Hz IPI (kesme testi) */
        }
        outb(0x20, 0x20);            /* EOI -> master PIC */
        sched_iret(next_frame(f));   /* preemptive round-robin */
    }
    if (vec == 0x21)                 /* IRQ1: PS/2 klavye */
    {
        keyboard_irq();
        outb(0x20, 0x20);            /* EOI -> master */
        sched_iret(f);               /* aynı bağlama dön */
        return;
    }
    if (vec == 0x25)                 /* IRQ5: SB16 16-bit DMA */
    {
        audio_irq();
        outb(0x20, 0x20);            /* EOI -> master */
        sched_iret(f);
        return;
    }
    if (vec == 0x2c)                 /* IRQ12: PS/2 fare */
    {
        mouse_irq();
        outb(0xA0, 0x20);            /* EOI -> slave */
        outb(0x20, 0x20);            /* EOI -> master (cascade) */
        sched_iret(f);
        return;
    }
    if (vec == 14 && cs == 0x33)     /* kullanicidan #PF: izolasyon ihlali */
    {
        serial_puts("\r\nuser #PF pid=");
        put_hex((unsigned long)(current - procs));
        serial_puts(" RIP=");
        put_hex(rip);
        serial_puts(" CR2=");
        {
            unsigned long cr2;
            __asm__ volatile("movq %%cr2, %0" : "=r"(cr2));
            put_hex(cr2);
        }
        serial_puts("\r\n");
        current->state = 0;          /* ihlal eden sureci sonlandir */
        sched_iret(next_frame(0));
    }

    serial_puts("\r\nVancOs exception: vec=");
    put_hex(vec);
    serial_puts(" err=");
    put_hex(err);
    serial_puts(" RIP=");
    put_hex(rip);
    serial_puts(" CS=");
    put_hex(cs);
    serial_puts(" CR2=");
    {
        unsigned long cr2;
        __asm__ volatile("movq %%cr2, %0" : "=r"(cr2));
        put_hex(cr2);
    }
    serial_puts("\r\n");
    for (;;)
    {
        __asm__ volatile("hlt");
    }
}

static void set_idt_gate(unsigned int n, void (*fn)(void))
{
    unsigned long a = (unsigned long)fn;
    idt[n].off_lo = (unsigned short)a;
    idt[n].sel = 0x18;               /* 64-bit kernel code (L=1) */
    idt[n].type = 0x8E00;            /* present, DPL=0, 64-bit interrupt gate */
    idt[n].off_mid = (unsigned short)(a >> 16);
    idt[n].off_hi = (unsigned int)(a >> 32);
    idt[n].res = 0;
}

static void idt_init(void)
{
    struct idtr r;

    kmemzero(idt, sizeof(idt));
    set_idt_gate(0, isr_0);          /* #DE */
    set_idt_gate(6, isr_6);          /* #UD */
    set_idt_gate(13, isr_13);        /* #GP */
    set_idt_gate(14, isr_14);        /* #PF */
    set_idt_gate(0x20, isr_0x20);    /* PIT */
    set_idt_gate(0x21, isr_0x21);    /* PS/2 klavye */
    set_idt_gate(0x2c, isr_0x2c);    /* PS/2 fare */
    set_idt_gate(0x25, isr_0x25);    /* SB16 DMA5 (master IRQ5) */
    r.limit = (unsigned short)(sizeof(idt) - 1);
    r.base = (unsigned long)idt;
    __asm__ volatile("lidt %0" : : "m"(r));

    /* GDT 0x38: 64-bit TSS tanimini C'de kur (linker relokasyonu yerine). */
    {
        unsigned long base = (unsigned long)&tss;
        unsigned long lim = sizeof(struct tss64) - 1;
        /* 64-bit sistem tanimlayicisi: limit[15:0] | base[31:0]<<16 |
           access(0x89)<<40 | base[63:32] (ikinci qword). */
        gdt[7] = lim | ((base & 0xFFFFFFFFUL) << 16) |
                 ((unsigned long long)0x89 << 40);
        gdt[8] = base >> 32;
    }
    tss.rsp0 = (unsigned long)syscall_stack_top;
    __asm__ volatile("ltr %%ax" : : "a"((unsigned short)0x38));
}

static void pic_init(void)
{
    outb(0x20, 0x11);                /* ICW1: init + cascade */
    outb(0xA0, 0x11);
    outb(0x21, 0x20);                /* master IRQ0 -> 0x20 */
    outb(0xA1, 0x28);                /* slave  IRQ8 -> 0x28 */
    outb(0x21, 0x04);                /* ICW3 */
    outb(0xA1, 0x02);
    outb(0x21, 0x01);                /* ICW4: 8086 mode */
    outb(0xA1, 0x01);
    outb(0x21, 0xDE);                /* IRQ0 + IRQ5 (SB16) acik */
    outb(0xA1, 0xFF);
}

static void pit_init(void)
{
    unsigned int d = 1193182UL / 100UL;  /* ~100 Hz */
    outb(0x43, 0x36);                /* ch0,LOB/HIB, mode 3 */
    outb(0x40, (unsigned char)(d & 0xFF));
    outb(0x40, (unsigned char)(d >> 8));
}

static void wrmsr64(unsigned int msr, unsigned long long value)
{
    __asm__ volatile("wrmsr"
                     :
                     : "c"(msr),
                       "a"((unsigned int)value),
                       "d"((unsigned int)(value >> 32)));
}

/* SYSRET: CS = STAR[31:16]+16, SS = STAR[31:16]+8.
   SYSCALL: CS = STAR[47:32],  SS = STAR[47:32]+8.
   Bizim GDT: 0x08/0x10 kernel, 0x28 user data, 0x30 user code. */
static void syscall_init(void)
{
    /* SYSRET: CS = STAR[63:48]+16, SS = STAR[63:48]+8.
       high=0x20 -> CS=0x30 (user code), SS=0x28 (user data).
       SYSCALL: CS = STAR[47:32]=0x08, SS = 0x10. */
    unsigned long long star =
        ((unsigned long long)0x20 << 48) | ((unsigned long long)0x08 << 32);
    wrmsr64(0xC0000081, star);                   /* IA32_STAR */
    wrmsr64(0xC0000082, (unsigned long long)(unsigned long)syscall_entry); /* LSTAR */
    wrmsr64(0xC0000084, 0x200);                  /* FMASK: syscall'da IF=0 */
}

/* Syscall ABI:
   1  = write(fd, buf, len)             -> konsol veya FAT16 disk fd'si
   3  = getpid()                 -> surec indeksi
   4  = gettick()                -> PIT tick sayisi
   5  = brk(addr)                -> yeni sinir / mevcut sinir (addr=0)
   6  = fork()                   -> cocukta 0, ebeveynde cocuk pid
   7  = exec(name, len)          -> RAM fs/disk ELF ile sureci degistir
   8  = wait(pid)                -> cocugun cikis kodu
   9  = open(name, len, flags)   -> RAM fs/disk dosya tanimlayicisi
   10 = read(fd, buf, len)       -> okunan bayt sayisi
   11 = close(fd)
   12 = lseek(fd, off, whence=0)
   13 = create(name, len)       -> yeni FAT16 dosyasi, fd döner
   14 = screen_write(buf, len)  -> VGA text
   15 = screen_clear()
   16 = screen_color(attr)
   17 = beep(freq, ms)          -> PC speaker
   18 = mouse_read(buf[4])
   60 = exit(code) */
long sys_dispatch(unsigned long a1, unsigned long a2, unsigned long a3,
                  unsigned long a4, unsigned long nr)
{
    int me = (int)(current - procs);

    current->user_rsp = current_user_rsp;

    if (nr == UC_SYS_WRITE)                  /* write(fd, buf, len) */
    {
        unsigned long fd = a1, off, n;
        struct diskfs_file df;
        long put;

        if (!user_range_ok(current, a2, a3))
        {
            return -1;
        }
        if (fd >= MAX_FDS)
        {
            return -1;
        }
        /* 0/1/2 geleneksel konsol, ama open() bu yuvalari dosyaya ayirmis
           olabilir: disk bayragi varsa yazma dosyaya gider. */
        if (!current->fds[fd].disk && !current->fds[fd].sock)
        {
            if (fd <= 2U)
            {
                return (long)serial_write((const char *)a2, a3);
            }
            return -1;                        /* RAM fs salt okunur */
        }
        df.cluster = current->fds[fd].disk_cluster;
        df.size = current->fds[fd].disk_size;
        df.dir_index = current->fds[fd].disk_dirindex;
        df.dir_cluster = current->fds[fd].disk_dircluster;
        off = current->fds[fd].off;
        n = a3;
        if (off > df.size)
        {
            return -1;                        /* lseek zaten engeller */
        }
        put = diskfs_write(&df, off, (const void *)a2, n);
        if (put < 0)
        {
            return -1;
        }
        current->fds[fd].disk_size = df.size;
        current->fds[fd].off = off + (unsigned long)put;
        return put;
    }
    if (nr == UC_SYS_GETPID)                  /* getpid */
    {
        return (long)me;
    }
    if (nr == UC_SYS_GETTICK)                  /* gettick */
    {
        return (long)timer_ticks;
    }
    if (nr == UC_SYS_BRK)                  /* brk */
    {
        unsigned long old = current->brk;
        unsigned long p;

        if (a1 == 0)
        {
            return (long)old;
        }
        if (a1 < current->vbase + HEAP_OFF ||
            a1 >= current->vbase + USER_VSPAN)
        {
            return -1;
        }
        /* Syscall sirasinda CR3 bu surecin: sanal adresi kullanmaliyiz. */
        for (p = old & ~0xFFFUL; p < a1; p += 0x1000UL)
        {
            kmemzero((void *)p, 4096);
        }
        current->brk = a1;
        return (long)a1;
    }
    if (nr == UC_SYS_FORK)                  /* fork(): regs -> a4 */
    {
        unsigned long *regs = (unsigned long *)a4;
        unsigned long saved;
        unsigned int ci, j;

        if (!user_range_ok(current, (unsigned long)regs, 15 * 8))
        {
            return -1;
        }
        for (ci = 0; ci < MAX_PROCS; ci++)
        {
            if (procs[ci].state == 0)
            {
                break;
            }
        }
        if (ci == MAX_PROCS)
        {
            return -1;
        }
        /* boot CR3 altinda 0-12MB kimlik esli; fiziksel kopya burada yapilir. */
        saved = read_cr3();
        load_cr3(boot_cr3);
        fast_copy((void *)(USER_REGION_LO + procs[ci].phys_off),
                  (void *)(USER_REGION_LO + current->phys_off),
                  USER_PAGE_SPAN);
        load_cr3(saved);

        procs[ci].kernel_top = KSTACK(ci);
        /* PIE yiginda mutlak donus adresleri var: child ayni sanal tabani
           miras alir, yalniz fiziksel sayfa child'in olur. */
        procs[ci].vbase = current->vbase;
        remap_proc_window(ci, procs[ci].vbase, procs[ci].phys_off);
        procs[ci].user_rsp = current_user_rsp;
        procs[ci].brk = current->brk;
        procs[ci].exit_code = 0;
        procs[ci].parent = me;
        procs[ci].wait_pid = -1;
        procs[ci].state = 1;
        procs[ci].frame = frame_from_regs(&procs[ci], regs, sys_rip, sys_rfl,
                                          current_user_rsp, 0);
        for (j = 0; j < MAX_FDS; j++)
        {
            /* 40 baytlik fdent yapisi icin derleyici memcpy() uretmesin;
               freestanding cekirdekte kmemcpy() kullanilir. */
            kmemcpy(&procs[ci].fds[j], &current->fds[j],
                    sizeof(struct fdent));   /* fork: fd'leri miras al */
        }
        return (long)ci;
    }
    if (nr == UC_SYS_EXEC)                  /* exec(name, len) - RAM fs/disk */
    {
        unsigned int idx;
        unsigned long saved, entry = 0;
        const unsigned char *elf_data = 0;
        unsigned long elf_size = 0;
        int rc;

        if (!user_range_ok(current, a1, a2))
        {
            return -1;
        }
        if (ramfs_lookup((const char *)a1, a2, &idx) == 0)
        {
            elf_data = ramfs_data(idx);
            elf_size = ramfs_size(idx);
        }
        else if (diskfs_ready() &&
                 diskfs_load_elf((const char *)a1, a2,
                                 &elf_data, &elf_size) == 0)
        {
            /* diskden okunan ELF kernel tamponunda (kimlik eslemeli) */
        }
        else
        {
            return -1;
        }

        saved = read_cr3();
        load_cr3(boot_cr3);
        rc = load_user_elf(elf_data, elf_size, &entry,
                           current->phys_off, current->vbase);
        prepare_user_stack(ARGV_BASE, "exec", current->phys_off,
                           current->vbase);
        load_cr3(saved);
        if (rc != 0)
        {
            return -1;
        }

        current->brk = current->vbase + HEAP_OFF;
        current->user_rsp = current->vbase + USTACK_OFF - 32;
        current_user_rsp = current->user_rsp;
        current->frame = make_frame(current, entry, current->user_rsp);
        serial_puts("exec OK\r\n");
        sched_iret(current->frame);
    }
    if (nr == UC_SYS_WAIT)                  /* wait(pid): regs -> a2 */
    {
        unsigned long *regs = (unsigned long *)a2;
        int pid = (int)a1;

        if (pid < 0 || pid >= MAX_PROCS || procs[pid].parent != me ||
            !user_range_ok(current, (unsigned long)regs, 15 * 8))
        {
            return -1;
        }
        if (procs[pid].state == 0)
        {
            return (long)procs[pid].exit_code;
        }
        current->frame = frame_from_regs(current, regs, sys_rip, sys_rfl,
                                         current_user_rsp, 0);
        current->wait_pid = pid;
        current->state = 2;
        sched_iret(next_frame(0));
    }
    /* Socket ABI: AF_INET(2) + SOCK_STREAM(1) + tek TCP oturumu.
       off alani socket icin "connected" bayragi olarak kullanilir. */
    if (nr == UC_SYS_SOCKET)         /* socket(domain, type, protocol) */
    {
        unsigned long fd;

        if (a1 != 2U || a2 != 1U || a3 != 0U)
        {
            return -1;
        }
        for (fd = 0; fd < MAX_FDS; fd++)
        {
            if (current->fds[fd].file < 0 && !current->fds[fd].disk &&
                !current->fds[fd].sock)
            {
                break;
            }
        }
        if (fd == MAX_FDS)
        {
            return -1;
        }
        current->fds[fd].file = -1;
        current->fds[fd].disk = 0;
        current->fds[fd].sock = 1;
        current->fds[fd].off = 0;
        return (long)fd;
    }
    if (nr == UC_SYS_CONNECT)        /* connect(fd, sockaddr, len) */
    {
        struct sockaddr_in *sa;
        unsigned short port;

        if (a1 >= MAX_FDS || !current->fds[a1].sock ||
            !user_range_ok(current, a2, a3) || a3 < sizeof(*sa))
        {
            return -1;
        }
        sa = (struct sockaddr_in *)a2;
        if (sa->family != 2U)
        {
            return -1;
        }
        port = (unsigned short)(((unsigned int)sa->port[0] << 8) |
                                sa->port[1]);
        if (net_tcp_connect(sa->ip, port) != 0)
        {
            return -1;
        }
        current->fds[a1].off = 1;
        return 0;
    }
    if (nr == UC_SYS_SEND)           /* send(fd, buf, len, flags) */
    {
        if (a1 >= MAX_FDS || !current->fds[a1].sock ||
            current->fds[a1].off != 1U || a4 != 0U ||
            !user_range_ok(current, a2, a3))
        {
            return -1;
        }
        return net_tcp_send((const char *)a2, a3);
    }
    if (nr == UC_SYS_RECV)           /* recv(fd, buf, len, flags) */
    {
        if (a1 >= MAX_FDS || !current->fds[a1].sock ||
            current->fds[a1].off != 1U || a4 != 0U ||
            !user_range_ok(current, a2, a3))
        {
            return -1;
        }
        return net_tcp_recv((char *)a2, a3);
    }
    if (nr == UC_SYS_CREATE)         /* create(name, len) - yeni FAT16 dosyasi */
    {
        unsigned long fd;
        struct diskfs_file df;

        if (!diskfs_ready() || !user_range_ok(current, a1, a2) ||
            a2 == 0 || a3 != 0)
        {
            return -1;
        }
        for (fd = 0; fd < MAX_FDS; fd++)
        {
            if (current->fds[fd].file < 0 && !current->fds[fd].disk && !current->fds[fd].sock)
            {
                break;
            }
        }
        if (fd == MAX_FDS || diskfs_create((const char *)a1, a2, &df) != 0)
        {
            return -1;
        }
        current->fds[fd].file = -1;
        current->fds[fd].disk = 1;
        current->fds[fd].disk_cluster = df.cluster;
        current->fds[fd].disk_size = df.size;
        current->fds[fd].disk_dirindex = df.dir_index;
        current->fds[fd].disk_dircluster = df.dir_cluster;
        current->fds[fd].off = 0;
        return (long)fd;
    }
    if (nr == UC_SYS_OPEN)           /* open(name, len, flags) - RAM fs/disk */
    {
        unsigned int idx, fd;
        struct diskfs_file df;

        if (!user_range_ok(current, a1, a2) || a2 == 0 || a3 != 0)
        {
            return -1;
        }
        for (fd = 0; fd < MAX_FDS; fd++)
        {
            if (current->fds[fd].file < 0 && !current->fds[fd].disk && !current->fds[fd].sock)
            {
                break;
            }
        }
        if (fd == MAX_FDS)
        {
            return -1;
        }
        if (ramfs_lookup((const char *)a1, a2, &idx) == 0)
        {
            current->fds[fd].file = (int)idx;
            current->fds[fd].disk = 0;
            current->fds[fd].disk_cluster = 0;
            current->fds[fd].disk_size = 0;
            current->fds[fd].off = 0;
            return (long)fd;
        }
        if (diskfs_ready() &&
            diskfs_lookup((const char *)a1, a2, &df) == 0)
        {
            current->fds[fd].file = -1;
            current->fds[fd].disk = 1;
            current->fds[fd].disk_cluster = df.cluster;
            current->fds[fd].disk_size = df.size;
            current->fds[fd].disk_dirindex = df.dir_index;
            current->fds[fd].disk_dircluster = df.dir_cluster;
            current->fds[fd].off = 0;
            return (long)fd;
        }
        return -1;
    }
    if (nr == UC_SYS_READ)                 /* read(fd, buf, len) */
    {
        unsigned long fd = a1, n, size, off;
        const unsigned char *data;
        struct diskfs_file df;
        long got;

        if (fd >= MAX_FDS || !user_range_ok(current, a2, a3))
        {
            return -1;
        }
        /* fd 0/1/2 dosyaya bağlanmadıysa klavye ring buffer'ından oku. */
        if (fd <= 2U && current->fds[fd].file < 0 && !current->fds[fd].disk)
        {
            return (long)keyboard_read((char *)a2, a3);
        }
        if (current->fds[fd].file < 0 && !current->fds[fd].disk && !current->fds[fd].sock)
        {
            return -1;
        }
        off = current->fds[fd].off;
        if (current->fds[fd].disk)
        {
            df.cluster = current->fds[fd].disk_cluster;
            df.size = current->fds[fd].disk_size;
            df.dir_index = current->fds[fd].disk_dirindex;
            df.dir_cluster = current->fds[fd].disk_dircluster;
            size = df.size;
            if (off >= size)
            {
                return 0;
            }
            n = size - off;
            if (n > a3)
            {
                n = a3;
            }
            /* syscall sirasinda CR3 bu surecin: a2 sanal adresi diskfs
               icinden dogrudan yazilabilir. */
            got = diskfs_read(&df, off, (void *)a2, n);
            if (got < 0)
            {
                return -1;
            }
            current->fds[fd].off = off + (unsigned long)got;
            return got;
        }
        data = ramfs_data((unsigned int)current->fds[fd].file);
        size = ramfs_size((unsigned int)current->fds[fd].file);
        if (off >= size)
        {
            return 0;
        }
        n = size - off;
        if (n > a3)
        {
            n = a3;
        }
        kmemcpy((void *)a2, data + off, n);
        current->fds[fd].off = off + n;
        return (long)n;
    }
    if (nr == UC_SYS_CLOSE)                 /* close(fd) */
    {
        unsigned long fd = a1;

        if (fd >= MAX_FDS ||
            (current->fds[fd].file < 0 && !current->fds[fd].disk && !current->fds[fd].sock))
        {
            return -1;
        }
        if (current->fds[fd].sock)
        {
            net_tcp_close();
        }
        current->fds[fd].file = -1;
        current->fds[fd].disk = 0;
        current->fds[fd].sock = 0;
        current->fds[fd].disk_cluster = 0;
        current->fds[fd].disk_size = 0;
        current->fds[fd].disk_dirindex = 0;
        current->fds[fd].disk_dircluster = 0;
        current->fds[fd].off = 0;
        return 0;
    }
    if (nr == UC_SYS_LSEEK)            /* lseek(fd, off, whence=0) */
    {
        unsigned long fd = a1, size;

        if (fd >= MAX_FDS || a3 != 0 ||
            (current->fds[fd].file < 0 && !current->fds[fd].disk && !current->fds[fd].sock))
        {
            return -1;
        }
        size = current->fds[fd].disk ? current->fds[fd].disk_size
                                     : ramfs_size(
                                           (unsigned int)current->fds[fd].file);
        if (a2 > size)
        {
            return -1;
        }
        current->fds[fd].off = a2;
        return (long)a2;
    }
    if (nr == UC_SYS_EXIT)                 /* exit(code) */
    {
        int i;
        unsigned int fd;

        serial_puts("user exit\r\n");
        for (fd = 0; fd < MAX_FDS; fd++)
        {
            if (current->fds[fd].sock)
            {
                net_tcp_close();
            }
            current->fds[fd].file = -1;
            current->fds[fd].disk = 0;
            current->fds[fd].sock = 0;
            current->fds[fd].disk_cluster = 0;
            current->fds[fd].disk_size = 0;
            current->fds[fd].disk_dirindex = 0;
            current->fds[fd].disk_dircluster = 0;
            current->fds[fd].off = 0;
        }
        current->exit_code = (int)a1;
        for (i = 0; i < MAX_PROCS; i++)
        {
            if (procs[i].state == 2 && procs[i].wait_pid == me)
            {
                procs[i].frame[14] = (unsigned long)current->exit_code;
                procs[i].state = 1;
                procs[i].wait_pid = -1;
            }
        }
        /* Kaynak temizligi: brk sifirlanir, fd'ler kapandi.
           User penceresi bir sonraki exec/load_user_elf tarafindan
           yeniden yazilir; burada kmemzero yapmak CR3/map hassasiyeti
           tasiyor. */
        current->brk = current->vbase + HEAP_OFF;
        current->state = 0;
        sched_iret(next_frame(0));
    }
    if (nr == UC_SYS_SCREEN_WRITE)       /* screen_write(buf, len) */
    {
        if (!user_range_ok(current, a1, a2))
        {
            return -1;
        }
        screen_write_n((const char *)a1, a2);
        return (long)a2;
    }
    if (nr == UC_SYS_SCREEN_CLEAR)       /* screen_clear() */
    {
        screen_clear();
        return 0;
    }
    if (nr == UC_SYS_SCREEN_COLOR)       /* screen_color(attr) */
    {
        screen_set_attr((unsigned char)a1);
        return 0;
    }
    if (nr == UC_SYS_BEEP)               /* beep(freq, ms) */
    {
        speaker_beep((unsigned int)a1, (unsigned int)a2);
        return 0;
    }
    if (nr == UC_SYS_MOUSE_READ)         /* mouse_read(buf[4]) */
    {
        unsigned char m[4];

        if (!user_range_ok(current, a1, 4U))
        {
            return -1;
        }
        mouse_read(m);
        kmemcpy((void *)a1, m, 4U);
        return 4;
    }
    if (nr == UC_SYS_DEFRAG)
    {
        if (!diskfs_ready())
        {
            return -1;
        }
        return diskfs_defrag();
    }
    if (nr == UC_SYS_MKDIR || nr == UC_SYS_UNLINK ||
        nr == UC_SYS_RMDIR)              /* FAT16 dizin/dosya islemleri */
    {
        if (!diskfs_ready() || !user_range_ok(current, a1, a2) ||
            a2 == 0 || a2 > 64U || a3 != 0)
        {
            return -1;
        }
        if (nr == UC_SYS_MKDIR)
        {
            return diskfs_mkdir((const char *)a1, a2);
        }
        if (nr == UC_SYS_UNLINK)
        {
            return diskfs_unlink((const char *)a1, a2);
        }
        return diskfs_rmdir((const char *)a1, a2);
    }
    return -1;
}

/* ------------------------- AP (ikinci CPU) ring3 -------------------------
   AP kendi GDT/TSS/IDT'sini ve LSTAR/MSR'lerini kurar; BSP'nin global
   current/scheduler durumuna dokunmaz. Kullanici kodu ap_proc adres
   uzayinda, BSP'nin 0/1/2 surecleriyle ayni anda calisir. */
static struct idt_gate ap_idt[256];
static struct idtr ap_idtr;

static void ap_set_idt_gate(unsigned int n, void (*fn)(void))
{
    unsigned long a = (unsigned long)fn;

    ap_idt[n].off_lo = (unsigned short)a;
    ap_idt[n].sel = 0x18;               /* 64-bit kernel code */
    ap_idt[n].type = 0x8E00;            /* present, interrupt gate */
    ap_idt[n].off_mid = (unsigned short)(a >> 16);
    ap_idt[n].off_hi = (unsigned int)(a >> 32);
    ap_idt[n].res = 0;
}

static int ap_user_allowed_syscall(unsigned long nr)
{
    return nr == UC_SYS_WRITE || nr == UC_SYS_GETPID || nr == UC_SYS_GETTICK ||
           nr == UC_SYS_EXIT || nr == UC_SYS_SCREEN_WRITE ||
           nr == UC_SYS_SCREEN_CLEAR || nr == UC_SYS_SCREEN_COLOR ||
           nr == UC_SYS_BEEP;
}

long ap_sys_dispatch(unsigned long a1, unsigned long a2, unsigned long a3,
                     unsigned long a4, unsigned long nr)
{
    (void)a4;

    if (nr == UC_SYS_WRITE)              /* write(fd, buf, len) */
    {
        if (a1 > 2U || !user_range_ok(&ap_proc, a2, a3))
        {
            return -1;
        }
        return (long)serial_write((const char *)a2, a3);
    }
    if (nr == UC_SYS_GETPID)
    {
        return 3;                        /* AP'nin ozel surec slotsu */
    }
    if (nr == UC_SYS_GETTICK)
    {
        return (long)ap_ticks;           /* AP'ye gelen IPI sayaci */
    }
    if (nr == UC_SYS_SCREEN_WRITE)
    {
        if (!user_range_ok(&ap_proc, a1, a2))
        {
            return -1;
        }
        screen_write_n((const char *)a1, a2);
        return (long)a2;
    }
    if (nr == UC_SYS_SCREEN_CLEAR)
    {
        screen_clear();
        return 0;
    }
    if (nr == UC_SYS_SCREEN_COLOR)
    {
        screen_set_attr((unsigned char)a1);
        return 0;
    }
    if (nr == UC_SYS_BEEP)
    {
        speaker_beep((unsigned int)a1, (unsigned int)a2);
        return 0;
    }
    if (nr == UC_SYS_EXIT)               /* exit: AP user done */
    {
        serial_puts("AP user exit\r\n");
        for (;;)
        {
            __asm__ volatile("hlt");
        }
    }
    if (!ap_user_allowed_syscall(nr))
    {
        serial_puts("AP syscall denied nr=");
        put_hex(nr);
        serial_puts("\r\n");
    }
    return -1;
}

void ap_isr_dispatch(unsigned long *f)
{
    unsigned long vec = f[17];

    if (vec != 0x20U && vec != 0x30U && vec != 0x31U && vec != 0xFFU)
    {
        serial_puts("APFAULT vec=");
        put_hex(vec);
        serial_puts(" RIP=");
        put_hex(f[19]);
        serial_puts(" CS=");
        put_hex(f[20]);
        serial_puts(" CR2=");
        {
            unsigned long cr2;
            __asm__ volatile("movq %%cr2, %0" : "=r"(cr2));
            put_hex(cr2);
        }
        serial_puts("\r\n");
        for (;;)
        {
            __asm__ volatile("hlt");
        }
    }
    if (vec == 0x20U || vec == 0x30U || vec == 0x31U || vec == 0xFFU)
    {
        ap_ticks++;
        if (vec == 0x20U)                /* PIT'ten AP'ye dusen IRQ0 */
        {
            outb(0x20, 0x20);            /* master PIC EOI */
        }
        else
        {
            ap_lapic_eoi();              /* LAPIC timer / spurious */
        }
        sched_iret(f);                   /* ayni cerceveye, scheduler degil */
    }
    for (;;)
    {
        __asm__ volatile("hlt");
    }
}

void ap_user_start(void)
{
    struct idtr gr;
    unsigned long base, lim;

    /* GDT 0x48: AP TSS (ikinci qword gdt[10]). */
    base = (unsigned long)&ap_tss;
    lim = sizeof(ap_tss) - 1UL;
    gdt[9] = lim | ((base & 0xFFFFFFFFUL) << 16) |
             ((unsigned long long)0x89 << 40);
    gdt[10] = base >> 32;
    ap_tss.rsp0 = ap_proc.kernel_top;
    gr.limit = (unsigned short)(11UL * 8UL - 1UL);
    gr.base = (unsigned long)gdt;
    __asm__ volatile("lgdt %0" : : "m"(gr));
    __asm__ volatile("ltr %%ax" : : "a"((unsigned short)0x48));

    kmemzero(ap_idt, sizeof(ap_idt));
    ap_set_idt_gate(0x06, ap_isr_0x06);  /* #UD */
    ap_set_idt_gate(0x0D, ap_isr_0x0d);  /* #GP */
    ap_set_idt_gate(0x0E, ap_isr_0x0e);  /* #PF */
    ap_set_idt_gate(0x20, ap_isr_0x20);  /* PIT */
    ap_set_idt_gate(0x30, ap_isr_0x30);  /* LAPIC timer */
    ap_set_idt_gate(0x31, ap_isr_0x31);  /* BSP -> AP IPI */
    ap_set_idt_gate(0xFF, ap_isr_0x30);  /* spurious */
    ap_idtr.limit = (unsigned short)(sizeof(ap_idt) - 1);
    ap_idtr.base = (unsigned long)ap_idt;
    __asm__ volatile("lidt %0" : : "m"(ap_idtr));

    /* AP syscall: ayni STAR/FMASK, farkli LSTAR. */
    {
        unsigned long long star =
            ((unsigned long long)0x20 << 48) |
            ((unsigned long long)0x08 << 32);
        wrmsr64(0xC0000081, star);
        wrmsr64(0xC0000082, (unsigned long long)(unsigned long)ap_syscall_entry);
        wrmsr64(0xC0000084, 0x200);
    }

    load_cr3(ap_proc.cr3);              /* APIC MMIO bu CR3'te de var */
    ap_lapic_init();                     /* BSP IPI'lerini alabilmek icin */
    ap_kernel_top = ap_proc.kernel_top;
    serial_puts("AP ring3: TSS/IDT/syscall/IPI IRQ OK\r\n");
    sched_iret(ap_proc.frame);          /* ring3'e gecer, donmez */
}

static void prepare_user_stack(unsigned long argv_base, const char *name,
                               unsigned long phys_off, unsigned long vbase)
{
    unsigned long n = 0;
    unsigned long *sp = (unsigned long *)(USTACK_BASE + phys_off);

    while (name[n] != '\0')
    {
        n++;
    }
    n++;
    kmemcpy((void *)(argv_base + phys_off), name, n);
    *--sp = 1;                    /* argc */
    *--sp = vbase + (argv_base - USER_REGION_LO);  /* sanal argv[0] */
    *--sp = 0;                    /* argv NULL */
    *--sp = 0;                    /* envp NULL */
}

/* UEFI'den gelen gerçek çekirdek için PVH stub'ının yaptığı kurulumun
   long-mode karşılığı: kimlik eşlemesi, GDT, syscall MSR'leri. QEMU/PVH
   yolu pvh32.S'i kullandığı için etkilenmez. */
void kernel_uefi_init(void)
{
    struct idtr gr;
    unsigned long i;

    pml4[0] = (unsigned long)pdpt | 7;
    pdpt[0] = (unsigned long)pd | 7;
    pd[0] = (unsigned long)pt0 | 7;
    pd[1] = (unsigned long)pt1 | 7;
    pd[2] = (unsigned long)pt2 | 7;
    pd[3] = (unsigned long)pt3 | 7;
    pd[4] = (unsigned long)pt4 | 7;
    pd[5] = (unsigned long)pt5 | 7;

    for (i = 0; i < 512; i++)
    {
        pt0[i] = ((i << 12) | 3);                       /* 0-2MB kernel */
        pt1[i] = ((0x200000UL + (i << 12)) | 3);         /* 2-4MB kernel */
        pt2[i] = ((0x400000UL + (i << 12)) | 7);         /* 4-6MB user */
        pt3[i] = ((0x600000UL + (i << 12)) | 7);         /* 6-8MB user */
        pt4[i] = ((0x800000UL + (i << 12)) | 3);         /* 8-10MB kopya */
        pt5[i] = ((0xA00000UL + (i << 12)) | 3);         /* 10-12MB */
    }

    /* UEFI GOP framebuffer'ını 2MB'lık sayfalarla hem boot CR3'üne hem
       (paging_init sonrası) her sürecin CR3'üne eşliyoruz. */
    if (uefi_fbinfo_ptr != 0UL)
    {
        struct uca_fbinfo *fb = (struct uca_fbinfo *)uefi_fbinfo_ptr;

        if (fb->magic == UCA_FB_MAGIC && fb->version == 1U &&
            fb->base != 0UL && fb->size != 0UL && fb->bpp == 32U)
        {
            unsigned long base = fb->base & ~0x1FFFFFUL;
            unsigned long p4 = (base >> 39UL) & 0x1FFUL;
            unsigned long p3 = (base >> 30UL) & 0x1FFUL;
            unsigned long p2 = (base >> 21UL) & 0x1FFUL;

            /* UEFI belleği ExitBootServices sonrası kernal adres uzayında
               eşli olmayabilir; yapıyı kendi .data'mıza kopyalıyoruz. */
            kmemcpy(&fb_copy, fb, sizeof(fb_copy));
            fb_info = &fb_copy;
            fb_pml4_index = (unsigned int)p4;
            fb_pdpt_index = (unsigned int)p3;
            /* 0-12MB zaten pt0..pt5 ile kimlik eşlemeli. OVMF/VGA
               framebuffer'u 0x300000 gibi dusuk bir adreste olabilir;
               pdpt[0]'i ezmek kimlik eşlemesini bozar. */
            if (base >= 0xC00000UL)
            {
                if (p4 == 0UL)
                {
                    pdpt[p3] = (unsigned long)fb_pd | 7UL;
                }
                else
                {
                    pml4[p4] = (unsigned long)fb_pdpt | 7UL;
                    fb_pdpt[p3] = (unsigned long)fb_pd | 7UL;
                }
                for (i = 0; i < 4UL; i++)
                {
                    fb_pd[p2 + i] = (base + i * 0x200000UL) | 0x83UL;
                }
                fb_extra_map = 1;
            }
        }
    }
    load_cr3((unsigned long)pml4);
    if (fb_info != 0)
    {
        volatile unsigned int *p;

        screen_fb_init(fb_info->base, fb_info->pitch, fb_info->width,
                       fb_info->height, fb_info->bpp);
        p = (volatile unsigned int *)
            (fb_info->base + 40UL * fb_info->pitch + 40UL * 4UL);
        serial_puts(screen_fb_active() && *p == 0x00FF0000UL
                        ? "FB OK: GOP framebuffer aktif, pixel readback\r\n"
                        : "FB BAD: GOP framebuffer readback failed\r\n");
    }

    gr.limit = (unsigned short)(9UL * 8UL - 1UL);
    gr.base = (unsigned long)gdt;
    __asm__ volatile("lgdt %0" : : "m"(gr));
}

/* CS/DS ve SCE, uefi_entry.S'de GDT yuklendikten sonra ayarlanir. */
void kernel_uefi_go(void)
{
    kernel_main();
}

void kernel_main(void)
{
    static const char *names[3] = {"userprog", "userprog2", "userbad"};
    unsigned long entry = 0, ap_entry = 0;
    unsigned int slot;

    screen_init();
    puts("VancOs x64 cekirdegi - ikizlerden B");
    serial_puts("VancOs x64 kernel: boot OK (VGA + COM1)\r\n");
    boot_cr3 = read_cr3();        /* PVH kimlik eşlemesi (fork/exec icin) */

    idt_init();
    pic_init();
    pit_init();
    drivers_init();              /* VGA/TR-Q klavye/PS2 fare/PC speaker */
    serial_puts(drivers_selftest() == 0
                    ? "DRIVERS OK: screen/keyboard(TR-Q)/mouse/speaker\r\n"
                    : "DRIVERS BAD: device self-test failed\r\n");
    {
        int arc = audio_init();

        serial_puts(arc == 0 ? "AUDIO OK: SB16 DSP 0x220\r\n"
                             : "AUDIO: SB16 yok\r\n");
        if (arc == 0)
        {
            serial_puts(audio_selftest() == 0
                            ? "AUDIO OK: SB16 DMA5 16-bit PCM queued\r\n"
                            : "AUDIO BAD: DSP DMA programlanamadi\r\n");
        }
    }
    syscall_init();
    paging_init();               /* boot CR3 aktifken sayfa tablolarini kur */
    serial_puts(kmalloc_test() == 0
                    ? "HEAP OK: kmalloc/kfree reuse\r\n"
                    : "HEAP BAD: allocator self-test failed\r\n");
    smp_init();                  /* -smp 2 verilirse AP'yi LAPIC/SIPI ile baslat */
    serial_puts(smp_wait_ap()
                    ? "SMP OK: AP long mode\r\n"
                    : "SMP: AP yok (-smp 2 ile dene)\r\n");
    ramfs_init();
    serial_puts("RAMFS ready: ");
    put_hex(ramfs_count());
    serial_puts(" files\r\n");
    if (diskfs_init() == 0)
    {
        serial_puts("DISKFS ready: FAT16 root\r\n");
    }
    else
    {
        serial_puts("DISKFS: no disk\r\n");
    }
    {
        int nrc = net_init();

        serial_puts("PCI OK: devices=");
        put_hex((unsigned long)pci_device_count());
        serial_puts("\r\n");
        serial_puts(nrc == 0
                        ? "NET OK: NE2000 ISA 0x300\r\n"
                        : "NET: NIC yok\r\n");
        if (nrc == 0)
        {
            serial_puts(net_selftest() == 0
                            ? "NET OK: UDP ping/pong + TCP connect/echo 10.0.2.2:9999\r\n"
                            : "NET BAD: UDP/TCP yanit gelmedi\r\n");
        }
    }
    serial_puts("ASLR vbase:\r\n");
    for (slot = 0; slot < MAX_PROCS; slot++)
    {
        serial_puts("  slot=");
        put_hex(slot);
        serial_puts(" vbase=");
        put_hex(procs[slot].vbase);
        serial_puts("\r\n");
    }

    for (slot = 0; slot < 3; slot++)
    {
        if (load_named_elf(names[slot], &entry, procs[slot].phys_off,
                           procs[slot].vbase) != 0)
        {
            serial_puts("RAM fs ELF load failed\r\n");
            for (;;)
            {
                __asm__ volatile("hlt");
            }
        }
        prepare_user_stack(ARGV_BASE, names[slot], procs[slot].phys_off,
                           procs[slot].vbase);
        procs[slot].kernel_top = KSTACK(slot);
        procs[slot].user_rsp = procs[slot].vbase + USTACK_OFF - 32;
        procs[slot].state = 1;
        procs[slot].frame = make_frame(&procs[slot], entry,
                                       procs[slot].user_rsp);
    }

    /* AP'ye ozel ring3 programi: BSP surec dizisinin disinda, ayri CR3. */
    if (load_named_elf("aphello", &ap_entry, ap_proc.phys_off,
                       ap_proc.vbase) == 0)
    {
        prepare_user_stack(ARGV_BASE, "aphello", ap_proc.phys_off,
                           ap_proc.vbase);
        ap_proc.kernel_top = KSTACK(4);
        ap_proc.user_rsp = ap_proc.vbase + USTACK_OFF - 32;
        ap_proc.frame = make_frame(&ap_proc, ap_entry, ap_proc.user_rsp);
        ap_user_ready = 1;
        serial_puts("AP user ELF ready\r\n");
    }

    current = &procs[0];
    tss.rsp0 = KSTACK(0);
    current_kernel_top = KSTACK(0);
    current_user_rsp = procs[0].user_rsp;

    serial_puts("entering ring3 (round-robin, isolated CR3, RAM fs, PIE ASLR)\r\n");
    load_cr3(procs[0].cr3);      /* artik surec 0'nin adres uzayi */
    sched_iret(procs[0].frame);
}
