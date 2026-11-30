/* VancOs x64: ATA/IDE PIO (master, 28-bit LBA) + tek bölümlü FAT16.
   QEMU -drive ...,if=ide ile verilen ham imaj kök dizininden okunur;
   overwrite, küme ayırarak büyütme ve yeni 8.3 dosya oluşturma yapılır.
   Alt dizin yok. */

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
/* Bir ATA PIO isleminde en fazla 128 sektor okunur; tampon bunu karsilamali.
   (512 baytlik eski tampon, coklu sektor okumasinda BPB/elf_buf uzerine
   yaziyordu.) */
#define SECTOR_IO_MAX 128UL

static unsigned char sector_buf[512 * SECTOR_IO_MAX];
static unsigned char fat_buf[512];
static unsigned char elf_buf[FAT16_MAX_ELF];

static int ready;
static unsigned long part_lba;
static unsigned long fat_lba;          /* ilk FAT'nin mutlak LBA'si */
static unsigned long root_lba;
static unsigned long data_lba;         /* küme 2'nin mutlak LBA'si */
static unsigned long sectors_per_cluster;
static unsigned long bytes_per_sector;
static unsigned long root_entries;
static unsigned long fat_sectors;
static unsigned long data_clusters;    /* küme 2'den itibaren kullanılabilir */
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

/* Donanimsiz/boş kanalda sonsuz beklemeyi önler. */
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
    /* Sürücü seçimi sonrasi 400ns: 4x alternate status okumasi. */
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
    outb(ATA_DRIVE, 0xA0U);            /* master, CHS modu (LBA biti kapali) */
    ata_settle();
    outb(ATA_ERROR, 0);
    outb(ATA_COMMAND, CMD_IDENTIFY);
    if (ata_wait_not_busy() != 0)
    {
        return -1;
    }
    i = inb(ATA_STATUS);
    if (i & (ATA_SR_ERR | ATA_SR_DF))
    {
        return -1;
    }
    if (!(i & ATA_SR_DRQ))
    {
        return -1;                    /* komut kabul edilmedi / disk yok */
    }
    for (i = 0; i < 256; i++)
    {
        (void)inw(ATA_DATA);          /* model/seri bilgisini tüket */
    }
    return 0;
}

/* 28-bit LBA PIO okuma. count <= 128 sector. */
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
    outb(ATA_DRIVE, 0xE0U);            /* master + LBA modu */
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

