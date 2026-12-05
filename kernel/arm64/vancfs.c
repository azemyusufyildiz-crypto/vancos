#include "vancfs.h"
#include "kheap.h"
#include "lib.h"
#include "spinlock.h"

/*
 * VancFS v1 - simple experimental persistent filesystem for VancOs ARM64.
 *
 * Layout (1KB blocks, block 0 = superblock):
 *   [super][inode_bitmap][data_bitmap][inode_table...][data...]
 *
 * Limits: no journaling, no permissions/uid/gid, no symlinks/hardlinks,
 * no rename, direct+single-indirect blocks, fixed inode/dirent sizes.
 * This is intentionally small and honest, not ext2/FAT compatible.
 */

#define VFS1_MAGIC 0x31465356u /* "VSF1" little-endian */
#define VFS1_VERSION 2u
#define VFS1_BSIZE 1024u
#define VFS1_INOSZ 128u
#define VFS1_DIRENT 64u
#define VFS1_DIRECT 10u
#define VFS1_NAME 56
#define VFS1_JOURNAL_MAX 32u

typedef struct {
    unsigned int magic;
    unsigned int version;
    unsigned int bsize;
    unsigned int total_blocks;
    unsigned int inode_count;
    unsigned int inode_bitmap_start;
    unsigned int inode_bitmap_blocks;
    unsigned int data_bitmap_start;
    unsigned int data_bitmap_blocks;
    unsigned int inode_table_start;
    unsigned int inode_table_blocks;
    unsigned int data_start;
    unsigned int free_inodes;
    unsigned int free_blocks;
    unsigned int root_ino;
    unsigned int checksum; /* sum of first 84 bytes as u32 words (21 words) */

    /* v2 journal (metadata redo log) */
    unsigned int journal_start;   /* block number of journal header */
    unsigned int journal_blocks;  /* total blocks in journal area incl header */
    unsigned int journal_seq;
    unsigned int journal_state;   /* 0=clean,1=dirty */
    unsigned int journal_count;   /* valid entries */
} __attribute__((packed)) vfs1_super_t;

typedef struct {
    unsigned int target[VFS1_JOURNAL_MAX];
    unsigned int csum[VFS1_JOURNAL_MAX];
} __attribute__((packed)) vfs1_journal_hdr_t;

typedef struct {
    unsigned short type; /* 1=file 2=dir */
    unsigned short links;
    unsigned int size;
    unsigned int direct[VFS1_DIRECT];
    unsigned int indirect;
    unsigned int reserved[32 - 2 - 1 - VFS1_DIRECT - 1]; /* pad to 128 bytes */
} __attribute__((packed)) vfs1_inode_t;

typedef struct {
    unsigned int ino;
    unsigned char type;
    char name[VFS1_NAME + 3]; /* padded to 64 */
} __attribute__((packed)) vfs1_dirent_t;

typedef struct vancfs {
    block_dev_t *dev;
    vfs1_super_t sb;
    spinlock_t lock;
    unsigned char *io;      /* block buffer A */
    unsigned char *io2;     /* block buffer B */
    unsigned char *jio;     /* journal scratch buffer */
    vfs_mount_t *mnt;
} vancfs_t;

static vancfs_t *g_vancfs;

typedef struct vancfs_node {
    unsigned int ino;
    vfs1_inode_t din;
    vnode_t vnode;
    vancfs_t *fs;
} vancfs_node_t;

static const vnode_ops_t vancfs_vops;

static unsigned int sb_checksum_calc(vfs1_super_t *sb)
{
    /* checksum covers all header words except checksum itself */
    unsigned int sum = 0;
    unsigned int *p = (unsigned int*)sb;
    for(unsigned int i=0;i<(sizeof(vfs1_super_t)/4u);i++) {
        if(i == 15) continue; /* checksum field */
        sum += p[i];
    }
    return sum;
}

static unsigned int block_checksum(const unsigned char *blk)
{
    unsigned int sum = 0;
    const unsigned int *p = (const unsigned int*)blk;
    for(unsigned int i=0;i<VFS1_BSIZE/4u;i++) sum ^= (p[i] + i * 0x9e3779b9u);
    return sum;
}

static int read_block(vancfs_t *fs, unsigned int bno, void *buf)
{
    /* 1024-byte FS block = 2 x 512-byte sectors */
    unsigned long sec = (unsigned long)bno * (VFS1_BSIZE / 512u);
    return block_read(fs->dev, sec, VFS1_BSIZE / 512u, buf);
}

static int write_block(vancfs_t *fs, unsigned int bno, const void *buf)
{
    unsigned long sec = (unsigned long)bno * (VFS1_BSIZE / 512u);
    return block_write(fs->dev, sec, VFS1_BSIZE / 512u, buf);
}

static int sync_sb(vancfs_t *fs)
{
    fs->sb.checksum = sb_checksum_calc(&fs->sb);
    kmemset(fs->jio, 0, VFS1_BSIZE);
    kmemcpy(fs->jio, &fs->sb, sizeof(fs->sb));
    return write_block(fs, 0, fs->jio);
}

static int journal_begin(vancfs_t *fs);
static int journal_commit(vancfs_t *fs);

