#include "fs.h"
#include "vfs.h"
#include "kheap.h"
#include "lib.h"
#include "uart.h"
#include "virtio_blk.h"
#include "block.h"
#include "ramfs.h"

/* Compatibility shim: old RAMFS API on top of VFS. 
 * fs_resolve returns a cached fs_node_t with a data snapshot for files.
 * This is intentionally simple: callers use the node immediately. */

#define FS_CACHE 8
static fs_node_t cache[FS_CACHE];
static unsigned int cache_next;

static void cache_clear_one(fs_node_t *n)
{
    if(n->data) { kfree(n->data); n->data = 0; }
    if(n->vn) { vnode_put(n->vn); n->vn = 0; }
    n->size = 0; n->cap = 0; n->child = 0; n->next = 0; n->parent = 0; n->name[0]=0; n->path[0]=0;
}

static fs_node_t *cache_alloc(void)
{
    fs_node_t *n = &cache[cache_next % FS_CACHE];
    cache_next++;
    cache_clear_one(n);
    return n;
}

static void path_copy(char *dst, const char *src, size_t max)
{
    size_t i=0; if(!src) src="";
    for(; src[i] && i+1<max; i++) dst[i]=src[i];
    dst[i]=0;
}

void fs_init(void)
{
    for(int i=0;i<FS_CACHE;i++) kmemset(&cache[i], 0, sizeof(cache[i]));
    cache_next = 0;
    block_init();
    vfs_init();
    /* Mount ramfs at / */
    if(vfs_mount("/", &ramfs_fs_ops, 0) == 0) {
        vnode_t *root = 0;
        if(vfs_lookup("/", &root)==0) { ramfs_seed(root); vnode_put(root); }
    }
}

fs_node_t *fs_resolve(const char *path)
{
    const char *p = (path && *path) ? path : vfs_cwd();
    vnode_t *vn = 0;
    if(vfs_lookup(p, &vn) != 0) return 0;
    fs_node_t *n = cache_alloc();
    n->vn = vn; /* takes ownership of ref from lookup */
    n->type = (vn->type == VFS_DIR) ? FS_DIR : FS_FILE;
    path_copy(n->name, vn->name, sizeof(n->name));
    path_copy(n->path, p, sizeof(n->path));
    if(vn->type == VFS_FILE) {
        size_t sz = 0;
        if(vn->ops && vn->ops->stat_size) vn->ops->stat_size(vn, &sz);
        n->size = sz;
        n->cap = sz + 1;
        n->data = (char*)kmalloc(n->cap);
        if(n->data) {
            kmemset(n->data, 0, n->cap);
            if(sz > 0 && vn->ops && vn->ops->read) vn->ops->read(vn, 0, n->data, sz);
        } else {
            n->size = 0; n->cap = 0;
        }
    }
    return n;
}

int fs_mkdir(const char *path) { return vfs_mkdir(path); }
int fs_touch(const char *path) { return vfs_create_file(path); }

int fs_write(const char *path, const char *data, size_t len, int append)
{
    unsigned int flags = VFS_O_WRITE | VFS_O_CREAT;
    flags |= append ? VFS_O_APPEND : VFS_O_TRUNC;
    file_t f;
    int r = vfs_open(path, flags, &f);
    if(r != 0) return -1;
    int wr = vfs_write(&f, data, len);
    vfs_close(&f);
    return wr < 0 ? -1 : 0;
}

int fs_rm(const char *path) { return vfs_unlink(path); }
const char *fs_cwd_path(void) { return vfs_cwd(); }
const char *fs_cwd(void) { return vfs_cwd(); }
int fs_cd(const char *path) { return vfs_chdir(path); }

/* --- Snapshot: keep old virtio-blk raw snapshot as fallback for now --- */
#define FS_IMG_SECTOR 1UL
#define FS_IMG_SECTORS 32UL
#define FS_IMG_SIZE (FS_IMG_SECTORS * 512UL)
#define FS_MAGIC "VANCOSFS"
#define FS_VERSION 2u
#define FS_HDR_SIZE 24u

