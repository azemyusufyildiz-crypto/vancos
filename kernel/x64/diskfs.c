/* VancOs x64: ATA/IDE PIO (master, 28-bit LBA) + tek bölümlü FAT16.
   Kök dizin ve alt dizinler, 8.3 + VFAT LFN adları, dosya/dizin silme,
   küme ayırarak büyütme, yeni dosya oluşturma ve ELF yükleme yapılır.
   Parça birleştirme diskfs_defrag() ile ayrıca çağrılır. */

#include "diskfs.h"

#define ATA_DATA     0x1F0UL
#define ATA_ERROR    0x1F1UL
#define ATA_SECCNT   0x1F2UL
#define ATA_LBA_LO   0x1F3UL
#define ATA_LBA_MID  0x1F4UL
#define ATA_LBA_HI   0x1F5UL
#define ATA_DRIVE    0x1F6UL
#define ATA_STATUS   0x1F7UL
#define ATA_COMMAND  0x1F7UL
#define ATA_ALTSTAT  0x3F6UL

#define ATA_SR_BSY  0x80U
#define ATA_SR_DRDY 0x40U
#define ATA_SR_DF   0x20U
#define ATA_SR_DRQ  0x08U
#define ATA_SR_ERR  0x01U

#define CMD_READ_SECTORS  0x20U
#define CMD_WRITE_SECTORS 0x30U
#define CMD_IDENTIFY      0xECU

#define FAT16_MAX_ELF 65536UL
#define SECTOR_IO_MAX 128UL
#define DIR_MAX       512UL
#define VPATH_MAX     8UL
#define VNAME_MAX     64UL
#define LFN_OFFSETS   {1,3,5,7,9,14,16,18,20,22,24,28,30}

static unsigned char sector_buf[512 * SECTOR_IO_MAX];
static unsigned char fat_buf[512];
static unsigned char elf_buf[FAT16_MAX_ELF];

static int ready;
static unsigned long part_lba;
static unsigned long fat_lba;
static unsigned long root_lba;
static unsigned long data_lba;
static unsigned long sectors_per_cluster;
static unsigned long bytes_per_sector;
static unsigned long root_entries;
static unsigned long fat_sectors;
static unsigned long data_clusters;
static unsigned int  num_fats;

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

static unsigned short inw(unsigned short port)
{
    unsigned short v;
    __asm__ volatile("inw %1, %0" : "=a"(v) : "d"(port));
    return v;
}

static void outw(unsigned short port, unsigned short value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "d"(port));
}

static int ata_wait_not_busy(void)
{
    unsigned long i;
    for (i = 0; i < 2000000UL; i++)
    {
        if (!(inb(ATA_STATUS) & ATA_SR_BSY))
        {
            return 0;
        }
    }
    return -1;
}

static void ata_settle(void)
{
    (void)inb(ATA_ALTSTAT);
    (void)inb(ATA_ALTSTAT);
    (void)inb(ATA_ALTSTAT);
    (void)inb(ATA_ALTSTAT);
}

static int ata_identify(void)
{
    unsigned int i;

    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    outb(ATA_DRIVE, 0xA0U);
    ata_settle();
    outb(ATA_ERROR, 0);
    outb(ATA_COMMAND, CMD_IDENTIFY);
    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    i = inb(ATA_STATUS);
    if (i & (ATA_SR_ERR | ATA_SR_DF) || !(i & ATA_SR_DRQ))
    {
        return -1;
    }
    for (i = 0; i < 256; i++)
    {
        (void)inw(ATA_DATA);
    }
    return 0;
}

static int ata_read_sectors(unsigned long lba, unsigned int count, void *dst)
{
    unsigned char status;
    unsigned char *out = (unsigned char *)dst;
    unsigned int sec, i;

    if (count == 0 || count > 128U || lba > 0x0FFFFFFFUL)
    {
        return -1;
    }
    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    outb(ATA_DRIVE, 0xE0U);
    ata_settle();
    outb(ATA_ERROR, 0);
    outb(ATA_SECCNT, (unsigned char)count);
    outb(ATA_LBA_LO, (unsigned char)(lba & 0xFFUL));
    outb(ATA_LBA_MID, (unsigned char)((lba >> 8) & 0xFFUL));
    outb(ATA_LBA_HI, (unsigned char)((lba >> 16) & 0xFFUL));
    outb(ATA_DRIVE, 0xE0U | (unsigned char)((lba >> 24) & 0x0FUL));
    outb(ATA_COMMAND, CMD_READ_SECTORS);

    for (sec = 0; sec < count; sec++)
    {
        if (ata_wait_not_busy() != 0)
        {
            return -1;
        }
        status = inb(ATA_STATUS);
        if (status & (ATA_SR_ERR | ATA_SR_DF) || !(status & ATA_SR_DRQ))
        {
            return -1;
        }
        for (i = 0; i < 256; i++)
        {
            unsigned short w = inw(ATA_DATA);
            out[i * 2] = (unsigned char)(w & 0xFFU);
            out[i * 2 + 1] = (unsigned char)(w >> 8);
        }
        out += 512;
    }
    return ata_wait_not_busy();
}

static int ata_write_sectors(unsigned long lba, unsigned int count,
                             const void *src)
{
    const unsigned char *in = (const unsigned char *)src;
    unsigned char status;
    unsigned int sec, i;

    if (count == 0 || count > 128U || lba > 0x0FFFFFFFUL || src == 0)
    {
        return -1;
    }
    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    outb(ATA_DRIVE, 0xE0U);
    ata_settle();
    outb(ATA_ERROR, 0);
    outb(ATA_SECCNT, (unsigned char)count);
    outb(ATA_LBA_LO, (unsigned char)(lba & 0xFFUL));
    outb(ATA_LBA_MID, (unsigned char)((lba >> 8) & 0xFFUL));
    outb(ATA_LBA_HI, (unsigned char)((lba >> 16) & 0xFFUL));
    outb(ATA_DRIVE, 0xE0U | (unsigned char)((lba >> 24) & 0x0FUL));
    outb(ATA_COMMAND, CMD_WRITE_SECTORS);

    for (sec = 0; sec < count; sec++)
    {
        if (ata_wait_not_busy() != 0)
        {
            return -1;
        }
        status = inb(ATA_STATUS);
        if (status & (ATA_SR_ERR | ATA_SR_DF) || !(status & ATA_SR_DRQ))
        {
            return -1;
        }
        for (i = 0; i < 256U; i++)
        {
            unsigned short w = (unsigned short)in[i * 2U] |
                               (unsigned short)((unsigned short)in[i * 2U + 1U] << 8);
            outw(ATA_DATA, w);
        }
        in += 512;
    }
    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    status = inb(ATA_STATUS);
    return (status & (ATA_SR_ERR | ATA_SR_DF)) ? -1 : 0;
}

