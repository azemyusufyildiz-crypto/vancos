#include "fdt.h"

/* ARM64 boot protocol: x0 points at a DTB when QEMU/-kernel supplies one.
 * boot.S stores it in boot_dtb_ptr before BSS is cleared. */
extern unsigned long boot_dtb_ptr;

#define FDT_MAGIC 0xd00dfeedu
#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE   2u
#define FDT_PROP       3u
#define FDT_NOP        4u
#define FDT_END        9u

static const unsigned char *fdt;
static int locate_tried;

static unsigned int be32(const unsigned char *p)
{
    return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) |
           ((unsigned int)p[2] << 8) | (unsigned int)p[3];
}

static unsigned long be_cells(const unsigned char *p, unsigned int cells)
{
    if(cells >= 2) return ((unsigned long)be32(p) << 32) | be32(p + 4);
    if(cells == 1) return be32(p);
    return 0;
}

static unsigned int hdr32(unsigned int off) { return be32(fdt + off); }

static int fdt_locate(void)
{
    if(fdt) return 0;
    if(locate_tried) return -1;
    locate_tried = 1;

    unsigned long candidate = boot_dtb_ptr;
    if(candidate && *(volatile unsigned int*)candidate == FDT_MAGIC) {
        fdt = (const unsigned char*)candidate;
        return 0;
    }
    return -1;
}

int fdt_available(void)
{
    return fdt_locate() == 0 && hdr32(0) == FDT_MAGIC && hdr32(4) >= 40u;
}

unsigned long fdt_base(void) { return fdt_locate() == 0 ? (unsigned long)fdt : 0; }
unsigned long fdt_total_size(void) { return fdt_available() ? hdr32(4) : 0; }

static int name_is_memory(const char *name)
{
    const char *m = "memory";
    while(*m && *name == *m) { name++; m++; }
    return *m == 0 && (*name == 0 || *name == '@');
}

int fdt_memory_range(unsigned long *base, unsigned long *size)
{
    if(!fdt_available()) return -1;
    unsigned int struct_off = hdr32(8);
    unsigned int strings_off = hdr32(12);
    unsigned int struct_size = hdr32(36);
    unsigned int total = hdr32(4);
    if(struct_off >= total || strings_off >= total) return -1;

    const unsigned char *p = fdt + struct_off;
    const unsigned char *end = p + struct_size;
    unsigned int addr_cells = 2, size_cells = 2;
    int depth = 0, in_mem = 0;

    while(p + 4 <= end) {
        unsigned int tok = be32(p); p += 4;
        if(tok == FDT_BEGIN_NODE) {
            const char *name = (const char*)p;
            while(p < end && *p) p++;
            if(p >= end) return -1;
            p++;
            p = (const unsigned char*)(((unsigned long)p + 3) & ~3UL);
            depth++;
            if(depth == 2 && name_is_memory(name)) in_mem = 1;
            continue;
        }
        if(tok == FDT_END_NODE) {
            if(depth == 2) in_mem = 0;
            depth--;
            if(depth <= 0) break;
            continue;
        }
        if(tok == FDT_PROP) {
            if(p + 8 > end) return -1;
            unsigned int len = be32(p); p += 4;
            unsigned int nameoff = be32(p); p += 4;
            if(p + len > end) return -1;
            const char *name = (const char*)(fdt + strings_off + nameoff);
            if(depth == 1 && name[0] == '#') {
                if(name[1] == 'a' && name[2] == 'd') addr_cells = be32(p);
                else if(name[1] == 's' && name[2] == 'i') size_cells = be32(p);
            }
            if(in_mem && name[0] == 'r' && name[1] == 'e' && name[2] == 'g' && name[3] == 0) {
                if(addr_cells == 0 || addr_cells > 2 || size_cells == 0 || size_cells > 2)
                    return -1;
                unsigned int need = (addr_cells + size_cells) * 4u;
                if(len < need) return -1;
                if(base) *base = be_cells(p, addr_cells);
                if(size) *size = be_cells(p + addr_cells * 4u, size_cells);
                return 0;
            }
            p += (len + 3u) & ~3u;
            continue;
        }
        if(tok == FDT_END) break;
        if(tok == FDT_NOP) continue;
        return -1;
    }
    return -1;
}


/* QEMU virt boots an ELF payload with x0=0 and does not hand over a DTB.
 * fw_cfg still reports the configured RAM size; use it as a boot fallback. */
#define FWCFG_BASE 0x09020000UL
#define FWCFG_SELECTOR (FWCFG_BASE + 8)
#define FWCFG_DATA     (FWCFG_BASE + 0)

static void fw_select(unsigned int sel)
{
    unsigned short v = (unsigned short)((sel << 8) | (sel >> 8));
    *(volatile unsigned short*)FWCFG_SELECTOR = v;
}

static unsigned int fw_read32_le(void)
{
    unsigned int v = 0;
    for(int i=0;i<4;i++)
        v |= (unsigned int)(*(volatile unsigned char*)FWCFG_DATA) << (8*i);
    return v;
}

unsigned int fdt_fwcfg_debug(unsigned int sel)
{
    fw_select(sel);
    return fw_read32_le();
}

unsigned long fdt_fwcfg_ram_size(void)
{
    return fdt_fwcfg_debug(0x0003); /* FW_CFG_RAM_SIZE */
}

int fdt_ram_range(unsigned long *base, unsigned long *size)
{
    if(fdt_memory_range(base, size) == 0) return 0;
    unsigned long bytes = fdt_fwcfg_ram_size();
    if(bytes < (1024UL * 1024UL)) return -1;
    if(base) *base = 0x40000000UL;
    if(size) *size = bytes;
    return 0;
}
