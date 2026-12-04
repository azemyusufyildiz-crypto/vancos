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
#define VFS1_VERSION 1u
#define VFS1_BSIZE 1024u
#define VFS1_INOSZ 128u
#define VFS1_DIRENT 64u
#define VFS1_DIRECT 10u
#define VFS1_NAME 56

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
    unsigned int checksum; /* simple sum of first 60 bytes as u32 words */
} __attribute__((packed)) vfs1_super_t;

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
    unsigned char *io;      /* one block buffer */
    unsigned char *io2;
    vfs_mount_t *mnt;
} vancfs_t;

typedef struct vancfs_node {
    unsigned int ino;
    vfs1_inode_t din;
    vnode_t vnode;
    vancfs_t *fs;
} vancfs_node_t;

static const vnode_ops_t vancfs_vops;

static unsigned int sb_checksum(vfs1_super_t *sb)
{
    unsigned int sum = 0;
    unsigned int *p = (unsigned int*)sb;
    for(unsigned int i=0;i<15;i++) sum += p[i]; /* 60 bytes */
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
    fs->sb.checksum = sb_checksum(&fs->sb);
    kmemset(fs->io, 0, VFS1_BSIZE);
    kmemcpy(fs->io, &fs->sb, sizeof(fs->sb));
    return write_block(fs, 0, fs->io);
}

static int bitmap_get(vancfs_t *fs, unsigned int start, unsigned int bit)
{
    unsigned int blk = start + bit / (VFS1_BSIZE * 8u);
    unsigned int off = bit % (VFS1_BSIZE * 8u);
    if(read_block(fs, blk, fs->io) != 0) return -1;
    return (fs->io[off/8] >> (off%8)) & 1u;
}

static int bitmap_set(vancfs_t *fs, unsigned int start, unsigned int bit, int val)
{
    unsigned int blk = start + bit / (VFS1_BSIZE * 8u);
    unsigned int off = bit % (VFS1_BSIZE * 8u);
    if(read_block(fs, blk, fs->io) != 0) return -1;
    unsigned char mask = (unsigned char)(1u << (off%8));
    if(val) fs->io[off/8] |= mask; else fs->io[off/8] &= (unsigned char)~mask;
    return write_block(fs, blk, fs->io);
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
    return write_block(fs, blk, fs->io);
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
    if(dn->din.type != 2) return -1;
    unsigned int entries = dn->din.size / VFS1_DIRENT;
    vfs1_dirent_t de;
    for(unsigned int i=0;i<entries;i++) {
        int r = vancfs_read_at(fs, &dn->din, (size_t)i * VFS1_DIRENT, &de, sizeof(de));
        if(r != (int)sizeof(de)) break;
        if(de.ino == 0) continue;
        if(kstrncmp(de.name, name, VFS1_NAME)==0 && kstrcmp(de.name, name)==0) {
            vfs1_inode_t din;
            if(read_inode(fs, de.ino, &din) != 0) return -1;
            *out = mk_vnode(fs, de.ino, &din, name);
            return *out ? 0 : -1;
        }
    }
    return -1;
}

static int vancfs_readdir(vnode_t *dir, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out)
{
    vancfs_node_t *dn = (vancfs_node_t*)dir->fs_data;
    vancfs_t *fs = dn->fs;
    unsigned int entries = dn->din.size / VFS1_DIRENT;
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
            return 0;
        }
        seen++;
    }
    return -1;
}

static int vancfs_read(vnode_t *vn, size_t off, void *buf, size_t len)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    int r = vancfs_read_at(n->fs, &n->din, off, buf, len);
    spin_unlock_irqrestore(&n->fs->lock, f);
    return r;
}

static int vancfs_write(vnode_t *vn, size_t off, const void *buf, size_t len)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
    int r = vancfs_write_at(n->fs, n->ino, &n->din, off, buf, len);
    if(r>=0) sync_sb(n->fs);
    spin_unlock_irqrestore(&n->fs->lock, f);
    return r;
}