static unsigned short rd16(const unsigned char *p)
{
    return (unsigned short)((unsigned short)p[0] |
                            ((unsigned short)p[1] << 8));
}

static unsigned long rd32(const unsigned char *p)
{
    return (unsigned long)rd16(p) | ((unsigned long)rd16(p + 2) << 16);
}

int diskfs_init(void)
{
    unsigned long root_dir_sectors, total;
    unsigned short tot16;

    ready = 0;
    if (ata_identify() != 0 || ata_read_sectors(0, 1, sector_buf) != 0)
    {
        return -1;
    }
    if (sector_buf[510] != 0x55U || sector_buf[511] != 0xAAU)
    {
        return -1;
    }

    part_lba = rd32(sector_buf + 446 + 8);
    total = rd32(sector_buf + 446 + 12);
    if (total == 0 || part_lba > 0x0FFFFFFFUL)
    {
        part_lba = 0;
    }
    if (ata_read_sectors(part_lba, 1, sector_buf) != 0 ||
        sector_buf[510] != 0x55U || sector_buf[511] != 0xAAU)
    {
        return -1;
    }

    bytes_per_sector = rd16(sector_buf + 11);
    sectors_per_cluster = sector_buf[13];
    fat_sectors = rd16(sector_buf + 22);
    num_fats = sector_buf[16];
    root_entries = rd16(sector_buf + 17);
    tot16 = rd16(sector_buf + 19);
    if (tot16 == 0)
    {
        total = rd32(sector_buf + 32);
    }
    if (bytes_per_sector != 512U || sectors_per_cluster == 0 ||
        fat_sectors == 0 || fat_sectors >= 0xFFF0UL ||
        num_fats == 0 || num_fats > 2 || root_entries == 0 || total == 0)
    {
        return -1;
    }

    root_dir_sectors = (root_entries * 32UL + bytes_per_sector - 1UL) /
                       bytes_per_sector;
    fat_lba = part_lba + rd16(sector_buf + 14);
    root_lba = fat_lba + num_fats * fat_sectors;
    data_lba = root_lba + root_dir_sectors;
    data_clusters = (total > data_lba - part_lba)
                    ? (total - (data_lba - part_lba)) / sectors_per_cluster
                    : 0UL;
    if (data_clusters > 0xFFEFUL)
    {
        data_clusters = 0xFFEFUL;
    }
    if (data_clusters == 0)
    {
        return -1;
    }
    ready = 1;
    return 0;
}

int diskfs_ready(void)
{
    return ready;
}

static unsigned char upper(unsigned char c)
{
    return (c >= 'a' && c <= 'z') ? (unsigned char)(c - 32) : c;
}

static void make_short_name(const char *name, unsigned long len,
                            unsigned char out[11])
{
    unsigned long i;
    unsigned int j = 0, k = 0;
    int dotted = 0;

    for (j = 0; j < 11; j++)
    {
        out[j] = (unsigned char)' ';
    }
    j = 0;
    for (i = 0; i < len && i < 12; i++)
    {
        if (name[i] == '.')
        {
            dotted = 1;
            i++;
            break;
        }
        if (j < 8)
        {
            out[j++] = upper((unsigned char)name[i]);
        }
    }
    if (dotted)
    {
        for (; i < len && k < 3; i++, k++)
        {
            out[8 + k] = upper((unsigned char)name[i]);
        }
    }
}

static int simple_83(const unsigned char *name, unsigned long len)
{
    unsigned long i;
    unsigned int base = 0, ext = 0;
    int dotted = 0;

    for (i = 0; i < len; i++)
    {
        unsigned char c = name[i];
        if (c == '.')
        {
            if (dotted || base == 0)
            {
                return 0;
            }
            dotted = 1;
            continue;
        }
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '_' || c == '-' || c == '$'))
        {
            return 0;
        }
        if (dotted)
        {
            if (++ext > 3U)
            {
                return 0;
            }
        }
        else if (++base > 8U)
        {
            return 0;
        }
    }
    return base > 0U ? 1 : 0;
}

static unsigned char alias_char(unsigned char c)
{
    if (c >= 'a' && c <= 'z')
    {
        c = (unsigned char)(c - 32);
    }
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        c == '_' || c == '-' || c == '$')
    {
        return c;
    }
    return 0;
}

/* Uzun/kucuk harfli ad icin benzersiz 8.3 takma ad uretir. */
static void make_alias(const unsigned char *name, unsigned long len,
                       unsigned int n, unsigned char out[11])
{
    unsigned long i;
    unsigned int j = 0, k = 0, ext = 0;

    for (j = 0; j < 11; j++)
    {
        out[j] = (unsigned char)' ';
    }
    j = 0;
    for (i = 0; i < len && j < 6; i++)
    {
        unsigned char c = alias_char(name[i]);
        if (c)
        {
            out[j++] = c;
        }
    }
    if (j == 0)
    {
        out[j++] = 'F';
    }
    out[j++] = '~';
    out[j++] = (unsigned char)('0' + (n % 10U));

    for (i = 0; i < len; i++)
    {
        if (name[i] == '.')
        {
            ext = 1;
            i++;
            break;
        }
    }
    if (ext)
    {
        for (; i < len && k < 3; i++)
        {
            unsigned char c = alias_char(name[i]);
            if (c)
            {
                out[8 + k++] = c;
            }
        }
    }
}

