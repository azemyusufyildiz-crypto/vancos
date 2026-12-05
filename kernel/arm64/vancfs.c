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
#define VFS1_VERSION 3u
#define VFS1_BSIZE 1024u
#define VFS1_INOSZ 128u
#define VFS1_DIRENT 64u
#define VFS1_DIRECT 10u
#define VFS1_NAME 56
#define VFS1_JOURNAL_MAX 32u
#define VFS1_JHDR_MAGIC 0x314A4656u /* "VFJ1" journal header */
#define VFS1_JMAGIC 0x314D4656u     /* "VFM1" journal slot */
#define VFS1_SB_BACKUP 1u           /* fixed backup superblock block */
#define VFS1_MAX_FILE_BYTES ((VFS1_DIRECT + (VFS1_BSIZE/4u)) * VFS1_BSIZE)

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
    unsigned int magic;
    unsigned int seq;
    unsigned int count;
    unsigned int state; /* 1 = dirty/committing */
    unsigned int slot_magic[VFS1_JOURNAL_MAX];
    unsigned int target[VFS1_JOURNAL_MAX];
    unsigned int csum[VFS1_JOURNAL_MAX];
} __attribute__((packed)) vfs1_journal_hdr_t;

typedef struct {
    unsigned short type; /* 1=file 2=dir */
    unsigned short links;
    unsigned int size;
    unsigned int direct[VFS1_DIRECT];
    unsigned int indirect;
    unsigned int reserved[32 - 1 - 1 - VFS1_DIRECT - 1]; /* pad to 128 bytes */
} __attribute__((packed)) vfs1_inode_t;

typedef struct {
    unsigned int ino;
    unsigned char type;
    char name[VFS1_NAME + 3]; /* padded to 64 */
} __attribute__((packed)) vfs1_dirent_t;

_Static_assert(sizeof(vfs1_inode_t) == VFS1_INOSZ, "VancFS inode must be 128 bytes");
_Static_assert(sizeof(vfs1_dirent_t) == VFS1_DIRENT, "VancFS dirent must be 64 bytes");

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
    if(write_block(fs, 0, fs->jio) != 0) return -1;
    if(write_block(fs, VFS1_SB_BACKUP, fs->jio) != 0) return -1;
    return 0;
}

static int journal_begin(vancfs_t *fs);
static int journal_commit(vancfs_t *fs);

/* Test-only fault injection: fail the next journal target write. */
static int g_fail_commit_once;
int vancfs_debug_fail_commit(void) { g_fail_commit_once = 1; return 0; }

static int journal_write_hdr(vancfs_t *fs, vfs1_journal_hdr_t *jh)
{
    jh->magic = VFS1_JHDR_MAGIC;
    kmemset(fs->jio, 0, VFS1_BSIZE);
    kmemcpy(fs->jio, jh, sizeof(*jh));
    return write_block(fs, fs->sb.journal_start, fs->jio);
}

static int journal_begin(vancfs_t *fs)
{
    if(fs->sb.journal_state == 1) return 0;
    fs->sb.journal_state = 1;
    fs->sb.journal_seq++;
    fs->sb.journal_count = 0;
    if(sync_sb(fs) != 0) return -1;
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    jh.magic = VFS1_JHDR_MAGIC;
    jh.seq = fs->sb.journal_seq;
    jh.state = 1;
    return journal_write_hdr(fs, &jh);
}

static int journal_stage(vancfs_t *fs, unsigned int target_bno, const void *data, unsigned int *slot_out)
{
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    if(read_block(fs, fs->sb.journal_start, fs->jio) != 0) return -2;
    kmemcpy(&jh, fs->jio, sizeof(jh));
    if(jh.magic != VFS1_JHDR_MAGIC || jh.seq != fs->sb.journal_seq || jh.state != 1) {
        jh.magic = VFS1_JHDR_MAGIC;
        jh.seq = fs->sb.journal_seq;
        jh.state = 1;
        jh.count = 0;
    }
    /* dedupe by target */
    for(unsigned int i=0;i<jh.count && i<VFS1_JOURNAL_MAX;i++) {
        if(jh.slot_magic[i] == VFS1_JMAGIC && jh.target[i] == target_bno) {
            unsigned int data_block = fs->sb.journal_start + 1 + i;
            if(write_block(fs, data_block, data) != 0) return -2;
            jh.csum[i] = block_checksum((const unsigned char*)data);
            if(journal_write_hdr(fs, &jh) != 0) return -3;
            if(slot_out) *slot_out = i;
            return 0;
        }
    }
    if(jh.count >= VFS1_JOURNAL_MAX) {
        /* journal full: commit current batch, then start a fresh one */
        if(journal_commit(fs) != 0) return -1;
        if(journal_begin(fs) != 0) return -1;
        kmemset(&jh,0,sizeof(jh));
        jh.magic = VFS1_JHDR_MAGIC;
        jh.seq = fs->sb.journal_seq;
        jh.state = 1;
    }
    unsigned int slot = jh.count;
    unsigned int data_block = fs->sb.journal_start + 1 + slot;
    if(write_block(fs, data_block, data) != 0) return -2;
    jh.slot_magic[slot] = VFS1_JMAGIC;
    jh.target[slot] = target_bno;
    jh.csum[slot] = block_checksum((const unsigned char*)data);
    jh.count = slot + 1;
    fs->sb.journal_count = jh.count;
    if(journal_write_hdr(fs, &jh) != 0) return -3;
    if(slot_out) *slot_out = slot;
    return 0;
}