/* 28-bit LBA PIO yazma. count <= 128 sektor. Kaynak tampon sector_buf
   olabilecegi gibi kullanici sanali adresi de olabilir (CR3 bu surecin). */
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
    if (ata_identify() != 0)
    {
        return -1;
    }
    if (ata_read_sectors(0, 1, sector_buf) != 0)
    {
        return -1;
    }
    if (sector_buf[510] != 0x55U || sector_buf[511] != 0xAAU)
    {
        return -1;                    /* MBR/BPB imzasi yok */
    }

    /* Bölüm 0: tip 0x1/0x4/0x6/0xE ya da BPB'ye güveniyoruz. mtools
       bazen 0x1 yazar ama BPB gerçekten FAT16'dir. */
    part_lba = rd32(sector_buf + 446 + 8);
    total = rd32(sector_buf + 446 + 12);
    if (total == 0 || part_lba > 0x0FFFFFFFUL)
    {
        part_lba = 0;                 /* superfloppy: BPB sector 0'da */
    }
    if (ata_read_sectors(part_lba, 1, sector_buf) != 0)
    {
        return -1;
    }
    if (sector_buf[510] != 0x55U || sector_buf[511] != 0xAAU)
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

    /* Yalnizca FAT16: FAT12/FAT32 olmadigini BPB'den dogrula. */
    if (bytes_per_sector != 512U || sectors_per_cluster == 0 ||
        fat_sectors == 0 || fat_sectors >= 0xFFF0UL ||
        num_fats == 0 || num_fats > 2 || root_entries == 0 ||
        total == 0)
    {
        return -1;
    }
    root_dir_sectors = (root_entries * 32UL + bytes_per_sector - 1) /
                       bytes_per_sector;
    fat_lba = part_lba + rd16(sector_buf + 14);
    root_lba = fat_lba + num_fats * fat_sectors;
    data_lba = root_lba + root_dir_sectors;

    /* BPB'nin toplam sektor sayisi bolume gorelidir; veri kumeleri ise
       mutlak data_lba'den baslar. Kume ayirma bu siniri asmayacak. */
    data_clusters = (total > data_lba - part_lba)
                    ? (total - (data_lba - part_lba)) / sectors_per_cluster
                    : 0UL;
    if (data_clusters > 0xFFEFUL)
    {
        data_clusters = 0xFFEFUL;      /* FAT16 son kullanilabilir kume */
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

/* "DISK.TXT" -> "DISK    TXT", kisa ad 8.3 alanina çevrilir. */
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

/* FAT girdisini iki kopyaya da yazar (küme zinciri tutarlı kalsın). */
static int fat_set(unsigned short cluster, unsigned short value)
{
    unsigned long off = (unsigned long)cluster * 2UL;
    unsigned long lba = off / bytes_per_sector;
    unsigned long pos = off % bytes_per_sector;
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

/* İlk boş FAT16 kümesini ayırır ve EOC (0xFFFF) olarak işaretler. */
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
    return 0;                         /* disk dolu */
}

/* Bir önceki kümeyi yeni ayrılan kümeye bağlar; hata olursa yeni kümeyi
   tekrar boşa çıkarır. */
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

/* Kök dizin 32 baytlık girdilerden oluşur; 512 baytlık sektörde 16 girdi. */
static int dir_read(unsigned long index, unsigned char out[32])
{
    unsigned int i;

    if (index >= root_entries ||
        ata_read_sectors(root_lba + index / 16UL, 1, sector_buf) != 0)
    {
        return -1;
    }
    for (i = 0; i < 32U; i++)
    {
        out[i] = sector_buf[(index % 16UL) * 32UL + i];
    }
    return 0;
}

static int dir_write(unsigned long index, const unsigned char e[32])
{
    unsigned int i;

    if (index >= root_entries ||
        ata_read_sectors(root_lba + index / 16UL, 1, sector_buf) != 0)
    {
        return -1;
    }
    for (i = 0; i < 32U; i++)
    {
        sector_buf[(index % 16UL) * 32UL + i] = e[i];
    }
    return ata_write_sectors(root_lba + index / 16UL, 1, sector_buf);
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

/* Var olan girdiyi bulur veya yazılabilecek boş (0x00/0xE5) girdi döner. */
static int dir_slot(const char *name, unsigned long len,
                    unsigned long *index, int *found)
{
    unsigned char want[11], e[32];
    unsigned long i, free_slot = root_entries;

    if (len == 0 || len > 12)
    {
        return -1;
    }
    make_short_name(name, len, want);
    for (i = 0; i < root_entries; i++)
    {
        if (dir_read(i, e) != 0)
        {
            return -1;
        }
        if (e[0] == 0x00U)
        {
            if (free_slot == root_entries)
            {
                free_slot = i;
            }
            break;                    /* sonraki girdiler zaten boş */
        }
        if (e[0] == 0xE5U)
        {
            if (free_slot == root_entries)
            {
                free_slot = i;
            }
            continue;
        }
        if ((e[11] & 0x08U) || (e[11] & 0x10U))
        {
            continue;                 /* birim etiketi / alt dizin */
        }
        if (names_equal(e, want))
        {
            *index = i;
            *found = 1;
            return 0;
        }
    }
    if (free_slot == root_entries)
    {
        return -1;
    }
    *index = free_slot;
    *found = 0;
    return 0;
}

/* Dosya büyürken kök dizindeki ilk küme ve bayt uzunluğunu günceller. */
static int dir_set_meta(unsigned long index, unsigned short cluster,
                        unsigned long size)
{
    unsigned char e[32];

    if (dir_read(index, e) != 0)
    {
        return -1;
    }
    e[26] = (unsigned char)(cluster & 0xFFU);
    e[27] = (unsigned char)(cluster >> 8);
    e[28] = (unsigned char)(size & 0xFFU);
    e[29] = (unsigned char)((size >> 8) & 0xFFU);
    e[30] = (unsigned char)((size >> 16) & 0xFFU);
    e[31] = (unsigned char)((size >> 24) & 0xFFU);
    return dir_write(index, e);
}

int diskfs_lookup(const char *name, unsigned long len,
                  struct diskfs_file *out)
{
    unsigned char want[11];
    unsigned long i;

    if (!ready || out == 0 || len == 0 || len > 12)
    {
        return -1;
    }
    make_short_name(name, len, want);

    for (i = 0; i < root_entries; i++)
    {
        const unsigned char *e;
        unsigned int j;
        unsigned int same = 1;

        if ((i % 512UL) == 0)
        {
            if (ata_read_sectors(root_lba + i / 512UL, 1, sector_buf) != 0)
            {
                return -1;
            }
        }
        e = sector_buf + (i % 512UL) * 32UL;
        if (e[0] == 0x00U)
        {
            break;                    /* bos girdi: dizin sonu */
        }
        if (e[0] == 0xE5U || (e[11] & 0x08U) || (e[11] & 0x10U))
        {
            continue;                 /* silinmis / birim etiketi / dizin */
        }
        for (j = 0; j < 11; j++)
        {
            if (upper(e[j]) != want[j])
            {
                same = 0;
                break;
            }
        }
        if (same)
        {
            unsigned long cl = rd16(e + 26);
            unsigned long sz = rd32(e + 28);

            if (cl < 2UL || cl >= 0xFFF0UL)
            {
                return -1;
            }
            out->cluster = cl;
            out->size = sz;
            out->dir_index = i;
            return 0;
        }
    }
    return -1;
}

long diskfs_read(struct diskfs_file *file, unsigned long off,
                 void *dst, unsigned long len)
{
    unsigned char *out = (unsigned char *)dst;
    unsigned long bps, spc, cluster_bytes;
    unsigned long cluster, cluster_off, done = 0;

    if (!ready || file == 0 || file->cluster < 2UL ||
        file->cluster >= 0xFFF0UL || dst == 0)
    {
        return -1;
    }
    bps = bytes_per_sector;
    spc = sectors_per_cluster;
    if (bps == 0 || spc == 0 || off >= file->size)
    {
        return 0;
    }
    if (len > file->size - off)
    {
        len = file->size - off;       /* dosya sinirini asmayiz */
    }
    cluster_bytes = spc * bps;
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
        unsigned long sec_in_cl = cluster_off / bps;
        unsigned long sec_off = cluster_off % bps;
        unsigned long lba = data_lba + (cluster - 2UL) * spc + sec_in_cl;
        unsigned long room_secs = spc - sec_in_cl;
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
        need_secs = (sec_off + want + bps - 1UL) / bps;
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
        lba_secs = need_secs * bps - sec_off;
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
    unsigned long bps, spc, cluster_bytes;
    unsigned long cluster, cluster_off, done = 0, new_size;
    int grow;

    if (!ready || file == 0 || src == 0 || file->cluster < 2UL ||
        file->cluster >= 0xFFF0UL || off > file->size)
    {
        return -1;                    /* seyrek dosya (bosluk) desteklenmez */
    }
    bps = bytes_per_sector;
    spc = sectors_per_cluster;
    if (bps == 0 || spc == 0 || len == 0)
    {
        return 0;
    }
    if (len > 0xFFFFFFFFUL - off)
    {
        return -1;
    }
    new_size = off + len;
    grow = (new_size > file->size);  /* zincir sonunda kume ayirilacak */

    cluster_bytes = spc * bps;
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
        unsigned long sec_in_cl = cluster_off / bps;
        unsigned long sec_off = cluster_off % bps;
        unsigned long room_secs = spc - sec_in_cl;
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
        need_secs = (sec_off + want + bps - 1UL) / bps;
        if (need_secs > room_secs)
        {
            need_secs = room_secs;
        }
        if (need_secs > SECTOR_IO_MAX)
        {
            need_secs = SECTOR_IO_MAX;
        }
        lba = data_lba + (cluster - 2UL) * spc + sec_in_cl;
        if (ata_read_sectors(lba, (unsigned int)need_secs, sector_buf) != 0)
        {
            return -1;                /* kismi sektorleri koru */
        }
        take = need_secs * bps - sec_off;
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
    if (grow && dir_set_meta(file->dir_index, (unsigned short)file->cluster,
                             new_size) != 0)
    {
        return -1;
    }
    file->size = new_size;
    return (long)done;
}

int diskfs_create(const char *name, unsigned long len,
                  struct diskfs_file *out)
{
    unsigned char e[32];
    unsigned long index;
    unsigned short cluster;
    int found;
    unsigned int i;

    if (!ready || name == 0 || out == 0 || len == 0 || len > 12)
    {
        return -1;
    }
    if (dir_slot(name, len, &index, &found) != 0 || found)
    {
        return -1;                    /* ayni ad var veya kok dizin dolu */
    }
    cluster = fat_alloc();
    if (cluster == 0U)
    {
        return -1;
    }
    for (i = 0; i < 32U; i++)
    {
        e[i] = 0;
    }
    make_short_name(name, len, e);
    e[11] = 0x00U;                    /* normal dosya, LFN yok */
    e[26] = (unsigned char)(cluster & 0xFFU);
    e[27] = (unsigned char)(cluster >> 8);
    if (dir_write(index, e) != 0)
    {
        (void)fat_set(cluster, 0U);
        return -1;
    }
    out->cluster = (unsigned long)cluster;
    out->size = 0;
    out->dir_index = index;
    return 0;
}

int diskfs_load_elf(const char *name, unsigned long len,
                    const unsigned char **data, unsigned long *size)
{
    struct diskfs_file file;

    file.cluster = 0;
    file.size = 0;
    file.dir_index = 0;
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