static int names_equal(const unsigned char e[11], const unsigned char want[11])
{
    unsigned int i;
    for (i = 0; i < 11U; i++)
    {
        if (upper(e[i]) != want[i])
        {
            return 0;
        }
    }
    return 1;
}

static unsigned char lfn_checksum(const unsigned char alias[11])
{
    unsigned char sum = 0;
    unsigned int i;

    for (i = 0; i < 11U; i++)
    {
        sum = (unsigned char)(((sum & 1U) ? 0x80U : 0U) +
                              (sum >> 1) + alias[i]);
    }
    return sum;
}

static int utf8_to_utf16(const unsigned char *s, unsigned long len,
                         unsigned short *out, unsigned long *outlen)
{
    unsigned long i = 0, n = 0;

    while (i < len)
    {
        unsigned char c = s[i];
        unsigned short cp;

        if (c < 0x80U)
        {
            cp = c;
            i++;
        }
        else if ((c & 0xE0U) == 0xC0U && i + 1UL < len)
        {
            cp = (unsigned short)(((unsigned short)(c & 0x1FU) << 6) |
                                  (unsigned short)(s[i + 1UL] & 0x3FU));
            i += 2UL;
        }
        else if ((c & 0xF0U) == 0xE0U && i + 2UL < len)
        {
            cp = (unsigned short)(((unsigned short)(c & 0x0FU) << 12) |
                                  (unsigned short)((s[i + 1UL] & 0x3FU) << 6) |
                                  (unsigned short)(s[i + 2UL] & 0x3FU));
            i += 3UL;
        }
        else
        {
            return -1;                 /* 4 baytlik UTF-8 veya bozuk dizi */
        }
        if (n >= VNAME_MAX)
        {
            return -1;
        }
        out[n++] = cp;
    }
    *outlen = n;
    return 0;
}

static unsigned short fold(unsigned short c)
{
    return (c >= 'A' && c <= 'Z') ? (unsigned short)(c + 32U) : c;
}

static int utf16_equal(const unsigned char *utf8, unsigned long len,
                       const unsigned short *u2, unsigned long n2)
{
    unsigned short u1[VNAME_MAX];
    unsigned long n1 = 0, i;

    if (utf8_to_utf16(utf8, len, u1, &n1) != 0 || n1 != n2)
    {
        return 0;
    }
    for (i = 0; i < n1; i++)
    {
        if (fold(u1[i]) != fold(u2[i]))
        {
            return 0;
        }
    }
    return 1;
}

/* FAT girdisini okur. */
static unsigned short fat_entry(unsigned short cluster)
{
    unsigned long off = (unsigned long)cluster * 2UL;
    unsigned long lba = fat_lba + off / 512UL;
    unsigned int pos = (unsigned int)(off % 512UL);

    if (cluster < 2U || cluster >= 0xFFF0U)
    {
        return 0;
    }
    if (ata_read_sectors(lba, 1, fat_buf) != 0)
    {
        return 0;
    }
    return rd16(fat_buf + pos);
}

static int fat_set(unsigned short cluster, unsigned short value)
{
    unsigned long off = (unsigned long)cluster * 2UL;
    unsigned long lba = off / 512UL;
    unsigned long pos = off % 512UL;
    unsigned int f;

    if (cluster < 2U || cluster >= 0xFFF0U)
    {
        return -1;
    }
    for (f = 0; f < num_fats; f++)
    {
        unsigned long flba = fat_lba + (unsigned long)f * fat_sectors + lba;

        if (ata_read_sectors(flba, 1, fat_buf) != 0)
        {
            return -1;
        }
        fat_buf[pos] = (unsigned char)(value & 0xFFU);
        fat_buf[pos + 1UL] = (unsigned char)(value >> 8);
        if (ata_write_sectors(flba, 1, fat_buf) != 0)
        {
            return -1;
        }
    }
    return 0;
}

static unsigned short fat_alloc(void)
{
    unsigned long max = data_clusters + 2UL;
    unsigned long c = 2UL;

    if (max > 0xFFEFUL)
    {
        max = 0xFFEFUL;
    }
    while (c < max)
    {
        unsigned long sec = c / 256UL;
        unsigned long pos = c % 256UL;

        if (ata_read_sectors(fat_lba + sec, 1, fat_buf) != 0)
        {
            return 0;
        }
        for (; pos < 256UL && c < max; pos++, c++)
        {
            if (rd16(fat_buf + pos * 2UL) == 0U)
            {
                unsigned short cl = (unsigned short)c;
                if (fat_set(cl, 0xFFFFU) != 0)
                {
                    return 0;
                }
                return cl;
            }
        }
    }
    return 0;
}

static int fat_free_chain(unsigned long cluster)
{
    unsigned long guard = 0;

    while (cluster >= 2UL && cluster < 0xFFF0UL && guard++ < 0xFFEFUL)
    {
        unsigned long next = fat_entry((unsigned short)cluster);

        if (fat_set((unsigned short)cluster, 0U) != 0)
        {
            return -1;
        }
        cluster = next;
    }
    return 0;
}

static unsigned long fat_grow(unsigned long prev)
{
    unsigned short next = fat_alloc();

    if (next == 0U)
    {
        return 0;
    }
    if (fat_set((unsigned short)prev, next) != 0)
    {
        (void)fat_set(next, 0U);
        return 0;
    }
    return (unsigned long)next;
}

/* ---------- dizin erişimi ---------- */

static unsigned long dir_limit(unsigned long cluster)
{
    return cluster == 0UL ? root_entries : DIR_MAX;
}

static unsigned long cluster_sector(unsigned long cluster,
                                    unsigned long sec)
{
    while (sec >= sectors_per_cluster)
    {
        cluster = fat_entry((unsigned short)cluster);
        if (cluster < 2UL || cluster >= 0xFFF0UL)
        {
            return 0;
        }
        sec -= sectors_per_cluster;
    }
    return data_lba + (cluster - 2UL) * sectors_per_cluster + sec;
}