static int vancfs_truncate(vnode_t *vn)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    unsigned long f; spin_lock_irqsave(&n->fs->lock, &f);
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
    sync_sb(n->fs);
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
    sync_sb(fs);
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
        sync_sb(fs);
        spin_unlock_irqrestore(&fs->lock,f);
        return 0;
    }
    spin_unlock_irqrestore(&fs->lock, f);
    return -1;
}

static int vancfs_stat_size(vnode_t *vn, size_t *size_out)
{
    vancfs_node_t *n = (vancfs_node_t*)vn->fs_data;
    if(size_out) *size_out = n->din.size;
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

static int vancfs_mount(vfs_mount_t *mnt, const char *devname)
{
    block_dev_t *bd = devname ? block_find(devname) : block_first();
    if(!bd) return -1;
    vancfs_t *fs = (vancfs_t*)kzalloc(sizeof(vancfs_t));
    if(!fs) return -2;
    fs->dev = bd;
    fs->io = (unsigned char*)kmalloc(VFS1_BSIZE);
    fs->io2 = (unsigned char*)kmalloc(VFS1_BSIZE);
    if(!fs->io || !fs->io2) return -3;
    fs->lock = (spinlock_t)SPINLOCK_INIT;
    if(read_block(fs, 0, fs->io) != 0) return -4;
    kmemcpy(&fs->sb, fs->io, sizeof(fs->sb));
    if(fs->sb.magic != VFS1_MAGIC || fs->sb.version != VFS1_VERSION || fs->sb.bsize != VFS1_BSIZE) return -5;
    if(sb_checksum(&fs->sb) != fs->sb.checksum) return -6;
    fs->mnt = mnt;
    vfs1_inode_t root_din;
    if(read_inode(fs, fs->sb.root_ino, &root_din) != 0) return -7;
    mnt->root = mk_vnode(fs, fs->sb.root_ino, &root_din, "/");
    mnt->fs_data = fs;
    return mnt->root ? 0 : -8;
}

static int vancfs_sync(vfs_mount_t *mnt)
{
    vancfs_t *fs = (vancfs_t*)mnt->fs_data;
    if(!fs) return -1;
    unsigned long f; spin_lock_irqsave(&fs->lock, &f);
    int r = sync_sb(fs);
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

int vancfs_format(block_dev_t *dev)
{
    if(!dev) return -1;
    unsigned int total = 4096; /* 4MB default */
    unsigned int inode_count = 256;
    unsigned int ibm_blocks = 1;
    unsigned int dbm_blocks = 1;
    unsigned int itbl_blocks = (inode_count * VFS1_INOSZ + VFS1_BSIZE - 1) / VFS1_BSIZE;
    unsigned int data_start = 1 + ibm_blocks + dbm_blocks + itbl_blocks;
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
    sb.data_bitmap_start=2; sb.data_bitmap_blocks=dbm_blocks;
    sb.inode_table_start=3; sb.inode_table_blocks=itbl_blocks;
    sb.data_start=data_start;
    sb.free_inodes=inode_count-2; /* 0 reserved, 1 root */
    sb.free_blocks=total-data_start;
    sb.root_ino=1;
    sb.checksum = sb_checksum(&sb);
    kmemset(blk,0,VFS1_BSIZE); kmemcpy(blk,&sb,sizeof(sb));
    block_write(dev, 0, 2, blk);

    /* inode bitmap: mark 0 and 1 */
    kmemset(blk,0,VFS1_BSIZE); blk[0] = 0x03;
    block_write(dev, 2, 2, blk);
    /* data bitmap clear */
    kmemset(blk,0,VFS1_BSIZE); block_write(dev, 4, 2, blk);

    /* root inode */
    vfs1_inode_t root; kmemset(&root,0,sizeof(root)); root.type=2; root.links=2;
    /* allocate first data block for root */
    unsigned int root_db = data_start;
    root.direct[0] = root_db;
    sb.free_blocks--;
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
    sb.checksum = sb_checksum(&sb);
    kmemset(blk,0,VFS1_BSIZE); kmemcpy(blk,&sb,sizeof(sb));
    block_write(dev, 0, 2, blk);

    kfree(blk);
    return 0;
}