static int journal_write_hdr(vancfs_t *fs, vfs1_journal_hdr_t *jh)
{
    kmemset(fs->jio, 0, VFS1_BSIZE);
    kmemcpy(fs->jio, jh, sizeof(*jh));
    return write_block(fs, fs->sb.journal_start, fs->jio);
}

static int journal_begin(vancfs_t *fs)
{
    if(fs->sb.journal_state == 1) return 0; /* already dirty */
    fs->sb.journal_state = 1;
    fs->sb.journal_seq++;
    fs->sb.journal_count = 0;
    if(sync_sb(fs) != 0) return -1;
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    return journal_write_hdr(fs, &jh);
}

static int journal_stage(vancfs_t *fs, unsigned int target_bno, const void *data, unsigned int *slot_out)
{
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    if(read_block(fs, fs->sb.journal_start, fs->jio) == 0) kmemcpy(&jh, fs->jio, sizeof(jh));
    /* dedupe: if same target already staged, update that slot */
    for(unsigned int i=0;i<fs->sb.journal_count && i<VFS1_JOURNAL_MAX;i++) {
        if(jh.target[i] == target_bno) {
            unsigned int data_block = fs->sb.journal_start + 1 + i;
            if(write_block(fs, data_block, data) != 0) return -2;
            jh.csum[i] = block_checksum((const unsigned char*)data);
            if(journal_write_hdr(fs, &jh) != 0) return -3;
            if(slot_out) *slot_out = i;
            return 0;
        }
    }
    if(fs->sb.journal_count >= VFS1_JOURNAL_MAX) {
        /* overflow: commit current batch and start fresh */
        if(journal_commit(fs) != 0) return -1;
        if(journal_begin(fs) != 0) return -1;
        kmemset(&jh,0,sizeof(jh));
    }
    unsigned int slot = fs->sb.journal_count;
    unsigned int data_block = fs->sb.journal_start + 1 + slot;
    if(write_block(fs, data_block, data) != 0) return -2;
    jh.target[slot] = target_bno;
    jh.csum[slot] = block_checksum((const unsigned char*)data);
    if(journal_write_hdr(fs, &jh) != 0) return -3;
    fs->sb.journal_count = slot + 1;
    if(slot_out) *slot_out = slot;
    return 0;
}

static int journal_commit(vancfs_t *fs)
{
    /* replay staged blocks to targets. Use jio as data buffer (NOT io/io2,
     * which callers may be using for in-flight metadata blocks). */
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    unsigned char hdr[VFS1_BSIZE];
    if(read_block(fs, fs->sb.journal_start, hdr) != 0) return -1;
    kmemcpy(&jh, hdr, sizeof(jh));
    for(unsigned int i=0;i<fs->sb.journal_count && i<VFS1_JOURNAL_MAX;i++) {
        unsigned int data_block = fs->sb.journal_start + 1 + i;
        if(read_block(fs, data_block, fs->jio) != 0) return -2;
        if(block_checksum(fs->jio) != jh.csum[i]) return -3;
        if(write_block(fs, jh.target[i], fs->jio) != 0) return -4;
    }
    /* clear */
    fs->sb.journal_state = 0;
    fs->sb.journal_count = 0;
    if(sync_sb(fs) != 0) return -5;
    kmemset(&jh,0,sizeof(jh));
    journal_write_hdr(fs, &jh);
    return 0;
}

static int vancfs_replay_journal(vancfs_t *fs)
{
    if(fs->sb.journal_state == 0) return 0;
    kprintf("vancfs: dirty journal (seq=%u count=%u), replaying...\n", fs->sb.journal_seq, fs->sb.journal_count);
    int r = journal_commit(fs);
    if(r == 0) kprintf("vancfs: journal replay OK\n");
    else kprintf("vancfs: journal replay failed %d\n", r);
    return r;
}

static int bitmap_get(vancfs_t *fs, unsigned int start, unsigned int bit)
{
    unsigned int blk = start + bit / (VFS1_BSIZE * 8u);
    unsigned int off = bit % (VFS1_BSIZE * 8u);
    if(read_block(fs, blk, fs->io) != 0) return -1;
    return (fs->io[off/8] >> (off%8)) & 1u;
}

static int tx_write_meta(vancfs_t *fs, unsigned int bno, const void *data)
{
    /* stage to journal then apply to target */
    if(journal_stage(fs, bno, data, 0) != 0) return -10;
    return write_block(fs, bno, data);
}

static int bitmap_set(vancfs_t *fs, unsigned int start, unsigned int bit, int val)
{
    unsigned int blk = start + bit / (VFS1_BSIZE * 8u);
    unsigned int off = bit % (VFS1_BSIZE * 8u);
    if(read_block(fs, blk, fs->io) != 0) return -1;
    unsigned char mask = (unsigned char)(1u << (off%8));
    if(val) fs->io[off/8] |= mask; else fs->io[off/8] &= (unsigned char)~mask;
    return tx_write_meta(fs, blk, fs->io);
}

static int alloc_bit(vancfs_t *fs, unsigned int start, unsigned int nbits, unsigned int *out)
{
    for(unsigned int b=0;b<nbits;b++) {
        int g = bitmap_get(fs, start, b);
        if(g == 0) { if(bitmap_set(fs, start, b, 1) != 0) return -1; *out = b; return 0; }
    }
    return -1;
}