static int dir_read_at(unsigned long dir, unsigned long index,
                       unsigned char e[32])
{
    unsigned long lba, pos;
    unsigned int i;

    if (index >= dir_limit(dir))
    {
        return -1;
    }
    if (dir == 0UL)
    {
        lba = root_lba + index / 16UL;
    }
    else
    {
        lba = cluster_sector(dir, index / 16UL);
        if (lba == 0)
        {
            return -1;
        }
    }
    if (ata_read_sectors(lba, 1, sector_buf) != 0)
    {
        return -1;
    }
    pos = (index % 16UL) * 32UL;
    for (i = 0; i < 32U; i++)
    {
        e[i] = sector_buf[pos + i];
    }
    return 0;
}

static int dir_write_at(unsigned long dir, unsigned long index,
                        const unsigned char e[32])
{
    unsigned long lba, pos;
    unsigned int i;

    if (index >= dir_limit(dir))
    {
        return -1;
    }
    if (dir == 0UL)
    {
        lba = root_lba + index / 16UL;
    }
    else
    {
        lba = cluster_sector(dir, index / 16UL);
        if (lba == 0)
        {
            return -1;
        }
    }
    if (ata_read_sectors(lba, 1, sector_buf) != 0)
    {
        return -1;
    }
    pos = (index % 16UL) * 32UL;
    for (i = 0; i < 32U; i++)
    {
        sector_buf[pos + i] = e[i];
    }
    return ata_write_sectors(lba, 1, sector_buf);
}

static unsigned long entry_cluster(const unsigned char e[32])
{
    return (unsigned long)rd16(e + 26);
}

static void set_entry_cluster(unsigned char e[32], unsigned long cluster)
{
    e[26] = (unsigned char)(cluster & 0xFFU);
    e[27] = (unsigned char)((cluster >> 8) & 0xFFU);
}

static int dir_set_meta(unsigned long dir, unsigned long index,
                        unsigned short cluster, unsigned long size)
{
    unsigned char e[32];

    if (dir_read_at(dir, index, e) != 0)
    {
        return -1;
    }
    set_entry_cluster(e, cluster);
    e[28] = (unsigned char)(size & 0xFFU);
    e[29] = (unsigned char)((size >> 8) & 0xFFU);
    e[30] = (unsigned char)((size >> 16) & 0xFFU);
    e[31] = (unsigned char)((size >> 24) & 0xFFU);
    return dir_write_at(dir, index, e);
}

static int dir_free_slots(unsigned long dir, unsigned long need,
                          unsigned long *index)
{
    unsigned long max = dir_limit(dir), i, free_run = 0;

    for (i = 0; i < max; i++)
    {
        unsigned char e[32];

        if (dir_read_at(dir, i, e) != 0)
        {
            return -1;
        }
        if (e[0] == 0x00U || e[0] == 0xE5U)
        {
            if (free_run == 0)
            {
                free_run = 1;
            }
            else
            {
                free_run++;
            }
            if (free_run == need)
            {
                *index = i + 1UL - need;
                return 0;
            }
        }
        else
        {
            free_run = 0;
        }
    }
    return -1;
}

static int dir_find_alias(unsigned long dir, const unsigned char alias[11],
                          unsigned long *index, unsigned char out[32])
{
    unsigned long max = dir_limit(dir), i, j;

    for (i = 0; i < max; i++)
    {
        unsigned char e[32];

        if (dir_read_at(dir, i, e) != 0)
        {
            return -1;
        }
        if (e[0] == 0x00U)
        {
            break;
        }
        if (e[0] == 0xE5U || (e[11] & 0x0FU) == 0x0FU ||
            (e[11] & 0x08U))
        {
            continue;
        }
        if (names_equal(e, alias))
        {
            *index = i;
            for (j = 0; j < 32U; j++)
            {
                out[j] = e[j];
            }
            return 1;
        }
    }
    return 0;
}

static void lfn_chars(const unsigned char e[32], unsigned short out[13])
{
    static const unsigned char off[13] = LFN_OFFSETS;
    unsigned int i;

    for (i = 0; i < 13U; i++)
    {
        out[i] = rd16(e + off[i]);
    }
}

static void lfn_fill(unsigned short out[13], const unsigned short *src,
                     unsigned long n)
{
    unsigned int i;

    for (i = 0; i < 13U; i++)
    {
        out[i] = 0xFFFFU;
    }
    for (i = 0; i < 13U && (unsigned long)i < n; i++)
    {
        out[i] = src[i];
    }
    if (n < 13UL)
    {
        out[n] = 0x0000U;
    }
}

static int lfn_match(const unsigned char *name, unsigned long len,
                     unsigned long dir, unsigned long index,
                     unsigned long count, unsigned long *entry_index)
{
    unsigned short chunk[8][13];
    unsigned long ord, i, total = 0;
    unsigned short decoded[VNAME_MAX];
    unsigned char e[32];

    if (count == 0 || count > 8UL || index + count >= dir_limit(dir))
    {
        return 0;
    }
    for (i = 0; i < count; i++)
    {
        if (dir_read_at(dir, index + i, e) != 0 ||
            (e[11] & 0x0FU) != 0x0FU || e[0] == 0xE5U)
        {
            return 0;
        }
        ord = (unsigned long)(e[0] & 0x1FU);
        if (ord == 0 || ord > count)
        {
            return 0;
        }
        lfn_chars(e, chunk[ord - 1UL]);
    }
    for (ord = 0; ord < count; ord++)
    {
        for (i = 0; i < 13U; i++)
        {
            unsigned short c = chunk[ord][i];
            if (c == 0x0000U || c == 0xFFFFU)
            {
                break;
            }
            if (total >= VNAME_MAX)
            {
                return 0;
            }
            decoded[total++] = c;
        }
    }
    if (dir_read_at(dir, index + count, e) != 0 ||
        e[0] == 0x00U || e[0] == 0xE5U || (e[11] & 0x08U))
    {
        return 0;
    }
    if (!utf16_equal(name, len, decoded, total))
    {
        return 0;
    }
    *entry_index = index + count;
    return 1;
}