static unsigned char fs_img[FS_IMG_SIZE] __attribute__((aligned(16)));

static unsigned int fs_checksum(const unsigned char *p, size_t n)
{
    unsigned int h = 2166136261u;
    for(size_t i=0;i<n;i++){ h ^= p[i]; h *= 16777619u; }
    return h;
}

int fs_save_walk(const char *dir, unsigned char *img, unsigned int *offp, unsigned int cap, int *ovf);

static unsigned int count_nodes_vfs(const char *dirpath)
{
    unsigned int count = 0;
    char name[VFS_NAME_MAX]; vfs_type_t type; size_t sz;
    for(unsigned int idx=0; ; idx++) {
        if(vfs_readdir(dirpath, idx, name, &type, &sz) != 0) break;
        if(kstrcmp(name, ".")==0 || kstrcmp(name, "..")==0) continue;
        count++;
        if(type == VFS_DIR) {
            char child[VFS_PATH_MAX];
            int pos=0; const char *dp=dirpath;
            for(; dp[pos] && pos<VFS_PATH_MAX-1; pos++) child[pos]=dp[pos];
            if(pos>1 && child[pos-1]=='/') pos--;
            if(!(pos==1&&child[0]=='/')) { if(pos<VFS_PATH_MAX-1) child[pos++]='/'; }
            for(int j=0; name[j] && pos<VFS_PATH_MAX-1; j++) child[pos++]=name[j];
            child[pos]=0;
            count += count_nodes_vfs(child);
        }
    }
    return count;
}

int fs_save(void)
{
    if(!virtio_blk_ready()) return -1;
    kmemset(fs_img, 0, sizeof(fs_img));
    int ovf = 0; unsigned int offw = FS_HDR_SIZE;
    unsigned int count = count_nodes_vfs("/");
    int wr = fs_save_walk("/", fs_img, &offw, FS_IMG_SIZE, &ovf);
    if(wr != 0 || ovf) return -2;

    unsigned int payload_size = offw - FS_HDR_SIZE;
    unsigned int csum = fs_checksum(fs_img + FS_HDR_SIZE, payload_size);
    unsigned int version = FS_VERSION;
    kmemcpy(fs_img, FS_MAGIC, 8);
    kmemcpy(fs_img + 8, &count, 4);
    kmemcpy(fs_img + 12, &version, 4);
    kmemcpy(fs_img + 16, &csum, 4);
    kmemcpy(fs_img + 20, &payload_size, 4);

    for(unsigned long s=0; s<FS_IMG_SECTORS; s++) {
        if(virtio_blk_write(FS_IMG_SECTOR + s, fs_img + s*512UL, 1) != 0) return -3;
    }
    return (int)count;
}