static int journal_commit(vancfs_t *fs)
{
    /* Replay staged blocks to their targets. jio is used for journal data
     * so caller-owned io/io2 metadata buffers stay intact.
     *
     * The journal is the recovery record. Do not clear it unless every
     * target write succeeded: a partial replay must stay dirty so the next
     * mount retries it instead of silently continuing with missing metadata.
     */
    vfs1_journal_hdr_t jh; kmemset(&jh,0,sizeof(jh));
    if(read_block(fs, fs->sb.journal_start, fs->jio) != 0) return -1;
    kmemcpy(&jh, fs->jio, sizeof(jh));

    if(jh.magic != VFS1_JHDR_MAGIC || jh.state != 1) {
        /* Nothing committed. A superblock that still claims dirty with no
         * valid header is an error; a clean superblock simply has no journal. */
        return (fs->sb.journal_state == 1) ? -2 : 0;
    }
    if(jh.count > VFS1_JOURNAL_MAX) return -3;

    for(unsigned int i=0;i<jh.count;i++) {
        if(jh.slot_magic[i] != VFS1_JMAGIC) return -4;
        unsigned int data_block = fs->sb.journal_start + 1 + i;
        if(read_block(fs, data_block, fs->jio) != 0) return -5;
        if(block_checksum(fs->jio) != jh.csum[i]) return -6;
        if(g_fail_commit_once) { g_fail_commit_once = 0; return -7; }
        if(write_block(fs, jh.target[i], fs->jio) != 0) return -7;
    }

    /* All metadata targets are applied. Only now clear the recovery record. */
    fs->sb.journal_state = 0;
    fs->sb.journal_count = 0;
    if(sync_sb(fs) != 0) return -8; /* leave the header dirty for retry */
    kmemset(&jh,0,sizeof(jh));
    if(journal_write_hdr(fs, &jh) != 0) return -9;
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
        unsigned int newb = fs->sb.data_start + bit;
        tab[idx] = newb;
        if(fs->sb.free_blocks) fs->sb.free_blocks--;
        if(write_block(fs, ino->indirect, fs->io2) != 0) return -4;
        kmemset(fs->io2, 0, VFS1_BSIZE);
        if(write_block(fs, newb, fs->io2) != 0) return -4;
        *bno = newb;
        return 0;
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
    int err = 0;
    if(n->fs->sb.version >= 2) {
        err = journal_begin(n->fs);
        if(err != 0) { spin_unlock_irqrestore(&n->fs->lock, f); return err; }
    }
    int r = vancfs_write_at(n->fs, n->ino, &n->din, off, buf, len);
    if(r >= 0) {
        if(n->fs->sb.version >= 2) {
            int cr = journal_commit(n->fs);
            if(cr != 0) r = cr;
        } else {
            int sr = sync_sb(n->fs);
            if(sr != 0) r = sr;
        }
    }
    spin_unlock_irqrestore(&n->fs->lock, f);
    return r;
}

static int vancfs_truncate(vnode_t *vn)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    if(read_inode(n->fs, n->ino, &n->din) != 0) { spin_unlock_irqrestore(&n->fs->lock,f); return -1; }
    int err = 0;
    if(n->fs->sb.version >= 2) {
        err = journal_begin(n->fs);
        if(err != 0) { spin_unlock_irqrestore(&n->fs->lock, f); return err; }
    }
    /* Simple truncate: free direct/indirect data blocks, keep inode. */
    for(unsigned int i=0;i<VFS1_DIRECT;i++) {
        if(n->din.direct[i]) {
            unsigned int bit = n->din.direct[i] - n->fs->sb.data_start;
            if(bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0) != 0) err = -1;
            n->din.direct[i]=0; n->fs->sb.free_blocks++;
        }
    }
    if(n->din.indirect) {
        if(read_block(n->fs, n->din.indirect, n->fs->io2)==0) {
            unsigned int *tab = (unsigned int*)n->fs->io2;
            unsigned int per = VFS1_BSIZE/4;
            for(unsigned int i=0;i<per;i++) if(tab[i]) {
                unsigned int bit = tab[i] - n->fs->sb.data_start;
                if(bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0) != 0) err = -1;
                n->fs->sb.free_blocks++;
            }
        }
        unsigned int bit = n->din.indirect - n->fs->sb.data_start;
        if(bitmap_set(n->fs, n->fs->sb.data_bitmap_start, bit, 0) != 0) err = -1;
        n->din.indirect=0; n->fs->sb.free_blocks++;
    }
    n->din.size = 0;
    if(write_inode(n->fs, n->ino, &n->din) != 0) err = -1;
    if(n->fs->sb.version >= 2) {
        int cr = journal_commit(n->fs);
        if(cr != 0 && err == 0) err = cr;
    } else {
        int sr = sync_sb(n->fs);
        if(sr != 0 && err == 0) err = sr;
    }
    spin_unlock_irqrestore(&n->fs->lock, f);
    return err;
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
    int err = 0;
    if(fs->sb.version >= 2) {
        err = journal_begin(fs);
        if(err != 0) { spin_unlock_irqrestore(&fs->lock, f); return err; }
    }
    /* check exists */
    unsigned int entries = dn->din.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        if(vancfs_read_at(fs, &dn->din, (size_t)i*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
        if(de.ino && kstrcmp(de.name,name)==0) { err = -1; goto commit; }
    }
    unsigned int ino_n;
    if(alloc_bit(fs, fs->sb.inode_bitmap_start, fs->sb.inode_count, &ino_n) != 0 || ino_n == 0) { err = -2; goto commit; }
    if(fs->sb.free_inodes) fs->sb.free_inodes--;
    vfs1_inode_t din; kmemset(&din, 0, sizeof(din));
    din.type = (type==VFS_DIR) ? 2 : 1;
    din.links = 1;
    if(write_inode(fs, ino_n, &din) != 0) { err = -3; goto commit; }
    if(dir_add(fs, dn->ino, &dn->din, name, ino_n, din.type) < 0) { err = -4; goto commit; }
    if(type == VFS_DIR) {
        if(dir_add(fs, ino_n, &din, ".", ino_n, 2) < 0) { err = -5; goto commit; }
        if(dir_add(fs, ino_n, &din, "..", dn->ino, 2) < 0) { err = -6; goto commit; }
        dn->din.links++;
        if(write_inode(fs, dn->ino, &dn->din) != 0) { err = -7; goto commit; }
    }
    if(write_inode(fs, dn->ino, &dn->din) != 0) { err = -8; goto commit; }
    if(out) *out = mk_vnode(fs, ino_n, &din, name);
commit:
    if(fs->sb.version >= 2) {
        int cr = journal_commit(fs);
        if(cr != 0 && err == 0) err = cr;
    } else {
        int sr = sync_sb(fs);
        if(sr != 0 && err == 0) err = sr;
    }
    spin_unlock_irqrestore(&fs->lock, f);
    return err;
}