static int dir_find(unsigned long dir, const unsigned char *name,
                    unsigned long len, unsigned long *index,
                    unsigned char out[32])
{
    unsigned char want[11], e[32];
    unsigned long max = dir_limit(dir), i, i2;

    if (len == 0 || len > VNAME_MAX)
    {
        return -1;                     /* 0 = yok, -1 = hata, 1 = bulundu */
    }
    make_short_name((const char *)name, len, want);
    for (i = 0; i < max; i++)
    {
        if (dir_read_at(dir, i, e) != 0)
        {
            return -1;
        }
        if (e[0] == 0x00U)
        {
            break;
        }
        if (e[0] == 0xE5U)
        {
            continue;
        }
        if ((e[11] & 0x0FU) == 0x0FU)
        {
            /* LFN attr 0x0F, hacim etiketi bitini de tasir; once LFN'ye
               bakmaliyiz, aksi halde uzun adlar atlanir. */
            if ((e[0] & 0x40U) != 0U)
            {
                unsigned long count = (unsigned long)(e[0] & 0x1FU);
                if (lfn_match(name, len, dir, i, count, &i2) != 0 &&
                    dir_read_at(dir, i2, e) == 0)
                {
                    *index = i2;
                    for (i2 = 0; i2 < 32U; i2++)
                    {
                        out[i2] = e[i2];
                    }
                    return 1;
                }
            }
            continue;
        }
        if (e[11] & 0x08U)
        {
            continue;                  /* hacim etiketi */
        }
        if (names_equal(e, want))
        {
            unsigned long j;
            *index = i;
            for (j = 0; j < 32U; j++)
            {
                out[j] = e[j];
            }
            return 1;
        }
    }
    return 0;
}

static int write_name_entries(unsigned long dir, unsigned long index,
                              const unsigned char *name, unsigned long len,
                              const unsigned char alias[11],
                              unsigned char attrs)
{
    unsigned short utf16[VNAME_MAX];
    unsigned long ulen = 0, count, k, ord, pos;
    unsigned char e[32];
    static const unsigned char off[13] = LFN_OFFSETS;
    unsigned short chars[13];
    unsigned char sum = lfn_checksum(alias);
    int need_lfn;

    need_lfn = !simple_83(name, len);
    if (need_lfn)
    {
        if (utf8_to_utf16(name, len, utf16, &ulen) != 0)
        {
            return -1;
        }
        count = (ulen + 12UL) / 13UL;
        if (count > 8UL)
        {
            return -1;
        }
        for (k = 0; k < count; k++)
        {
            ord = count - k;            /* diskte ters sirayla durur */
            for (pos = 0; pos < 32U; pos++)
            {
                e[pos] = 0;
            }
            e[0] = (unsigned char)(ord | (k == 0UL ? 0x40U : 0U));
            e[11] = 0x0FU;
            e[12] = 0U;
            e[13] = sum;
            lfn_fill(chars, utf16 + (ord - 1UL) * 13UL,
                     ulen > (ord - 1UL) * 13UL
                         ? ulen - (ord - 1UL) * 13UL : 0UL);
            for (pos = 0; pos < 13U; pos++)
            {
                e[off[pos]] = (unsigned char)(chars[pos] & 0xFFU);
                e[off[pos] + 1U] = (unsigned char)(chars[pos] >> 8);
            }
            if (dir_write_at(dir, index + k, e) != 0)
            {
                return -1;
            }
        }
        index += count;
    }
    for (pos = 0; pos < 32U; pos++)
    {
        e[pos] = 0;
    }
    for (pos = 0; pos < 11U; pos++)
    {
        e[pos] = alias[pos];
    }
    e[11] = attrs;
    if (dir_write_at(dir, index, e) != 0)
    {
        return -1;
    }
    return (long)index;
}

static int mark_deleted(unsigned long dir, unsigned long index)
{
    unsigned char e[32];
    unsigned long i = index;

    while (i > 0UL)
    {
        if (dir_read_at(dir, i - 1UL, e) != 0)
        {
            return -1;
        }
        if ((e[11] & 0x0FU) != 0x0FU)
        {
            break;
        }
        i--;
    }
    for (; i <= index; i++)
    {
        if (dir_read_at(dir, i, e) != 0)
        {
            return -1;
        }
        e[0] = 0xE5U;
        if (dir_write_at(dir, i, e) != 0)
        {
            return -1;
        }
    }
    return 0;
}

/* ---------- yol çözümleme ---------- */

struct vname
{
    unsigned char s[VNAME_MAX];
    unsigned long len;
};

struct vpath
{
    struct vname c[VPATH_MAX];
    unsigned long n;
};

static int split_path(const char *name, unsigned long len, struct vpath *p)
{
    unsigned long i, start = 0;

    p->n = 0;
    for (i = 0; i <= len; i++)
    {
        if (i != len && name[i] != '/' && name[i] != '\\')
        {
            continue;
        }
        if (i > start)
        {
            unsigned long n = i - start;
            if (n > VNAME_MAX || p->n >= VPATH_MAX)
            {
                return -1;
            }
            p->c[p->n].len = n;
            for (start = 0; start < n; start++)
            {
                p->c[p->n].s[start] = (unsigned char)name[i - n + start];
            }
            p->n++;
        }
        start = i + 1UL;
    }
    return p->n == 0UL ? -1 : 0;
}

struct find_result
{
    unsigned long dir;
    unsigned long index;
    unsigned char entry[32];
    int found;
};

static int walk(struct vpath *p, unsigned long depth, struct find_result *r)
{
    unsigned long d = 0UL, i;

    for (i = 0; i < depth; i++)
    {
        int got = dir_find(d, p->c[i].s, p->c[i].len,
                           &r->index, r->entry);

        if (got < 0)
        {
            return -1;
        }
        if (got == 0 || (r->entry[11] & 0x10U) == 0U)
        {
            r->found = 0;
            return 0;
        }
        d = entry_cluster(r->entry);
        if (d < 2UL || d >= 0xFFF0UL)
        {
            return -1;
        }
    }
    r->dir = d;
    r->found = 0;
    i = depth;
    {
        int got = dir_find(d, p->c[i].s, p->c[i].len,
                           &r->index, r->entry);
        if (got < 0)
        {
            return -1;
        }
        r->found = got;
    }
    return 0;
}

static int file_result(const struct find_result *r,
                       struct diskfs_file *out)
{
    unsigned long cl = entry_cluster(r->entry);