static int read_inode(vancfs_t *fs, unsigned int ino, vfs1_inode_t *out)
{
    if(ino == 0 || ino >= fs->sb.inode_count) return -1;
    unsigned int off = ino * VFS1_INOSZ;
    unsigned int blk = fs->sb.inode_table_start + off / VFS1_BSIZE;
    unsigned int bo = off % VFS1_BSIZE;
    if(read_block(fs, blk, fs->io) != 0) return -1;
    kmemcpy(out, fs->io + bo, sizeof(*out));
    return 0;
}

static int write_inode(vancfs_t *fs, unsigned int ino, const vfs1_inode_t *in)
{
    if(ino == 0 || ino >= fs->sb.inode_count) return -1;
    unsigned int off = ino * VFS1_INOSZ;
    unsigned int blk = fs->sb.inode_table_start + off / VFS1_BSIZE;
    unsigned int bo = off % VFS1_BSIZE;
    if(read_block(fs, blk, fs->io) != 0) return -1;
    kmemcpy(fs->io + bo, in, sizeof(*in));
    return tx_write_meta(fs, blk, fs->io);
}

static int get_data_block(vancfs_t *fs, vfs1_inode_t *ino, unsigned int idx, unsigned int *bno, int alloc)
{
    if(idx < VFS1_DIRECT) {
        if(ino->direct[idx] == 0) {
            if(!alloc) return -2;
            unsigned int bit;
            if(alloc_bit(fs, fs->sb.data_bitmap_start, fs->sb.total_blocks - fs->sb.data_start, &bit) != 0) return -3;
            unsigned int abs = fs->sb.data_start + bit;
            ino->direct[idx] = abs;
            if(fs->sb.free_blocks) fs->sb.free_blocks--;
            /* zero block */
            kmemset(fs->io2, 0, VFS1_BSIZE);
            if(write_block(fs, abs, fs->io2) != 0) return -4;
        }
        *bno = ino->direct[idx];
        return 0;
    }
    idx -= VFS1_DIRECT;
    unsigned int per = VFS1_BSIZE / 4u;
    if(idx >= per) return -5; /* single-indirect only */
    if(ino->indirect == 0) {
        if(!alloc) return -2;
        unsigned int bit;
        if(alloc_bit(fs, fs->sb.data_bitmap_start, fs->sb.total_blocks - fs->sb.data_start, &bit) != 0) return -3;
        ino->indirect = fs->sb.data_start + bit;
        if(fs->sb.free_blocks) fs->sb.free_blocks--;
        kmemset(fs->io2, 0, VFS1_BSIZE);
        if(write_block(fs, ino->indirect, fs->io2) != 0) return -4;
    }
    if(read_block(fs, ino->indirect, fs->io2) != 0) return -6;
    unsigned int *tab = (unsigned int*)fs->io2;
    if(tab[idx] == 0) {
        if(!alloc) return -2;
        unsigned int bit;
        if(alloc_bit(fs, fs->sb.data_bitmap_start, fs->sb.total_blocks - fs->sb.data_start, &bit) != 0) return -3;
        tab[idx] = fs->sb.data_start + bit;
        if(fs->sb.free_blocks) fs->sb.free_blocks--;
        if(write_block(fs, ino->indirect, fs->io2) != 0) return -4;
        kmemset(fs->io2, 0, VFS1_BSIZE);
        if(write_block(fs, tab[idx], fs->io2) != 0) return -4;
        if(read_block(fs, ino->indirect, fs->io2) != 0) return -6; /* restore io2 for caller? not needed */
    }
    *bno = tab[idx];
    return 0;
}

static int vancfs_read_at(vancfs_t *fs, vfs1_inode_t *ino, size_t off, void *buf, size_t len)
{
    if(off >= ino->size) return 0;
    if(len > ino->size - off) len = ino->size - off;
    size_t done = 0;
    unsigned char *out = (unsigned char*)buf;
    while(done < len) {
        unsigned int idx = (unsigned int)((off + done) / VFS1_BSIZE);
        unsigned int bo = (unsigned int)((off + done) % VFS1_BSIZE);
        unsigned int bno = 0;
        int r = get_data_block(fs, ino, idx, &bno, 0);
        size_t chunk = VFS1_BSIZE - bo;
        if(chunk > len - done) chunk = len - done;
        if(r != 0) { kmemset(out + done, 0, chunk); done += chunk; continue; }
        if(read_block(fs, bno, fs->io) != 0) return -1;
        kmemcpy(out + done, fs->io + bo, chunk);
        done += chunk;
    }
    return (int)done;
}