static int vancfs_unlink(vnode_t *dir, const char *name)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    if(kstrcmp(name, ".")==0 || kstrcmp(name, "..")==0) return -1;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    if(read_inode(fs, dn->ino, &dn->din) != 0) { spin_unlock_irqrestore(&fs->lock,f); return -10; }
    int err = 0;
    if(fs->sb.version >= 2) {
        err = journal_begin(fs);
        if(err != 0) { spin_unlock_irqrestore(&fs->lock, f); return err; }
    }
    unsigned int entries = dn->din.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    err = -1;
    for(unsigned int i=0;i<entries;i++) {
        size_t off = (size_t)i * VFS1_DIRENT;
        if(vancfs_read_at(fs, &dn->din, off, &de, sizeof(de)) != (int)sizeof(de)) break;
        if(de.ino == 0 || kstrcmp(de.name,name)!=0) continue;
        vfs1_inode_t din;
        if(read_inode(fs, de.ino, &din)!=0) { err = -2; goto commit; }
        if(din.type==2) { /* only empty dir (except . ..) */
            unsigned int e2 = din.size / VFS1_DIRENT, cnt=0; vfs1_dirent_t de2;
            for(unsigned int j=0;j<e2;j++){ if(vancfs_read_at(fs,&din,(size_t)j*VFS1_DIRENT,&de2,sizeof(de2))==(int)sizeof(de2) && de2.ino) cnt++; }
            if(cnt > 2) { err = -3; goto commit; }
        }
        unsigned int victim = de.ino;
        err = 0;
        /* clear dirent */
        kmemset(&de, 0, sizeof(de));
        if(vancfs_write_at(fs, dn->ino, &dn->din, off, &de, sizeof(de)) < 0) err = -4;
        if(din.type == 2 && dn->din.links > 0) {
            dn->din.links--;
            if(write_inode(fs, dn->ino, &dn->din) != 0) err = -5;
        }
        /* free data blocks */
        for(unsigned int k=0;k<VFS1_DIRECT;k++) if(din.direct[k]) {
            if(bitmap_set(fs, fs->sb.data_bitmap_start, din.direct[k]-fs->sb.data_start, 0) != 0 && err == 0) err = -6;
            fs->sb.free_blocks++;
        }
        if(din.indirect) {
            if(read_block(fs,din.indirect,fs->io2)==0){ unsigned int *tab=(unsigned int*)fs->io2; for(unsigned int k=0;k<VFS1_BSIZE/4;k++) if(tab[k]) { if(bitmap_set(fs,fs->sb.data_bitmap_start,tab[k]-fs->sb.data_start,0)!=0 && err==0) err=-6; fs->sb.free_blocks++; } }
            if(bitmap_set(fs,fs->sb.data_bitmap_start,din.indirect-fs->sb.data_start,0)!=0 && err==0) err=-6;
            fs->sb.free_blocks++;
        }
        kmemset(&din,0,sizeof(din));
        if(write_inode(fs, victim, &din) != 0 && err == 0) err = -7;
        if(bitmap_set(fs, fs->sb.inode_bitmap_start, victim, 0) != 0 && err == 0) err = -8;
        fs->sb.free_inodes++;
        goto commit;
    }
commit:
    if(fs->sb.version >= 2) {
        int cr = journal_commit(fs);
        if(cr != 0 && err == 0) err = cr;
    } else {
        int sr = sync_sb(fs);
        if(sr != 0 && err == 0) err = sr;
    }
    spin_unlock_irqrestore(&fs->lock, f);
    return err;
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

/* ---------------- in-memory bitmap helpers (fsck) ---------------- */
static int mb_test(const unsigned char *bm, unsigned int bit) { return (bm[bit/8] >> (bit%8)) & 1u; }
static void mb_set(unsigned char *bm, unsigned int bit, int v)
{
    unsigned char m = (unsigned char)(1u << (bit%8));
    if(v) bm[bit/8] |= m; else bm[bit/8] &= (unsigned char)~m;
}

static int fsck_claim_alloc(vancfs_t *fs, unsigned char *claims, unsigned int data_bits,
                            unsigned int data_start, unsigned int *out)
{
    for(unsigned int b=0;b<data_bits;b++) {
        if(!mb_test(claims,b)) {
            mb_set(claims,b,1);
            unsigned int bno = data_start + b;
            kmemset(fs->jio, 0, VFS1_BSIZE);
            if(write_block(fs, bno, fs->jio) != 0) return -1;
            *out = bno;
            return 0;
        }
    }
    return -1;
}

static void fsck_unclaim_inode(vancfs_t *fs, unsigned char *claims, unsigned int data_bits,
                               unsigned int data_start, vfs1_inode_t *in)
{
    for(unsigned int d=0;d<VFS1_DIRECT;d++) {
        unsigned int b = in->direct[d];
        if(b >= data_start && (b-data_start) < data_bits) mb_set(claims, b-data_start, 0);
        in->direct[d] = 0;
    }
    if(in->indirect) {
        unsigned int ib = in->indirect;
        if(ib >= data_start && (ib-data_start) < data_bits) {
            unsigned char buf[VFS1_BSIZE];
            if(read_block(fs, ib, buf) == 0) {
                unsigned int *tab = (unsigned int*)buf;
                for(unsigned int i=0;i<VFS1_BSIZE/4u;i++) {
                    unsigned int b = tab[i];
                    if(b >= data_start && (b-data_start) < data_bits) mb_set(claims, b-data_start, 0);
                }
            }
            mb_set(claims, ib-data_start, 0);
        }
        in->indirect = 0;
    }
    in->size = 0;
}

/* Read/write a byte range inside an inode using local buffers (no fs->io). */
static int fsck_read_range(vancfs_t *fs, vfs1_inode_t *in, size_t off, void *buf, size_t len)
{
    unsigned char blk[VFS1_BSIZE];
    size_t done = 0;
    while(done < len) {
        unsigned int idx = (unsigned int)((off+done)/VFS1_BSIZE);
        unsigned int bo = (unsigned int)((off+done)%VFS1_BSIZE);
        unsigned int bno = 0;
        if(get_data_block(fs, in, idx, &bno, 0) != 0) return -1;
        if(read_block(fs, bno, blk) != 0) return -1;
        size_t chunk = VFS1_BSIZE - bo;
        if(chunk > len-done) chunk = len-done;
        kmemcpy((unsigned char*)buf+done, blk+bo, chunk);
        done += chunk;
    }
    return (int)done;
}