    if (cl < 2UL || cl >= 0xFFF0UL || (r->entry[11] & 0x10U))
    {
        return -1;
    }
    out->cluster = cl;
    out->size = rd32(r->entry + 28);
    out->dir_index = r->index;
    out->dir_cluster = r->dir;
    return 0;
}

int diskfs_lookup(const char *name, unsigned long len,
                  struct diskfs_file *out)
{
    struct vpath p;
    struct find_result r;

    if (!ready || name == 0 || out == 0 ||
        split_path(name, len, &p) != 0)
    {
        return -1;
    }
    if (walk(&p, p.n - 1UL, &r) != 0 || !r.found)
    {
        return -1;
    }
    return file_result(&r, out);
}

static int create_entry(const char *name, unsigned long len,
                        unsigned char attrs, struct diskfs_file *out)
{
    struct vpath p;
    struct find_result r;
    unsigned char alias[11];
    unsigned long index, need = 1UL, ulen = 0, k;
    unsigned short u[VNAME_MAX];
    unsigned short cl;
    long wr;

    if (!ready || name == 0 || split_path(name, len, &p) != 0 ||
        walk(&p, p.n - 1UL, &r) != 0 || r.found)
    {
        return -1;
    }
    if (simple_83(p.c[p.n - 1UL].s, p.c[p.n - 1UL].len))
    {
        make_short_name((const char *)p.c[p.n - 1UL].s,
                        p.c[p.n - 1UL].len, alias);
        if (dir_find_alias(r.dir, alias, &index, r.entry) != 0)
        {
            return -1;
        }
        need = 1UL;
    }
    else
    {
        if (utf8_to_utf16(p.c[p.n - 1UL].s, p.c[p.n - 1UL].len,
                          u, &ulen) != 0)
        {
            return -1;
        }
        need = (ulen + 12UL) / 13UL + 1UL;
        if (need > 9UL)
        {
            return -1;
        }
        for (k = 1U; k <= 9U; k++)
        {
            make_alias(p.c[p.n - 1UL].s, p.c[p.n - 1UL].len,
                       (unsigned int)k, alias);
            if (dir_find_alias(r.dir, alias, &index, r.entry) == 0)
            {
                break;
            }
        }
        if (k > 9U)
        {
            return -1;
        }
    }
    if (dir_free_slots(r.dir, need, &index) != 0)
    {
        return -1;
    }
    cl = fat_alloc();
    if (cl == 0U)
    {
        return -1;
    }
    {
        unsigned long cl2 = cl;
        unsigned long sec;
        unsigned int i;

        for (sec = 0; sec < sectors_per_cluster; sec++)
        {
            unsigned long lba = cluster_sector(cl2, sec);
            if (lba == 0)
            {
                (void)fat_free_chain(cl);
                return -1;
            }
            for (i = 0; i < 512U; i++)
            {
                sector_buf[i] = 0;
            }
            if (ata_write_sectors(lba, 1, sector_buf) != 0)
            {
                (void)fat_free_chain(cl);
                return -1;
            }
        }
    }
    wr = write_name_entries(r.dir, index, p.c[p.n - 1UL].s,
                            p.c[p.n - 1UL].len, alias, attrs);
    if (wr < 0)
    {
        (void)fat_free_chain(cl);
        return -1;
    }
    if (dir_set_meta(r.dir, (unsigned long)wr, cl, 0UL) != 0)
    {
        (void)fat_free_chain(cl);
        return -1;
    }
    if (out != 0)
    {
        out->cluster = cl;
        out->size = 0;
        out->dir_index = (unsigned long)wr;
        out->dir_cluster = r.dir;
    }
    return 0;
}

int diskfs_create(const char *name, unsigned long len,
                  struct diskfs_file *out)
{
    return create_entry(name, len, 0x00U, out);
}

int diskfs_mkdir(const char *name, unsigned long len)
{
    struct diskfs_file df;
    unsigned char e[32];
    unsigned int i;

    if (create_entry(name, len, 0x10U, &df) != 0)
    {
        return -1;
    }
    for (i = 0; i < 32U; i++)
    {
        e[i] = 0;
    }
    e[0] = '.';
    e[11] = 0x10U;
    set_entry_cluster(e, df.cluster);
    if (dir_write_at(df.cluster, 0UL, e) != 0)
    {
        return -1;
    }
    for (i = 0; i < 32U; i++)
    {
        e[i] = 0;
    }
    e[0] = '.';
    e[1] = '.';
    e[11] = 0x10U;
    set_entry_cluster(e, df.dir_cluster);
    return dir_write_at(df.cluster, 1UL, e);
}

static int remove_entry(const char *name, unsigned long len, int want_dir)
{
    struct vpath p;
    struct find_result r;
    unsigned char e[32];
    unsigned long i, max;

    if (!ready || name == 0 || split_path(name, len, &p) != 0 ||
        walk(&p, p.n - 1UL, &r) != 0 || !r.found)
    {
        return -1;
    }
    if (((r.entry[11] & 0x10U) != 0U) != (want_dir != 0))
    {
        return -1;
    }
    if (want_dir)
    {
        unsigned long cl = entry_cluster(r.entry);
        max = dir_limit(cl);
        for (i = 2; i < max; i++)
        {
            if (dir_read_at(cl, i, e) != 0)
            {
                break;                  /* ayrilan kume zinciri bitti */
            }
            if (e[0] == 0x00U)
            {
                break;
            }
            if (e[0] != 0xE5U)
            {
                return -1;              /* dizin bos degil */
            }
        }
    }
    if (fat_free_chain(entry_cluster(r.entry)) != 0)
    {
        return -1;
    }
    return mark_deleted(r.dir, r.index);
}

int diskfs_unlink(const char *name, unsigned long len)
{
    return remove_entry(name, len, 0);
}

int diskfs_rmdir(const char *name, unsigned long len)
{
    return remove_entry(name, len, 1);
}