static int vancfs_write_at(vancfs_t *fs, unsigned int ino_n, vfs1_inode_t *ino, size_t off, const void *buf, size_t len)
{
    size_t done = 0;
    const unsigned char *in = (const unsigned char*)buf;
    while(done < len) {
        unsigned int idx = (unsigned int)((off + done) / VFS1_BSIZE);
        unsigned int bo = (unsigned int)((off + done) % VFS1_BSIZE);
        unsigned int bno = 0;
        int r = get_data_block(fs, ino, idx, &bno, 1);
        if(r != 0) return -1;
        if(read_block(fs, bno, fs->io) != 0) return -1;
        size_t chunk = VFS1_BSIZE - bo;
        if(chunk > len - done) chunk = len - done;
        kmemcpy(fs->io + bo, in + done, chunk);
        if(write_block(fs, bno, fs->io) != 0) return -1;
        done += chunk;
    }
    unsigned int end = (unsigned int)(off + len);
    if(end > ino->size) ino->size = end;
    if(write_inode(fs, ino_n, ino) != 0) return -1;
    return (int)done;
}

static vnode_t *mk_vnode(vancfs_t *fs, unsigned int ino_n, vfs1_inode_t *din, const char *name);

static int vancfs_lookup(vnode_t *dir, const char *name, vnode_t **out)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    vfs1_inode_t din_dir;
    if(read_inode(fs, dn->ino, &din_dir) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -1; }
    dn->din = din_dir;
    if(din_dir.type != 2) { spin_unlock_irqrestore(&fs->lock,f); return -1; }
    unsigned int entries = din_dir.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        int r = vancfs_read_at(fs, &dn->din, (size_t)i * VFS1_DIRENT, &de, sizeof(de));
        if(r != (int)sizeof(de)) break;
        if(de.ino == 0) continue;
        if(kstrncmp(de.name, name, VFS1_NAME)==0 && kstrcmp(de.name, name)==0) {
            vfs1_inode_t din;
            if(read_inode(fs, de.ino, &din) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -1; }
            *out = mk_vnode(fs, de.ino, &din, name);
            spin_unlock_irqrestore(&fs->lock,f);
            return *out ? 0 : -1;
        }
    }
    spin_unlock_irqrestore(&fs->lock,f);
    return -1;
}

static int vancfs_readdir(vnode_t *dir, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    vfs1_inode_t din_dir;
    if(read_inode(fs, dn->ino, &din_dir) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -1; }
    dn->din = din_dir;
    unsigned int entries = din_dir.size / VFS1_DIRENT;
    unsigned int seen = 0;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        int r = vancfs_read_at(fs, &dn->din, (size_t)i * VFS1_DIRENT, &de, sizeof(de));
        if(r != (int)sizeof(de)) break;
        if(de.ino == 0) continue;
        if(seen == idx) {
            size_t j=0; for(; de.name[j] && j<VFS_NAME_MAX-1; j++) name_out[j]=de.name[j]; name_out[j]=0;
            vfs1_inode_t din;
            if(type_out) *type_out = (de.type==2) ? VFS_DIR : VFS_FILE;
            if(size_out) {
                *size_out = 0;
                if(read_inode(fs, de.ino, &din)==0) *size_out = din.size;
            }
            spin_unlock_irqrestore(&fs->lock,f);
            return 0;
        }
        seen++;
    }
    spin_unlock_irqrestore(&fs->lock,f);
    return -1;
}

static int vancfs_read(vnode_t *vn, size_t off, void *buf, size_t len)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    if(read_inode(n->fs, n->ino, &n->din) != 0) { spin_unlock_irqrestore(&n->fs->lock,f); return -1; }
    int r = vancfs_read_at(n->fs, &n->din, off, buf, len);
    spin_unlock_irqrestore(&n->fs->lock, f);
    return r;
}

static int vancfs_write(vnode_t *vn, size_t off, const void *buf, size_t len)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    if(read_inode(n->fs, n->ino, &n->din) != 0) { spin_unlock_irqrestore(&n->fs->lock,f); return -1; }
    if(n->fs->sb.version >= 2) journal_begin(n->fs);
    int r = vancfs_write_at(n->fs, n->ino, &n->din, off, buf, len);
    if(r>=0) {
        if(n->fs->sb.version >= 2) journal_commit(n->fs);
        else sync_sb(n->fs);
    }
    spin_unlock_irqrestore(&n->fs->lock, f);
    return r;
}

static int vancfs_truncate(vnode_t *vn)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    if(read_inode(n->fs, n->ino, &n->din) != 0) { spin_unlock_irqrestore(&n->fs->lock,f); return -1; }
    if(n->fs->sb.version >= 2) journal_begin(n->fs);
    /* Simple truncate: free direct/indirect data blocks, keep inode. */
    for(unsigned int i=0;i<VFS1_DIRECT;i++) {
        if(n->din.direct[i]) {
            unsigned int bit = n->din.direct[i] - n->fs->sb.data_start;
            bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0);
            n->din.direct[i]=0; n->fs->sb.free_blocks++;
        }
    }
    if(n->din.indirect) {
        if(read_block(n->fs, n->din.indirect, n->fs->io2)==0) {
            unsigned int *tab = (unsigned int*)n->fs->io2;
            unsigned int per = VFS1_BSIZE/4;
            for(unsigned int i=0;i<per;i++) if(tab[i]) {
                unsigned int bit = tab[i] - n->fs->sb.data_start;
                bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0);
                n->fs->sb.free_blocks++;
            }
        }
        unsigned int bit = n->din.indirect - n->fs->sb.data_start;
        bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0);
        n->din.indirect=0; n->fs->sb.free_blocks++;
    }
    n->din.size = 0;
    write_inode(n->fs, n->ino, &n->din);
    if(n->fs->sb.version >= 2) journal_commit(n->fs); else sync_sb(n->fs);
    spin_unlock_irqrestore(&n->fs->lock, f);
    return 0;
}