/* Helper for fs_save: separate non-nested function */
int fs_save_walk(const char *dir, unsigned char *img, unsigned int *offp, unsigned int cap, int *ovf)
{
    char name[VFS_NAME_MAX]; vfs_type_t type; size_t sz;
    for(unsigned int idx=0; ; idx++) {
        if(vfs_readdir(dir, idx, name, &type, &sz) != 0) break;
        if(kstrcmp(name, ".")==0 || kstrcmp(name, "..")==0) continue;
        char child[VFS_PATH_MAX];
        int pos=0; const char *dp=dir;
        for(; dp[pos] && pos<VFS_PATH_MAX-1; pos++) child[pos]=dp[pos];
        if(pos>1 && child[pos-1]=='/') pos--;
        if(!(pos==1&&child[0]=='/')) { if(pos<VFS_PATH_MAX-1) child[pos++]='/'; }
        for(int j=0; name[j] && pos<VFS_PATH_MAX-1; j++) child[pos++]=name[j];
        child[pos]=0;

        unsigned int need = 72 + (type==VFS_FILE ? (unsigned int)sz : 0);
        if(*offp + need > cap) { *ovf = 1; return -2; }
        char rec[72]; kmemset(rec, 0, sizeof(rec));
        for(int j=0; child[j] && j<63; j++) rec[j]=child[j];
        rec[64] = (char)type;
        unsigned int size32 = (type==VFS_FILE) ? (unsigned int)sz : 0;
        kmemcpy(rec+68, &size32, 4);
        kmemcpy(img + *offp, rec, 72); *offp += 72;
        if(type == VFS_FILE && size32 > 0) {
            file_t f;
            if(vfs_open(child, VFS_O_READ, &f)==0) {
                int rr = vfs_read(&f, img + *offp, size32);
                if(rr > 0) *offp += (unsigned int)rr;
                if((unsigned int)rr != size32) { /* pad */ kmemset(img + *offp, 0, size32 - (rr>0?rr:0)); *offp += size32 - (rr>0?(unsigned int)rr:0); }
                vfs_close(&f);
            } else {
                kmemset(img + *offp, 0, size32); *offp += size32;
            }
        }
        if(type == VFS_DIR) {
            int r = fs_save_walk(child, img, offp, cap, ovf);
            if(r != 0) return r;
        }
    }
    return 0;
}

int fs_load(void)
{
    if(!virtio_blk_ready()) return -1;
    kmemset(fs_img, 0, sizeof(fs_img));
    for(unsigned long s=0; s<FS_IMG_SECTORS; s++) {
        if(virtio_blk_read(FS_IMG_SECTOR + s, fs_img + s*512UL, 1) != 0) return -2;
    }
    if(kstrncmp((const char*)fs_img, FS_MAGIC, 8) != 0) return -3;
    unsigned int count = *(unsigned int*)(fs_img + 8);
    unsigned int version = *(unsigned int*)(fs_img + 12);
    unsigned int csum = *(unsigned int*)(fs_img + 16);
    unsigned int payload_size = *(unsigned int*)(fs_img + 20);
    if(version != FS_VERSION || count > 256) return -4;
    if(payload_size > FS_IMG_SIZE - FS_HDR_SIZE) return -4;
    if(fs_checksum(fs_img + FS_HDR_SIZE, payload_size) != csum) return -9;

    /* Rebuild: clear ramfs by remount? Simpler: delete everything except / and recreate.
     * We don't have full recursive rm; instead reinit vfs+ramfs+seed then apply snapshot. */
    fs_init();
    /* Now root is fresh ramfs with seed; overlay snapshot. */
    size_t off = FS_HDR_SIZE;
    size_t end = FS_HDR_SIZE + payload_size;
    for(unsigned int i=0; i<count; i++) {
        if(off + 72 > end) return -5;
        const char *path = (const char*)(fs_img + off);
        unsigned char type = fs_img[off + 64];
        unsigned int size = *(unsigned int*)(fs_img + off + 68);
        off += 72;
        if(off + size > end) return -6;
        if(type == FS_DIR) {
            vfs_mkdir(path);
        } else {
            fs_write(path, (const char*)(fs_img + off), size, 0);
        }
        off += size;
    }
    vfs_chdir("/");
    return (int)count;
}

/* --- Commands (keep same behavior) --- */
void cmd_ls(const char *path)
{
    const char *p = (path && *path) ? path : vfs_cwd();
    char name[VFS_NAME_MAX]; vfs_type_t type; size_t sz;
    /* check if file */
    vfs_type_t st; size_t ssz;
    if(vfs_stat(p, &st, &ssz)==0 && st==VFS_FILE) { kprintf("%s\n", p); return; }
    for(unsigned int idx=0; ; idx++) {
        int r = vfs_readdir(p, idx, name, &type, &sz);
        if(r != 0) break;
        kprintf("%s%s  %lu\n", name, type==VFS_DIR?"/":"", (unsigned long)sz);
    }
}