long diskfs_read(struct diskfs_file *file, unsigned long off,
                 void *dst, unsigned long len)
{
    unsigned char *out = (unsigned char *)dst;
    unsigned long cluster_bytes, cluster, cluster_off, done = 0;

    if (!ready || file == 0 || file->cluster < 2UL ||
        file->cluster >= 0xFFF0UL || dst == 0)
    {
        return -1;
    }
    cluster_bytes = sectors_per_cluster * bytes_per_sector;
    if (cluster_bytes == 0 || off >= file->size)
    {
        return 0;
    }
    if (len > file->size - off)
    {
        len = file->size - off;
    }
    cluster = file->cluster;
    cluster_off = off;
    while (cluster_off >= cluster_bytes)
    {
        cluster_off -= cluster_bytes;
        cluster = fat_entry((unsigned short)cluster);
        if (cluster < 2UL || cluster >= 0xFFF0UL)
        {
            return -1;
        }
    }
    while (done < len)
    {
        unsigned long sec_in_cl = cluster_off / bytes_per_sector;
        unsigned long sec_off = cluster_off % bytes_per_sector;
        unsigned long lba = data_lba + (cluster - 2UL) * sectors_per_cluster +
                            sec_in_cl;
        unsigned long room_secs = sectors_per_cluster - sec_in_cl;
        unsigned long want = len - done;
        unsigned long need_secs, lba_secs, take, i;

        if (room_secs == 0)
        {
            cluster = fat_entry((unsigned short)cluster);
            if (cluster < 2UL || cluster >= 0xFFF0UL)
            {
                return -1;
            }
            cluster_off = 0;
            continue;
        }
        need_secs = (sec_off + want + bytes_per_sector - 1UL) /
                    bytes_per_sector;
        if (need_secs > room_secs)
        {
            need_secs = room_secs;
        }
        if (need_secs > SECTOR_IO_MAX)
        {
            need_secs = SECTOR_IO_MAX;
        }
        if (ata_read_sectors(lba, (unsigned int)need_secs, sector_buf) != 0)
        {
            return -1;
        }
        lba_secs = need_secs * bytes_per_sector - sec_off;
        take = lba_secs < want ? lba_secs : want;
        for (i = 0; i < take; i++)
        {
            out[done + i] = sector_buf[sec_off + i];
        }
        done += take;
        cluster_off = sec_off + take;
        if (cluster_off >= cluster_bytes && done < len)
        {
            cluster = fat_entry((unsigned short)cluster);
            if (cluster < 2UL || cluster >= 0xFFF0UL)
            {
                return -1;
            }
            cluster_off -= cluster_bytes;
        }
    }
    return (long)done;
}

long diskfs_write(struct diskfs_file *file, unsigned long off,
                  const void *src, unsigned long len)
{
    const unsigned char *in = (const unsigned char *)src;
    unsigned long cluster_bytes, cluster, cluster_off, done = 0, new_size;
    int grow;

    if (!ready || file == 0 || src == 0 || file->cluster < 2UL ||
        file->cluster >= 0xFFF0UL || off > file->size)
    {
        return -1;
    }
    cluster_bytes = sectors_per_cluster * bytes_per_sector;
    if (cluster_bytes == 0 || len == 0)
    {
        return 0;
    }
    if (len > 0xFFFFFFFFUL - off)
    {
        return -1;
    }
    new_size = off + len;
    grow = (new_size > file->size);
    cluster = file->cluster;
    cluster_off = off;
    while (cluster_off >= cluster_bytes)
    {
        unsigned long next = fat_entry((unsigned short)cluster);

        if (next < 2UL || next >= 0xFFF0UL)
        {
            if (!grow)
            {
                return -1;
            }
            next = fat_grow(cluster);
            if (next == 0)
            {
                return -1;
            }
        }
        cluster = next;
        cluster_off -= cluster_bytes;
    }
    while (done < len)
    {
        unsigned long sec_in_cl = cluster_off / bytes_per_sector;
        unsigned long sec_off = cluster_off % bytes_per_sector;
        unsigned long room_secs = sectors_per_cluster - sec_in_cl;
        unsigned long want = len - done;
        unsigned long need_secs, lba, take, i;

        if (room_secs == 0)
        {
            unsigned long next = fat_entry((unsigned short)cluster);

            if (next < 2UL || next >= 0xFFF0UL)
            {
                if (!grow)
                {
                    return -1;
                }
                next = fat_grow(cluster);
                if (next == 0)
                {
                    return -1;
                }
            }
            cluster = next;
            cluster_off = 0;
            continue;
        }
        need_secs = (sec_off + want + bytes_per_sector - 1UL) /
                    bytes_per_sector;
        if (need_secs > room_secs)
        {
            need_secs = room_secs;
        }
        if (need_secs > SECTOR_IO_MAX)
        {
            need_secs = SECTOR_IO_MAX;
        }
        lba = data_lba + (cluster - 2UL) * sectors_per_cluster + sec_in_cl;
        if (ata_read_sectors(lba, (unsigned int)need_secs, sector_buf) != 0)
        {
            return -1;
        }
        take = need_secs * bytes_per_sector - sec_off;
        if (take > want)
        {
            take = want;
        }
        for (i = 0; i < take; i++)
        {
            sector_buf[sec_off + i] = in[done + i];
        }
        if (ata_write_sectors(lba, (unsigned int)need_secs, sector_buf) != 0)
        {
            return -1;
        }
        done += take;
        cluster_off = sec_off + take;
        if (cluster_off >= cluster_bytes && done < len)
        {
            unsigned long next = fat_entry((unsigned short)cluster);

            if (next < 2UL || next >= 0xFFF0UL)
            {
                if (!grow)
                {
                    return -1;
                }
                next = fat_grow(cluster);
                if (next == 0)
                {
                    return -1;
                }
            }
            cluster = next;
            cluster_off -= cluster_bytes;
        }
    }
    if (grow && dir_set_meta(file->dir_cluster, file->dir_index,
                             (unsigned short)file->cluster, new_size) != 0)
    {
        return -1;
    }
    file->size = new_size;
    return (long)done;
}

/* ---------- parça birleştirme ---------- */

#define DEFRAG_MAX_FILES 64UL

struct defrag_item
{
    unsigned long dir;
    unsigned long index;
    unsigned long cluster;
    unsigned long clusters;
};