static int dir_add(vancfs_t *fs, unsigned int dir_ino, vfs1_inode_t *dir_din, const char *name, unsigned int ino, unsigned char type)
{
    vfs1_dirent_t de; kmemset(&de, 0, sizeof(de));
    de.ino = ino; de.type = type;
    size_t j=0; for(; name[j] && j<VFS1_NAME; j++) de.name[j]=name[j]; de.name[j]=0;
    return vancfs_write_at(fs, dir_ino, dir_din, dir_din->size, &de, sizeof(de));
}

static int vancfs_create(vnode_t *dir, const char *name, vfs_type_t type, vnode_t **out)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    if(read_inode(fs, dn->ino, &dn->din) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -10; }
    if(fs->sb.version >= 2) journal_begin(fs);
    /* check exists */
    unsigned int entries = dn->din.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        if(vancfs_read_at(fs, &dn->din, (size_t)i*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
        if(de.ino && kstrcmp(de.name,name)==0) { spin_unlock_irqrestore(&fs->lock, f); return -1; }
    }
    unsigned int ino_n;
    if(alloc_bit(fs, fs->sb.inode_bitmap_start, fs->sb.inode_count, &ino_n) != 0 || ino_n == 0) { spin_unlock_irqrestore(&fs->lock, f); return -2; }
    if(fs->sb.free_inodes) fs->sb.free_inodes--;
    vfs1_inode_t din; kmemset(&din, 0, sizeof(din));
    din.type = (type==VFS_DIR) ? 2 : 1;
    din.links = 1;
    if(write_inode(fs, ino_n, &din) != 0) { spin_unlock_irqrestore(&fs->lock, f); return -3; }
    if(dir_add(fs, dn->ino, &dn->din, name, ino_n, din.type) < 0) { spin_unlock_irqrestore(&fs->lock, f); return -4; }
    if(type == VFS_DIR) {
        dir_add(fs, ino_n, &din, ".", ino_n, 2);
        dir_add(fs, ino_n, &din, "..", dn->ino, 2);
        dn->din.links++;
        write_inode(fs, dn->ino, &dn->din);
    }
    write_inode(fs, dn->ino, &dn->din);
    if(fs->sb.version >= 2) journal_commit(fs); else sync_sb(fs);
    if(out) *out = mk_vnode(fs, ino_n, &din, name);
    spin_unlock_irqrestore(&fs->lock, f);
    return 0;
}

static int vancfs_unlink(vnode_t *dir, const char *name)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    if(kstrcmp(name, ".")==0 || kstrcmp(name, "..")==0) return -1;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    if(read_inode(fs, dn->ino, &dn->din) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -10; }
    if(fs->sb.version >= 2) journal_begin(fs);
    unsigned int entries = dn->din.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        size_t off = (size_t)i * VFS1_DIRENT;
        if(vancfs_read_at(fs, &dn->din, off, &de, sizeof(de)) != (int)sizeof(de)) break;
        if(de.ino == 0 || kstrcmp(de.name,name)!=0) continue;
        vfs1_inode_t din; if(read_inode(fs, de.ino, &din)!=0) { spin_unlock_irqrestore(&fs->lock,f); return -2; }
        if(din.type==2) { /* only empty dir (except . ..) */
            unsigned int e2 = din.size / VFS1_DIRENT, cnt=0; vfs1_dirent_t de2;
            for(unsigned int j=0;j<e2;j++){ if(vancfs_read_at(fs,&din,(size_t)j*VFS1_DIRENT,&de2,sizeof(de2))==(int)sizeof(de2) && de2.ino) cnt++; }
            if(cnt > 2) { spin_unlock_irqrestore(&fs->lock,f); return -3; }
        }
        unsigned int victim = de.ino;
        /* clear dirent */
        kmemset(&de, 0, sizeof(de));
        vancfs_write_at(fs, dn->ino, &dn->din, off, &de, sizeof(de));
        /* free data blocks */
        for(unsigned int k=0;k<VFS1_DIRECT;k++) if(din.direct[k]) { bitmap_set(fs, fs->sb.data_bitmap_start, din.direct[k]-fs->sb.data_start, 0); fs->sb.free_blocks++; }
        if(din.indirect) {
            if(read_block(fs,din.indirect,fs->io2)==0){ unsigned int *tab=(unsigned int*)fs->io2; for(unsigned int k=0;k<VFS1_BSIZE/4;k++) if(tab[k]) { bitmap_set(fs,fs->sb.data_bitmap_start,tab[k]-fs->sb.data_start,0); fs->sb.free_blocks++; } }
            bitmap_set(fs,fs->sb.data_bitmap_start,din.indirect-fs->sb.data_start,0); fs->sb.free_blocks++;
        }
        kmemset(&din,0,sizeof(din));
        write_inode(fs, victim, &din);
        bitmap_set(fs, fs->sb.inode_bitmap_start, victim, 0);
        fs->sb.free_inodes++;
        if(fs->sb.version >= 2) journal_commit(fs); else sync_sb(fs);
        spin_unlock_irqrestore(&fs->lock,f);
        return 0;
    }
    spin_unlock_irqrestore(&fs->lock, f);
    return -1;
}