void cmd_cat(const char *path)
{
    if(!path || !*path){ kprintf("cat: path required\n"); return; }
    file_t f;
    if(vfs_open(path, VFS_O_READ, &f) != 0) { kprintf("cat: not found: %s\n", path); return; }
    char buf[128]; int r;
    int any = 0; char last=0;
    while((r = vfs_read(&f, buf, sizeof(buf))) > 0) {
        for(int i=0;i<r;i++){ uart_putc(buf[i]); last=buf[i]; any=1; }
    }
    if(!any || last!='\n') uart_putc('\n');
    vfs_close(&f);
}

static const char *skip_ws(const char *s){ while(*s==' ') s++; return s; }

void cmd_write_cmd(const char *args)
{
    args = skip_ws(args);
    char path[64]; size_t i=0;
    while(args[i] && args[i]!=' ' && i<63){ path[i]=args[i]; i++; } path[i]=0;
    if(i==0){ kprintf("write: usage: write <path> <text>\n"); return; }
    const char *text = skip_ws(args+i);
    if(fs_write(path, text, kstrlen(text), 0)==0) kprintf("ok\n");
    else kprintf("write: failed\n");
}

void cmd_append_cmd(const char *args)
{
    args = skip_ws(args);
    char path[64]; size_t i=0;
    while(args[i] && args[i]!=' ' && i<63){ path[i]=args[i]; i++; } path[i]=0;
    if(i==0){ kprintf("append: usage: append <path> <text>\n"); return; }
    const char *text = skip_ws(args+i);
    char buf[256];
    size_t n = kstrlen(text);
    if(n > sizeof(buf)-2) n = sizeof(buf)-2;
    kmemcpy(buf, text, n); buf[n]='\n'; buf[n+1]=0;
    if(fs_write(path, buf, n+1, 1)==0) kprintf("ok\n");
    else kprintf("append: failed\n");
}

void cmd_mkdir(const char *path) { if(!path||!*path){ kprintf("mkdir: path required\n"); return; } int r=vfs_mkdir(path); kprintf(r==0?"ok\n":"mkdir: err %d\n",r); }
void cmd_touch(const char *path) { if(!path||!*path){ kprintf("touch: path required\n"); return; } int r=fs_touch(path); kprintf(r==0?"ok\n":"touch: err %d\n",r); }
void cmd_rm(const char *path) { if(!path||!*path){ kprintf("rm: path required\n"); return; } int r=vfs_unlink(path); kprintf(r==0?"ok\n":"rm: err %d\n",r); }
void cmd_cd(const char *path) { if(!path||!*path) path="/"; if(vfs_chdir(path)!=0) kprintf("cd: not found: %s\n", path); }
void cmd_pwd(void) { kprintf("%s\n", vfs_cwd()); }
void cmd_stat(const char *path)
{
    if(!path||!*path){ kprintf("stat: path required\n"); return; }
    vfs_type_t t; size_t sz;
    if(vfs_stat(path, &t, &sz)!=0){ kprintf("stat: not found: %s\n", path); return; }
    kprintf("name: %s\n", path);
    kprintf("type: %s\n", t==VFS_DIR?"dir":"file");
    kprintf("size: %lu\n", (unsigned long)sz);
}

void cmd_fssave(void)
{
    int n = fs_save();
    if(n < 0) { kprintf("fssave: failed %d (need virtio-blk)\n", n); return; }
    kprintf("fssave: %d nodes -> blk sector %lu\n", n, FS_IMG_SECTOR);
}

void cmd_fsload(void)
{
    int n = fs_load();
    if(n < 0) { kprintf("fsload: failed %d (need virtio-blk image)\n", n); return; }
    kprintf("fsload: restored %d nodes from blk sector %lu\n", n, FS_IMG_SECTOR);
}