static struct defrag_item defrag_items[DEFRAG_MAX_FILES];
static unsigned long defrag_count;
static unsigned char defrag_reserved[0xFFF0UL / 8UL + 1UL];

static int reserved_get(unsigned long cluster)
{
    return (defrag_reserved[cluster >> 3U] &
            (unsigned char)(1U << (cluster & 7UL))) != 0U;
}

static void reserved_set(unsigned long cluster)
{
    defrag_reserved[cluster >> 3U] |=
        (unsigned char)(1U << (cluster & 7UL));
}

static unsigned long chain_length(unsigned long cluster)
{
    unsigned long n = 0;

    while (cluster >= 2UL && cluster < 0xFFF0UL && n < 0xFFEFUL)
    {
        n++;
        cluster = fat_entry((unsigned short)cluster);
    }
    return n;
}

static int defrag_collect(unsigned long dir, unsigned long depth)
{
    unsigned long max = dir_limit(dir), i;

    if (depth > 8UL || defrag_count >= DEFRAG_MAX_FILES)
    {
        return 0;
    }
    for (i = 0; i < max; i++)
    {
        unsigned char e[32];
        unsigned long cl, n;

        if (dir_read_at(dir, i, e) != 0)
        {
            return -1;
        }
        if (e[0] == 0x00U)
        {
            break;
        }
        if ((e[11] & 0x0FU) == 0x0FU)
        {
            i += (unsigned long)(e[0] & 0x1FU);   /* LFN + 8.3 girdisi */
            continue;
        }
        if (e[0] == 0xE5U || (e[11] & 0x08U))
        {
            continue;
        }
        if (e[0] == '.' && e[1] == '.')
        {
            continue;
        }
        cl = entry_cluster(e);
        if (cl < 2UL || cl >= 0xFFF0UL)
        {
            continue;
        }
        if ((e[11] & 0x10U) != 0U)
        {
            if (defrag_collect(cl, depth + 1UL) != 0)
            {
                return -1;
            }
            continue;
        }
        n = chain_length(cl);
        if (n == 0UL)
        {
            continue;
        }
        defrag_items[defrag_count].dir = dir;
        defrag_items[defrag_count].index = i;
        defrag_items[defrag_count].cluster = cl;
        defrag_items[defrag_count].clusters = n;
        defrag_count++;
        if (defrag_count >= DEFRAG_MAX_FILES)
        {
            break;
        }
    }
    return 0;
}

static int cluster_copy(unsigned long from, unsigned long to)
{
    unsigned long sec;

    for (sec = 0; sec < sectors_per_cluster; sec++)
    {
        unsigned long s = cluster_sector(from, sec);
        unsigned long d = cluster_sector(to, sec);

        if (s == 0 || d == 0 || ata_read_sectors(s, 1, sector_buf) != 0 ||
            ata_write_sectors(d, 1, sector_buf) != 0)
        {
            return -1;
        }
    }
    return 0;
}

/* En düşük boş ve ayrılmamış kümeden 'need' uzunluğunda bitişik alan bulur. */
static unsigned long reserve_run(unsigned long need, unsigned long src)
{
    unsigned long max = data_clusters + 2UL, c = 2UL, run = 0, start = 0;

    if (max > 0xFFEFUL)
    {
        max = 0xFFEFUL;
    }
    while (c < max)
    {
        if (!reserved_get(c) && fat_entry((unsigned short)c) == 0U &&
            !(c >= src && c < src + need))
        {
            if (run == 0UL)
            {
                start = c;
            }
            run++;
            if (run == need)
            {
                for (c = start; c < start + need; c++)
                {
                    reserved_set(c);
                }
                return start;
            }
        }
        else
        {
            run = 0;
        }
        c++;
    }
    return 0;
}

int diskfs_defrag(void)
{
    unsigned long targets[DEFRAG_MAX_FILES];
    unsigned long i, j, old;

    if (!ready)
    {
        return -1;
    }
    defrag_count = 0;
    for (i = 0; i < sizeof(defrag_reserved); i++)
    {
        defrag_reserved[i] = 0;
    }
    if (defrag_collect(0UL, 0UL) != 0 || defrag_count == 0UL)
    {
        return -1;
    }
    for (i = 0; i < defrag_count; i++)
    {
        targets[i] = reserve_run(defrag_items[i].clusters,
                                 defrag_items[i].cluster);
        if (targets[i] == 0UL)
        {
            return -1;
        }
    }
    for (i = 0; i < defrag_count; i++)
    {
        old = defrag_items[i].cluster;
        for (j = 0; j < defrag_items[i].clusters; j++)
        {
            unsigned long next = fat_entry((unsigned short)old);

            if (cluster_copy(old, targets[i] + j) != 0 ||
                fat_set((unsigned short)(targets[i] + j),
                        j + 1UL == defrag_items[i].clusters
                            ? 0xFFFFU
                            : (unsigned short)(targets[i] + j + 1UL)) != 0)
            {
                return -1;
            }
            old = next;
        }
        {
            unsigned char e[32];
            unsigned long old_size;

            if (dir_read_at(defrag_items[i].dir, defrag_items[i].index,
                            e) != 0)
            {
                return -1;
            }
            old_size = rd32(e + 28);
            if (dir_set_meta(defrag_items[i].dir, defrag_items[i].index,
                             (unsigned short)targets[i], old_size) != 0)
            {
                return -1;
            }
        }
        (void)fat_free_chain(defrag_items[i].cluster);
    }
    return 0;
}

int diskfs_load_elf(const char *name, unsigned long len,
                    const unsigned char **data, unsigned long *size)
{
    struct diskfs_file file;

    file.cluster = 0;
    file.size = 0;
    file.dir_index = 0;
    file.dir_cluster = 0;
    if (diskfs_lookup(name, len, &file) != 0 || file.size == 0 ||
        file.size > FAT16_MAX_ELF)
    {
        return -1;
    }
    if (diskfs_read(&file, 0, elf_buf, file.size) != (long)file.size)
    {
        return -1;
    }
    *data = elf_buf;
    *size = file.size;
    return 0;
}