static int vancfs_stat_size(vnode_t *vn, size_t *size_out)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    if(read_inode(n->fs, n->ino, &n->din) == 0) {
        if(size_out) *size_out = n->din.size;
    } else {
        if(size_out) *size_out = n->din.size;
    }
    spin_unlock_irqrestore(&n->fs->lock, f);
    return 0;
}

static const vnode_ops_t vancfs_vops = {
    .lookup = vancfs_lookup,
    .readdir = vancfs_readdir,
    .read = vancfs_read,
    .write = vancfs_write,
    .truncate = vancfs_truncate,
    .create = vancfs_create,
    .unlink = vancfs_unlink,
    .stat_size = vancfs_stat_size,
};

static vnode_t *mk_vnode(vancfs_t *fs, unsigned int ino_n, vfs1_inode_t *din, const char *name)
{
    vancfs_node_t *n = (vancfs_node_t*)kzalloc(sizeof(vancfs_node_t));
    if(!n) return 0;
    n->ino = ino_n; n->din = *din; n->fs = fs;
    n->vnode.type = (din->type==2) ? VFS_DIR : VFS_FILE;
    n->vnode.ops = &vancfs_vops;
    n->vnode.mnt = fs->mnt;
    n->vnode.fs_data = n;
    n->vnode.refcount = 1;
    size_t i=0; for(; name && name[i] && i<VFS_NAME_MAX-1; i++) n->vnode.name[i]=name[i]; n->vnode.name[i]=0;
    return &n->vnode;
}