static int fsck_write_range(vancfs_t *fs, vfs1_inode_t *in, size_t off, const void *buf, size_t len)
{
    unsigned char blk[VFS1_BSIZE];
    size_t done = 0;
    while(done < len) {
        unsigned int idx = (unsigned int)((off+done)/VFS1_BSIZE);
        unsigned int bo = (unsigned int)((off+done)%VFS1_BSIZE);
        unsigned int bno = 0;
        if(get_data_block(fs, in, idx, &bno, 1) != 0) return -1;
        if(read_block(fs, bno, blk) != 0) return -1;
        size_t chunk = VFS1_BSIZE - bo;
        if(chunk > len-done) chunk = len-done;
        kmemcpy(blk+bo, (const unsigned char*)buf+done, chunk);
        if(tx_write_meta(fs, bno, blk) != 0) return -1;
        done += chunk;
    }
    return (int)done;
}

static int fsck_dir_append(vancfs_t *fs, vfs1_inode_t *dir, const char *name, unsigned int ino,
                           unsigned char type, unsigned char *claims, unsigned int data_bits,
                           unsigned int data_start)
{
    vfs1_dirent_t de; kmemset(&de,0,sizeof(de));
    de.ino = ino; de.type = type;
    size_t j=0; for(; name[j] && j<VFS1_NAME; j++) de.name[j]=name[j]; de.name[j]=0;
    if(dir->size + VFS1_DIRENT > VFS1_MAX_FILE_BYTES) return -1;
    /* ensure the block that will hold the entry exists */
    unsigned int idx = (unsigned int)(dir->size / VFS1_BSIZE);
    unsigned int bno = 0;
    if(get_data_block(fs, dir, idx, &bno, 0) != 0) {
        if(idx < VFS1_DIRECT) {
            if(fsck_claim_alloc(fs, claims, data_bits, data_start, &bno) != 0) return -1;
            dir->direct[idx] = bno;
        } else {
            unsigned int ii = idx - VFS1_DIRECT;
            if(dir->indirect == 0) {
                unsigned int ib = 0;
                if(fsck_claim_alloc(fs, claims, data_bits, data_start, &ib) != 0) return -1;
                dir->indirect = ib;
            }
            unsigned char tabbuf[VFS1_BSIZE];
            if(read_block(fs, dir->indirect, tabbuf) != 0) return -1;
            unsigned int *tab = (unsigned int*)tabbuf;
            if(tab[ii] == 0) {
                unsigned int nb = 0;
                if(fsck_claim_alloc(fs, claims, data_bits, data_start, &nb) != 0) return -1;
                tab[ii] = nb;
                if(tx_write_meta(fs, dir->indirect, tabbuf) != 0) return -1;
            }
            bno = tab[ii];
        }
    }
    if(fsck_write_range(fs, dir, dir->size, &de, sizeof(de)) != (int)sizeof(de)) return -1;
    dir->size += VFS1_DIRENT;
    return 0;
}