static int vancfs_fsck(vancfs_t *fs)
{
    if(fs->sb.version >= 2) journal_begin(fs);
    int issues = 0;
    /* recompute free bit counts */
    unsigned int free_inodes = 0, free_blocks = 0;
    unsigned int data_bits = fs->sb.total_blocks - fs->sb.data_start;
    for(unsigned int i=0;i<fs->sb.inode_count;i++) {
        int g = bitmap_get(fs, fs->sb.inode_bitmap_start, i);
        if(g == 0) free_inodes++;
    }
    for(unsigned int i=0;i<data_bits;i++) {
        int g = bitmap_get(fs, fs->sb.data_bitmap_start, i);
        if(g == 0) free_blocks++;
    }
    /* inode 0 and root should be allocated */
    if(bitmap_get(fs, fs->sb.inode_bitmap_start, 0) != 1) { bitmap_set(fs, fs->sb.inode_bitmap_start, 0, 1); issues++; }
    if(bitmap_get(fs, fs->sb.inode_bitmap_start, fs->sb.root_ino) != 1) { bitmap_set(fs, fs->sb.inode_bitmap_start, fs->sb.root_ino, 1); issues++; }

    /* validate allocated inodes and dirents */
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
        if(bitmap_get(fs, fs->sb.inode_bitmap_start, ino) != 1) continue;
        vfs1_inode_t din;
        if(read_inode(fs, ino, &din) != 0) { issues++; continue; }
        if(din.type != 1 && din.type != 2) { /* bad inode, clear */ kmemset(&din,0,sizeof(din)); write_inode(fs, ino, &din); bitmap_set(fs, fs->sb.inode_bitmap_start, ino, 0); issues++; continue; }
        if(din.type == 2) {
            unsigned int entries = din.size / VFS1_DIRENT;
            vfs1_dirent_t de;
            for(unsigned int e=0;e<entries;e++) {
                if(vancfs_read_at(fs, &din, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
                if(de.ino == 0) continue;
                if(de.ino >= fs->sb.inode_count || bitmap_get(fs, fs->sb.inode_bitmap_start, de.ino) != 1) {
                    /* dangling dirent */
                    kmemset(&de,0,sizeof(de));
                    /* write zeroed dirent back directly */
                    unsigned int idx = (unsigned int)(((size_t)e*VFS1_DIRENT) / VFS1_BSIZE);
                    unsigned int bo = (unsigned int)(((size_t)e*VFS1_DIRENT) % VFS1_BSIZE);
                    unsigned int bno=0;
                    if(get_data_block(fs, &din, idx, &bno, 0)==0 && read_block(fs,bno,fs->io)==0) {
                        kmemset(fs->io+bo,0,sizeof(de));
                        tx_write_meta(fs,bno,fs->io);
                        issues++;
                    }
                }
            }
        }
    }

    /* recompute free counts after repairs */
    free_inodes = 0; free_blocks = 0;
    for(unsigned int i=0;i<fs->sb.inode_count;i++) if(bitmap_get(fs, fs->sb.inode_bitmap_start, i) == 0) free_inodes++;
    for(unsigned int i=0;i<data_bits;i++) if(bitmap_get(fs, fs->sb.data_bitmap_start, i) == 0) free_blocks++;
    if(fs->sb.free_inodes != free_inodes) { fs->sb.free_inodes = free_inodes; issues++; }
    if(fs->sb.free_blocks != free_blocks) { fs->sb.free_blocks = free_blocks; issues++; }
    if(issues) {
        if(fs->sb.version >= 2) journal_commit(fs);
        else sync_sb(fs);
    } else {
        if(fs->sb.version >= 2) { fs->sb.journal_state=0; fs->sb.journal_count=0; sync_sb(fs); }
    }
    return issues;
}

static int vancfs_mount(vfs_mount_t *mnt, const char *devname)
{
    block_dev_t *bd = devname ? block_find(devname) : block_first();
    if(!bd) return -1;
    vancfs_t *fs = (vancfs_t*)kzalloc(sizeof(vancfs_t));
    if(!fs) return -2;
    fs->dev = bd;
    fs->io = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->io2 = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->jio = (unsigned char*)kmalloc(VFS1_BSIZE);
    if(!fs->io || !fs->io2 || !fs->jio) return -3;
    fs->lock = (spinlock_t)SPINLOCK_INIT;
    if(read_block(fs, 0, fs->io) != 0) return -4;
    kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
    if(fs->sb.magic != VFS1_MAGIC || fs->sb.bsize != VFS1_BSIZE) return -5;
    if(fs->sb.version != 1 && fs->sb.version != 2) return -5;
    if(sb_checksum_calc(&fs->sb) != fs->sb.checksum) {
        kprintf("vancfs: bad superblock checksum\n");
        return -6;
    }
    if(fs->sb.version >= 2) {
        if(vancfs_replay_journal(fs) != 0) kprintf("vancfs: journal replay issue (continuing)\n");
        int fsck = vancfs_fsck(fs);
        if(fsck != 0) kprintf("vancfs: fsck repaired/issues=%d\n", fsck);
        else kprintf("vancfs: fsck clean\n");
    }
    fs->mnt = mnt;
    vfs1_inode_t root_din;
    if(read_inode(fs, fs->sb.root_ino, &root_din) != 0) return -7;
    mnt->root = mk_vnode(fs, fs->sb.root_ino, &root_din, "/");
    mnt->fs_data = fs;
    g_vancfs = fs;
    return mnt->root ? 0 : -8;
}

static int vancfs_sync(vfs_mount_t *mnt)
{
    vancfs_t *fs = (vancfs_t*)mnt->fs_data;
    if(!fs) return -1;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    int r = 0;
    if(fs->sb.journal_state == 1) r = journal_commit(fs);
    if(r == 0) r = sync_sb(fs);
    spin_unlock_irqrestore(&fs->lock, f);
    return r;
}

const vfs_fs_ops_t vancfs_fs_ops = {
    .name = "vancfs",
    .mount = vancfs_mount,
    .sync = vancfs_sync,
};

int vancfs_probe(block_dev_t *dev)
{
    if(!dev) return -1;
    unsigned char buf[1024];
    unsigned long sec = 0;
    if(block_read(dev, sec, 2, buf) != 0) return -2;
    vfs1_super_t *sb = (vfs1_super_t*)buf;
    if(sb->magic != VFS1_MAGIC) return -3;
    return 0;
}

static int vancfs_fsck_on_dev(block_dev_t *bd)
{
    vancfs_t *fs = (vancfs_t*)kzalloc(sizeof(vancfs_t));
    if(!fs) return -1;
    fs->dev = bd;
    fs->io = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->io2 = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->jio = (unsigned char*)kmalloc(VFS1_BSIZE);
    if(!fs->io || !fs->io2 || !fs->jio) return -2;
    fs->lock = (spinlock_t)SPINLOCK_INIT;
    if(read_block(fs, 0, fs->io) != 0) return -3;
    kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
    if(fs->sb.magic != VFS1_MAGIC) return -4;
    if(sb_checksum_calc(&fs->sb) != fs->sb.checksum) return -5;
    if(fs->sb.version >= 2) vancfs_replay_journal(fs);
    int issues = vancfs_fsck(fs);
    kfree(fs->io); kfree(fs->io2); kfree(fs->jio); kfree(fs);
    return issues;
}

int vancfs_fsck_cmd(void)
{
    block_dev_t *bd = block_first();
    if(!bd) return -1;
    return vancfs_fsck_on_dev(bd);
}

void cmd_fsck(void)
{
    int r = vancfs_fsck_cmd();
    if(r < 0) kprintf("fsck.vancfs: error %d\n", r);
    else if(r == 0) kprintf("fsck.vancfs: clean\n");
    else kprintf("fsck.vancfs: repaired issues=%d\n", r);
}

int vancfs_debug_mark_dirty(void)
{
    block_dev_t *bd = block_first();
    if(!bd) return -1;
    vancfs_t *fs = (vancfs_t*)kzalloc(sizeof(vancfs_t));
    if(!fs) return -2;
    fs->dev = bd;
    fs->io = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->io2 = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->jio = (unsigned char*)kmalloc(VFS1_BSIZE);
    if(!fs->io || !fs->io2 || !fs->jio) return -3;
    fs->lock = (spinlock_t)SPINLOCK_INIT;
    if(read_block(fs, 0, fs->io) != 0) return -4;
    kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
    if(fs->sb.magic != VFS1_MAGIC || fs->sb.version < 2) return -5;
    /* simulate unfinished tx: mark dirty and stage a harmless superblock rewrite in journal */
    journal_begin(fs);
    /* stage current root inode block as a no-op replay target */
    unsigned int ino_blk = fs->sb.inode_table_start;
    if(read_block(fs, ino_blk, fs->io) == 0) journal_stage(fs, ino_blk, fs->io, 0);
    /* leave dirty on purpose (no commit) */
    sync_sb(fs);
    kfree(fs->io); kfree(fs->io2); kfree(fs->jio); kfree(fs);
    return 0;
}

void cmd_vancfs_debug_dirty(void)
{
    int r = vancfs_debug_mark_dirty();
    kprintf(r==0?"vancfs.debug: marked journal dirty (no commit)\n":"vancfs.debug: failed %d\n", r);
}

int vancfs_format(block_dev_t *dev)
{
    if(!dev) return -1;
    unsigned int total = 4096; /* 4MB default */
    unsigned int inode_count = 256;
    unsigned int ibm_blocks = 1;
    unsigned int dbm_blocks = 1;
    unsigned int itbl_blocks = (inode_count * VFS1_INOSZ + VFS1_BSIZE - 1) / VFS1_BSIZE;
    unsigned int journal_start = 1 + ibm_blocks + dbm_blocks + itbl_blocks;
    unsigned int journal_blocks = 1 + VFS1_JOURNAL_MAX; /* header + slots */
    unsigned int data_start = journal_start + journal_blocks;
    if(data_start >= total) return -2;
    unsigned char *blk = (unsigned char*)kmalloc(VFS1_BSIZE);
    if(!blk) return -3;

    /* zero all */
    kmemset(blk, 0, VFS1_BSIZE);
    for(unsigned int b=0;b<total;b++) block_write(dev, (unsigned long)b*2, 2, blk);

    vfs1_super_t sb; kmemset(&sb, 0, sizeof(sb));
    sb.magic=VFS1_MAGIC; sb.version=VFS1_VERSION; sb.bsize=VFS1_BSIZE;
    sb.total_blocks=total; sb.inode_count=inode_count;
    sb.inode_bitmap_start=1; sb.inode_bitmap_blocks=ibm_blocks;
    sb.data_bitmap_start=1+ibm_blocks; sb.data_bitmap_blocks=dbm_blocks;
    sb.inode_table_start=1+ibm_blocks+dbm_blocks; sb.inode_table_blocks=itbl_blocks;
    sb.data_start=data_start;
    sb.free_inodes=inode_count-2; /* 0 reserved, 1 root */
    sb.free_blocks=total-data_start-1; /* root data block allocated */
    sb.root_ino=1;
    sb.journal_start = journal_start;
    sb.journal_blocks = journal_blocks;
    sb.journal_seq = 0;
    sb.journal_state = 0;
    sb.journal_count = 0;
    sb.checksum = sb_checksum_calc(&sb);
    kmemset(blk,0,VFS1_BSIZE); kmemcpy(blk,&sb,sizeof(sb));
    block_write(dev, 0, 2, blk);

    /* inode bitmap: mark 0 and 1 */
    kmemset(blk,0,VFS1_BSIZE); blk[0] = 0x03;
    block_write(dev, (unsigned long)sb.inode_bitmap_start*2, 2, blk);
    /* data bitmap clear */
    kmemset(blk,0,VFS1_BSIZE); block_write(dev, (unsigned long)sb.data_bitmap_start*2, 2, blk);
    /* journal header clear */
    kmemset(blk,0,VFS1_BSIZE); block_write(dev, (unsigned long)sb.journal_start*2, 2, blk);

    /* root inode */
    vfs1_inode_t root; kmemset(&root,0,sizeof(root)); root.type=2; root.links=2;
    /* allocate first data block for root */
    unsigned int root_db = data_start;
    root.direct[0] = root_db;
    /* write inode table block */
    kmemset(blk,0,VFS1_BSIZE);
    kmemcpy(blk + VFS1_INOSZ * 1, &root, sizeof(root));
    block_write(dev, (unsigned long)sb.inode_table_start*2, 2, blk);
    /* mark data bitmap bit 0 */
    kmemset(blk,0,VFS1_BSIZE); blk[0]=0x01; block_write(dev, (unsigned long)sb.data_bitmap_start*2, 2, blk);
    /* root dir entries . and .. */
    kmemset(blk,0,VFS1_BSIZE);
    vfs1_dirent_t *de = (vfs1_dirent_t*)blk;
    de[0].ino=1; de[0].type=2; kstrcpy(de[0].name, ".");
    de[1].ino=1; de[1].type=2; kstrcpy(de[1].name, "..");
    block_write(dev, (unsigned long)root_db*2, 2, blk);
    /* update root size and sb */
    root.size = 2*VFS1_DIRENT;
    kmemset(blk,0,VFS1_BSIZE); kmemcpy(blk + VFS1_INOSZ * 1, &root, sizeof(root));
    block_write(dev, (unsigned long)sb.inode_table_start*2, 2, blk);
    sb.checksum = sb_checksum_calc(&sb);
    kmemset(blk,0,VFS1_BSIZE); kmemcpy(blk,&sb,sizeof(sb));
    block_write(dev, 0, 2, blk);

    kfree(blk);
    return 0;
}