static int fsck_has_entry(vancfs_t *fs, vfs1_inode_t *dir, const char *name, unsigned int *ino_out)
{
    unsigned int entries = dir->size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int e=0;e<entries;e++) {
        if(fsck_read_range(fs, dir, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
        if(de.ino && kstrcmp(de.name, name)==0) { if(ino_out) *ino_out = de.ino; return 1; }
    }
    return 0;
}

static int vancfs_fsck(vancfs_t *fs)
{
    int issues = 0;
    unsigned int total = fs->sb.total_blocks;
    unsigned int data_start = fs->sb.data_start;
    if(data_start >= total || fs->sb.inode_count == 0) return 1;
    unsigned int data_bits = total - data_start;
    unsigned int ibm_blocks = fs->sb.inode_bitmap_blocks ? fs->sb.inode_bitmap_blocks : 1;
    unsigned int dbm_blocks = fs->sb.data_bitmap_blocks ? fs->sb.data_bitmap_blocks : 1;
    unsigned int itbl_blocks = fs->sb.inode_table_blocks;
    unsigned int ibm_bytes = ibm_blocks * VFS1_BSIZE;
    unsigned int dbm_bytes = dbm_blocks * VFS1_BSIZE;
    unsigned int itbl_bytes = itbl_blocks * VFS1_BSIZE;

    unsigned char *ibm = (unsigned char*)kzalloc(ibm_bytes);
    unsigned char *dbm = (unsigned char*)kzalloc(dbm_bytes);
    unsigned char *claims = (unsigned char*)kzalloc((data_bits + 7u)/8u + 1u);
    vfs1_inode_t *itbl = (vfs1_inode_t*)kzalloc(itbl_bytes);
    unsigned int *refs = (unsigned int*)kzalloc(sizeof(unsigned int) * fs->sb.inode_count);
    unsigned char *reachable = (unsigned char*)kzalloc(fs->sb.inode_count);
    if(!ibm || !dbm || !claims || !itbl || !refs || !reachable) {
        if(ibm) kfree(ibm); if(dbm) kfree(dbm); if(claims) kfree(claims);
        if(itbl) kfree(itbl); if(refs) kfree(refs); if(reachable) kfree(reachable);
        return 1;
    }
    for(unsigned int i=0;i<ibm_blocks;i++) read_block(fs, fs->sb.inode_bitmap_start + i, ibm + i*VFS1_BSIZE);
    for(unsigned int i=0;i<dbm_blocks;i++) read_block(fs, fs->sb.data_bitmap_start + i, dbm + i*VFS1_BSIZE);
    for(unsigned int i=0;i<itbl_blocks;i++) read_block(fs, fs->sb.inode_table_start + i, (unsigned char*)itbl + i*VFS1_BSIZE);

    if(fs->sb.version >= 2) {
        int jr = journal_begin(fs);
        if(jr != 0) {
            kfree(ibm); kfree(dbm); kfree(claims); kfree(itbl); kfree(refs); kfree(reachable);
            return -1;
        }
    }

    /* Pass 1: validate inodes and claim data blocks. */
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
        vfs1_inode_t *in = &itbl[ino];
        int allocated = mb_test(ibm, ino);
        if(!allocated) {
            if(in->type == 1 || in->type == 2) { /* bitmap lost an inode: keep data, mark used */
                mb_set(ibm, ino, 1); allocated = 1; issues++;
            } else continue;
        }
        if(in->type != 1 && in->type != 2) {
            kmemset(in, 0, sizeof(*in));
            mb_set(ibm, ino, 0);
            issues++;
            continue;
        }
        if(in->size > VFS1_MAX_FILE_BYTES) { in->size = VFS1_MAX_FILE_BYTES; issues++; }
        for(unsigned int d=0; d<VFS1_DIRECT; d++) {
            unsigned int b = in->direct[d];
            if(!b) continue;
            if(b < data_start || b >= total) { in->direct[d]=0; issues++; continue; }
            unsigned int bit = b - data_start;
            if(mb_test(claims, bit)) { in->direct[d]=0; issues++; }
            else mb_set(claims, bit, 1);
        }
        if(in->indirect) {
            unsigned int ib = in->indirect;
            if(ib < data_start || ib >= total) { in->indirect=0; issues++; }
            else {
                unsigned int bit = ib - data_start;
                if(mb_test(claims, bit)) { in->indirect=0; issues++; }
                else {
                    mb_set(claims, bit, 1);
                    unsigned char tabbuf[VFS1_BSIZE];
                    if(read_block(fs, ib, tabbuf) == 0) {
                        unsigned int *tab = (unsigned int*)tabbuf;
                        int changed = 0;
                        for(unsigned int i=0;i<VFS1_BSIZE/4u;i++) {
                            unsigned int b = tab[i];
                            if(!b) continue;
                            if(b < data_start || b >= total) { tab[i]=0; changed=1; issues++; continue; }
                            unsigned int bbit = b - data_start;
                            if(mb_test(claims, bbit)) { tab[i]=0; changed=1; issues++; }
                            else mb_set(claims, bbit, 1);
                        }
                        if(changed) tx_write_meta(fs, ib, tabbuf);
                    }
                }
            }
        }
        /* clamp size to actually reachable bytes */
        unsigned int maxb = (VFS1_DIRECT + (in->indirect ? VFS1_BSIZE/4u : 0u)) * VFS1_BSIZE;
        if(in->size > maxb) { in->size = maxb; issues++; }
    }

    /* Pass 2: validate directory entries and count references. */
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
        vfs1_inode_t *in = &itbl[ino];
        if(in->type != 2 || !mb_test(ibm, ino)) continue;
        unsigned int entries = in->size / VFS1_DIRENT;
        if(entries > 512) { entries = 512; in->size = 512*VFS1_DIRENT; issues++; }
        for(unsigned int e=0;e<entries;e++) {
            vfs1_dirent_t de;
            if(fsck_read_range(fs, in, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
            int bad = 0;
            if(de.ino == 0) continue;
            if(de.ino >= fs->sb.inode_count) bad = 1;
            else if(!mb_test(ibm, de.ino)) bad = 1;
            else if(itbl[de.ino].type != 1 && itbl[de.ino].type != 2) bad = 1;
            if(de.name[0] == 0) bad = 1;
            if(!bad) {
                for(unsigned int p=0;p<e;p++) {
                    vfs1_dirent_t pd;
                    if(fsck_read_range(fs, in, (size_t)p*VFS1_DIRENT, &pd, sizeof(pd)) != (int)sizeof(pd)) break;
                    if(pd.ino && kstrcmp(pd.name, de.name)==0) { bad = 1; break; }
                }
            }
            if(bad) {
                kmemset(&de, 0, sizeof(de));
                fsck_write_range(fs, in, (size_t)e*VFS1_DIRENT, &de, sizeof(de));
                issues++;
            } else {
                refs[de.ino]++;
            }
        }
    }

    /* Pass 3: ensure . and .. exist for every directory. */
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
        vfs1_inode_t *in = &itbl[ino];
        if(in->type != 2 || !mb_test(ibm, ino)) continue;
        unsigned int dot_ino = 0, dotdot_ino = 0;
        if(!fsck_has_entry(fs, in, ".", &dot_ino)) {
            if(fsck_dir_append(fs, in, ".", ino, 2, claims, data_bits, data_start) == 0) refs[ino]++;
            issues++;
        } else if(dot_ino != ino) {
            if(dot_ino < fs->sb.inode_count && refs[dot_ino]) refs[dot_ino]--;
            refs[ino]++;
            unsigned int entries = in->size / VFS1_DIRENT;
            vfs1_dirent_t de;
            for(unsigned int e=0;e<entries;e++) {
                if(fsck_read_range(fs, in, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
                if(de.ino && kstrcmp(de.name,".")==0) { de.ino=ino; fsck_write_range(fs,in,(size_t)e*VFS1_DIRENT,&de,sizeof(de)); break; }
            }
            issues++;
        }
        if(!fsck_has_entry(fs, in, "..", &dotdot_ino)) {
            unsigned int parent = fs->sb.root_ino;
            if(fsck_dir_append(fs, in, "..", parent, 2, claims, data_bits, data_start) == 0) refs[parent]++;
            issues++;
        } else if(dotdot_ino >= fs->sb.inode_count || itbl[dotdot_ino].type != 2) {
            if(dotdot_ino < fs->sb.inode_count && refs[dotdot_ino]) refs[dotdot_ino]--;
            refs[fs->sb.root_ino]++;
            unsigned int entries = in->size / VFS1_DIRENT;
            vfs1_dirent_t de;
            for(unsigned int e=0;e<entries;e++) {
                if(fsck_read_range(fs, in, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
                if(de.ino && kstrcmp(de.name,"..")==0) { de.ino=fs->sb.root_ino; fsck_write_range(fs,in,(size_t)e*VFS1_DIRENT,&de,sizeof(de)); break; }
            }
            issues++;
        }
    }

    /* Pass 4: reachability from root, then reconnect true orphans to
     * /lost+found. Only inodes unreachable from the root are orphans; a
     * disconnected directory keeps its own "." entry, so refs==0 is not a
     * reliable orphan test. */
    vfs1_inode_t *root = &itbl[fs->sb.root_ino];
    if(root->type == 2) {
        unsigned int *queue = (unsigned int*)kzalloc(sizeof(unsigned int) * fs->sb.inode_count);
        if(queue) {
            unsigned int qh = 0, qt = 0;
            reachable[fs->sb.root_ino] = 1;
            queue[qt++] = fs->sb.root_ino;
            while(qh < qt) {
                unsigned int cur = queue[qh++];
                vfs1_inode_t *cd = &itbl[cur];
                if(cd->type != 2) continue;
                unsigned int entries = cd->size / VFS1_DIRENT;
                for(unsigned int e=0;e<entries;e++) {
                    vfs1_dirent_t de;
                    if(fsck_read_range(fs, cd, (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
                    if(!de.ino || de.ino >= fs->sb.inode_count) continue;
                    if(!mb_test(ibm, de.ino)) continue;
                    if(itbl[de.ino].type != 1 && itbl[de.ino].type != 2) continue;
                    if(!reachable[de.ino]) {
                        reachable[de.ino] = 1;
                        if(qt < fs->sb.inode_count) queue[qt++] = de.ino;
                    }
                }
            }
            kfree(queue);
        }

        int any_orphan = 0;
        for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
            if(!mb_test(ibm, ino)) continue;
            if(itbl[ino].type != 1 && itbl[ino].type != 2) continue;
            if(!reachable[ino]) { any_orphan = 1; break; }
        }

        unsigned int lf_ino = 0;
        if(any_orphan) {
            int lf_ok = fsck_has_entry(fs, root, "lost+found", &lf_ino) &&
                        lf_ino < fs->sb.inode_count && itbl[lf_ino].type == 2;
            if(!lf_ok) {
                unsigned int candidate = 0;
                for(unsigned int i=2;i<fs->sb.inode_count;i++) {
                    if(itbl[i].type == 0 && !mb_test(ibm,i)) { candidate = i; break; }
                }
                if(candidate) {
                    vfs1_inode_t *lf = &itbl[candidate];
                    kmemset(lf, 0, sizeof(*lf));
                    lf->type = 2; lf->links = 2; lf->size = 2*VFS1_DIRENT;
                    unsigned int db = 0;
                    if(fsck_claim_alloc(fs, claims, data_bits, data_start, &db) == 0) {
                        vfs1_dirent_t d0, d1;
                        kmemset(&d0,0,sizeof(d0)); d0.ino=candidate; d0.type=2; kstrcpy(d0.name,".");
                        kmemset(&d1,0,sizeof(d1)); d1.ino=fs->sb.root_ino; d1.type=2; kstrcpy(d1.name,"..");
                        unsigned char dbuf[VFS1_BSIZE]; kmemset(dbuf,0,sizeof(dbuf));
                        kmemcpy(dbuf, &d0, sizeof(d0));
                        kmemcpy(dbuf+sizeof(d0), &d1, sizeof(d1));
                        write_block(fs, db, dbuf);
                        lf->direct[0] = db;
                        mb_set(ibm, candidate, 1);
                        if(fsck_dir_append(fs, root, "lost+found", candidate, 2, claims, data_bits, data_start) == 0) {
                            lf_ino = candidate;
                            refs[candidate] = 2;      /* own "." + root entry */
                            refs[fs->sb.root_ino]++;  /* lf ".." */
                            reachable[candidate] = 1;
                            issues++;
                        } else {
                            fsck_unclaim_inode(fs, claims, data_bits, data_start, lf);
                            mb_set(ibm, candidate, 0);
                        }
                    }
                }
            }

            if(lf_ino && lf_ino < fs->sb.inode_count) {
                vfs1_inode_t *lf = &itbl[lf_ino];
                /* Reconnect directories first and mark their subtrees reachable,
                 * so files inside an orphan directory are not duplicated. */
                for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
                    if(ino == fs->sb.root_ino || ino == lf_ino) continue;
                    if(!mb_test(ibm, ino)) continue;
                    if(itbl[ino].type != 2) continue;
                    if(reachable[ino]) continue;
                    char nm[32]; int p=0;
                    const char *pre = "orphan";
                    for(int i=0;pre[i];i++) nm[p++]=pre[i];
                    unsigned int v = ino; char tmp[12]; int t=0;
                    if(v==0) tmp[t++]='0';
                    while(v) { tmp[t++]=(char)('0'+v%10); v/=10; }
                    while(t>0) nm[p++]=tmp[--t];
                    nm[p]=0;
                    if(fsck_dir_append(fs, lf, nm, ino, 2, claims, data_bits, data_start) == 0) {
                        refs[ino]++;         /* new parent entry */
                        issues++;
                        unsigned int entries = itbl[ino].size / VFS1_DIRENT;
                        vfs1_dirent_t de;
                        for(unsigned int e=0;e<entries;e++) {
                            if(fsck_read_range(fs, &itbl[ino], (size_t)e*VFS1_DIRENT, &de, sizeof(de)) != (int)sizeof(de)) break;
                            if(de.ino && kstrcmp(de.name,"..")==0) {
                                if(de.ino < fs->sb.inode_count && refs[de.ino]) refs[de.ino]--;
                                de.ino = lf_ino;
                                fsck_write_range(fs, &itbl[ino], (size_t)e*VFS1_DIRENT, &de, sizeof(de));
                                refs[lf_ino]++;
                                break;
                            }
                        }
                        unsigned int *q2 = (unsigned int*)kzalloc(sizeof(unsigned int) * fs->sb.inode_count);
                        if(q2) {
                            unsigned int qh=0, qt=0;
                            reachable[ino] = 1;
                            q2[qt++] = ino;
                            while(qh < qt) {
                                unsigned int cur = q2[qh++];
                                vfs1_inode_t *cd = &itbl[cur];
                                if(cd->type != 2) continue;
                                unsigned int en = cd->size / VFS1_DIRENT;
                                for(unsigned int e=0;e<en;e++) {
                                    vfs1_dirent_t dd;
                                    if(fsck_read_range(fs, cd, (size_t)e*VFS1_DIRENT, &dd, sizeof(dd)) != (int)sizeof(dd)) break;
                                    if(!dd.ino || dd.ino >= fs->sb.inode_count) continue;
                                    if(!mb_test(ibm, dd.ino)) continue;
                                    if(itbl[dd.ino].type != 1 && itbl[dd.ino].type != 2) continue;
                                    if(!reachable[dd.ino]) {
                                        reachable[dd.ino] = 1;
                                        if(qt < fs->sb.inode_count) q2[qt++] = dd.ino;
                                    }
                                }
                            }
                            kfree(q2);
                        }
                    }
                }
                /* Remaining unreachable regular files. */
                for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
                    if(ino == fs->sb.root_ino || ino == lf_ino) continue;
                    if(!mb_test(ibm, ino)) continue;
                    if(itbl[ino].type != 1) continue;
                    if(reachable[ino]) continue;
                    char nm[32]; int p=0;
                    const char *pre = "orphan";
                    for(int i=0;pre[i];i++) nm[p++]=pre[i];
                    unsigned int v = ino; char tmp[12]; int t=0;
                    if(v==0) tmp[t++]='0';
                    while(v) { tmp[t++]=(char)('0'+v%10); v/=10; }
                    while(t>0) nm[p++]=tmp[--t];
                    nm[p]=0;
                    if(fsck_dir_append(fs, lf, nm, ino, 1, claims, data_bits, data_start) == 0) {
                        refs[ino]++;
                        reachable[ino] = 1;
                        issues++;
                    }
                }
            }
        }
    }

    /* Pass 5: recompute link counts from the validated dirent graph. */
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++) {
        vfs1_inode_t *in = &itbl[ino];
        if((in->type != 1 && in->type != 2) || !mb_test(ibm, ino)) continue;
        unsigned int want = refs[ino];
        if(in->type == 2 && want < 2) want = 2;
        if(in->type == 1 && want < 1) want = 1;
        if(in->links != want) { in->links = (unsigned short)want; issues++; }
    }

    /* Pass 6: rebuild bitmaps from truth. */
    kmemset(ibm, 0, ibm_bytes);
    mb_set(ibm, 0, 1);
    for(unsigned int ino=1; ino<fs->sb.inode_count; ino++)
        if(itbl[ino].type == 1 || itbl[ino].type == 2) mb_set(ibm, ino, 1);
    kmemset(dbm, 0, dbm_bytes);
    for(unsigned int b=0;b<data_bits;b++) if(mb_test(claims,b)) mb_set(dbm,b,1);

    /* write back metadata */
    for(unsigned int i=0;i<itbl_blocks;i++) tx_write_meta(fs, fs->sb.inode_table_start + i, (unsigned char*)itbl + i*VFS1_BSIZE);
    for(unsigned int i=0;i<ibm_blocks;i++) tx_write_meta(fs, fs->sb.inode_bitmap_start + i, ibm + i*VFS1_BSIZE);
    for(unsigned int i=0;i<dbm_blocks;i++) tx_write_meta(fs, fs->sb.data_bitmap_start + i, dbm + i*VFS1_BSIZE);

    /* free counters */
    unsigned int free_inodes = 0, free_blocks = 0;
    for(unsigned int i=0;i<fs->sb.inode_count;i++) if(!mb_test(ibm,i)) free_inodes++;
    for(unsigned int b=0;b<data_bits;b++) if(!mb_test(claims,b)) free_blocks++;
    if(fs->sb.free_inodes != free_inodes) { fs->sb.free_inodes = free_inodes; issues++; }
    if(fs->sb.free_blocks != free_blocks) { fs->sb.free_blocks = free_blocks; issues++; }

    int fatal = 0;
    if(fs->sb.version >= 2) {
        int jr = journal_commit(fs);
        if(jr != 0) fatal = -11; /* keep journal dirty, refuse the mount */
    }
    if(sync_sb(fs) != 0 && fatal == 0) fatal = -12;

    kfree(ibm); kfree(dbm); kfree(claims); kfree(itbl); kfree(refs); kfree(reachable);
    return fatal ? fatal : issues;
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
    int sb_ok = 0;
    if(read_block(fs, 0, fs->io) == 0) {
        kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
        if(fs->sb.magic == VFS1_MAGIC && fs->sb.bsize == VFS1_BSIZE &&
           fs->sb.version >= 1 && fs->sb.version <= VFS1_VERSION &&
           sb_checksum_calc(&fs->sb) == fs->sb.checksum) sb_ok = 1;
    }
    if(!sb_ok) {
        kprintf("vancfs: primary superblock bad, trying backup\n");
        if(read_block(fs, VFS1_SB_BACKUP, fs->io) != 0) return -4;
        kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
        if(fs->sb.magic != VFS1_MAGIC || fs->sb.bsize != VFS1_BSIZE ||
           fs->sb.version < 1 || fs->sb.version > VFS1_VERSION ||
           sb_checksum_calc(&fs->sb) != fs->sb.checksum) return -6;
        kprintf("vancfs: backup superblock used\n");
    }
    if(fs->sb.version >= 2) {
        int jr = vancfs_replay_journal(fs);
        if(jr != 0) {
            kprintf("vancfs: journal replay failed %d, refusing mount\n", jr);
            return -9;
        }
        int fsck = vancfs_fsck(fs);
        if(fsck < 0) {
            kprintf("vancfs: fsck error %d, refusing mount\n", fsck);
            return -10;
        }
        if(fsck != 0) kprintf("vancfs: fsck repaired/issues=%d\n", fsck);
        else kprintf("vancfs: fsck clean\n");
    } else {
        sync_sb(fs); /* upgrade metadata copies on next write path */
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
    if(block_read(dev, 0, 2, buf) == 0) {
        vfs1_super_t *sb = (vfs1_super_t*)buf;
        if(sb->magic == VFS1_MAGIC) return 0;
    }
    /* accept a valid backup superblock so mount can recover */
    if(block_read(dev, (unsigned long)VFS1_SB_BACKUP * 2, 2, buf) == 0) {
        vfs1_super_t *sb = (vfs1_super_t*)buf;
        if(sb->magic == VFS1_MAGIC) return 0;
    }
    return -3;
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
    if(fs->sb.version >= 2) {
        int jr = vancfs_replay_journal(fs);
        if(jr != 0) {
            kfree(fs->io); kfree(fs->io2); kfree(fs->jio); kfree(fs);
            return jr;
        }
    }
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
    int jr = journal_begin(fs);
    if(jr != 0) {
        kfree(fs->io); kfree(fs->io2); kfree(fs->jio); kfree(fs);
        return jr;
    }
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

void cmd_vancfs_debug_failcommit(void)
{
    vancfs_debug_fail_commit();
    kprintf("vancfs.debug: fail next commit\n");
}

/* Deliberately corrupt on-disk metadata to exercise fsck repair paths:
 *  - invalidate one root directory entry (dangling dirent)
 *  - create an allocated inode + data block with no directory entry (orphan)
 * Runs without journaling on purpose; fsck must fix both. */
int vancfs_debug_corrupt(void)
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

    vfs1_inode_t root;
    if(read_inode(fs, fs->sb.root_ino, &root) != 0) return -6;
    unsigned int root_db = root.direct[0];
    if(!root_db) return -7;

    /* 1) invalidate a real directory entry */
    if(read_block(fs, root_db, fs->io) != 0) return -8;
    vfs1_dirent_t *de = (vfs1_dirent_t*)fs->io;
    unsigned int entries = root.size / VFS1_DIRENT;
    int hit = 0;
    /* prefer victim.txt so tests can keep other files intact */
    for(unsigned int i=0;i<entries && i<(VFS1_BSIZE/VFS1_DIRENT);i++) {
        if(de[i].ino == 0) continue;
        if(kstrcmp(de[i].name,"victim.txt")==0) { de[i].ino = 0x7FFFFFFFu; hit = 1; break; }
    }
    if(!hit) {
        for(unsigned int i=0;i<entries && i<(VFS1_BSIZE/VFS1_DIRENT);i++) {
            if(de[i].ino == 0) continue;
            if(kstrcmp(de[i].name,".")==0 || kstrcmp(de[i].name,"..")==0) continue;
            de[i].ino = 0x7FFFFFFFu; /* dangling */
            hit = 1;
            break;
        }
    }
    if(write_block(fs, root_db, fs->io) != 0) return -9;

    /* 2) allocate an inode + data block without any dirent (orphan) */
    unsigned char ibm[VFS1_BSIZE], dbm[VFS1_BSIZE];
    if(read_block(fs, fs->sb.inode_bitmap_start, ibm) != 0) return -10;
    int free_ino = -1;
    for(unsigned int i=2;i<fs->sb.inode_count;i++) {
        if(!((ibm[i/8] >> (i%8)) & 1u)) { free_ino = (int)i; ibm[i/8] |= (unsigned char)(1u<<(i%8)); break; }
    }
    if(free_ino < 0) return -11;
    if(write_block(fs, fs->sb.inode_bitmap_start, ibm) != 0) return -12;

    if(read_block(fs, fs->sb.data_bitmap_start, dbm) != 0) return -13;
    unsigned int data_bits = fs->sb.total_blocks - fs->sb.data_start;
    int free_bit = -1;
    for(unsigned int b=0;b<data_bits;b++) {
        if(!((dbm[b/8] >> (b%8)) & 1u)) { free_bit = (int)b; dbm[b/8] |= (unsigned char)(1u<<(b%8)); break; }
    }
    if(free_bit < 0) return -14;
    if(write_block(fs, fs->sb.data_bitmap_start, dbm) != 0) return -15;
    unsigned int abs = fs->sb.data_start + (unsigned int)free_bit;

    vfs1_inode_t orph; kmemset(&orph, 0, sizeof(orph));
    orph.type = 1; orph.links = 1; orph.size = 12; orph.direct[0] = abs;
    unsigned int off = (unsigned int)free_ino * VFS1_INOSZ;
    unsigned int blk = fs->sb.inode_table_start + off / VFS1_BSIZE;
    unsigned int bo = off % VFS1_BSIZE;
    if(read_block(fs, blk, fs->io) != 0) return -16;
    kmemcpy(fs->io + bo, &orph, sizeof(orph));
    if(write_block(fs, blk, fs->io) != 0) return -17;

    kmemset(fs->io, 0, VFS1_BSIZE);
    kmemcpy(fs->io, "orphan-data\n", 12);
    if(write_block(fs, abs, fs->io) != 0) return -18;

    kfree(fs->io); kfree(fs->io2); kfree(fs->jio); kfree(fs);
    return hit ? 0 : 1;
}

void cmd_vancfs_debug_corrupt(void)
{
    int r = vancfs_debug_corrupt();
    kprintf(r==0?"vancfs.debug: corrupted dirent + orphan inode\n":"vancfs.debug: corrupt failed %d\n", r);
}

/* Zero the primary superblock while keeping the backup intact. */
int vancfs_debug_bad_super(void)
{
    block_dev_t *bd = block_first();
    if(!bd) return -1;
    unsigned char z[VFS1_BSIZE];
    kmemset(z, 0, sizeof(z));
    return block_write(bd, 0, VFS1_BSIZE / 512u, z);
}

void cmd_vancfs_debug_badsb(void)
{
    int r = vancfs_debug_bad_super();
    kprintf(r==0?"vancfs.debug: primary superblock zeroed (backup kept)\n":"vancfs.debug: badsb failed %d\n", r);
}

int vancfs_format(block_dev_t *dev)
{
    if(!dev) return -1;
    unsigned int total = 4096; /* 4MB default */
    unsigned int inode_count = 256;
    unsigned int ibm_blocks = 1;
    unsigned int dbm_blocks = 1;
    unsigned int itbl_blocks = (inode_count * VFS1_INOSZ + VFS1_BSIZE - 1) / VFS1_BSIZE;
    /* block 0 = superblock, block 1 = backup superblock, then metadata */
    unsigned int meta_base = VFS1_SB_BACKUP + 1u;
    unsigned int journal_start = meta_base + ibm_blocks + dbm_blocks + itbl_blocks;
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
    sb.inode_bitmap_start=meta_base; sb.inode_bitmap_blocks=ibm_blocks;
    sb.data_bitmap_start=meta_base+ibm_blocks; sb.data_bitmap_blocks=dbm_blocks;
    sb.inode_table_start=meta_base+ibm_blocks+dbm_blocks; sb.inode_table_blocks=itbl_blocks;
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
    block_write(dev, (unsigned long)VFS1_SB_BACKUP*2, 2, blk);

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
    block_write(dev, (unsigned long)VFS1_SB_BACKUP*2, 2, blk);

    kfree(blk);
    return 0;
}
