#include "ramfs.h"
#include "kheap.h"
#include "lib.h"

typedef struct ramfs_node {
    char name[VFS_NAME_MAX];
    vfs_type_t type;
    struct ramfs_node *parent;
    struct ramfs_node *child;
    struct ramfs_node *next;
    char *data;
    size_t size;
    size_t cap;
    vnode_t vnode;
} ramfs_node_t;

static vnode_t *ramfs_make_vnode(ramfs_node_t *rn, vfs_mount_t *mnt);

static const vnode_ops_t ramfs_vnode_ops;

static ramfs_node_t *rn_new(const char *name, vfs_type_t type)
{
    ramfs_node_t *rn = (ramfs_node_t*)kzalloc(sizeof(ramfs_node_t));
    if(!rn) return 0;
    size_t i=0; for(; name && name[i] && i<VFS_NAME_MAX-1; i++) rn->name[i]=name[i];
    rn->name[i]=0;
    rn->type = type;
    return rn;
}

static ramfs_node_t *rn_find(ramfs_node_t *dir, const char *name)
{
    if(!dir || dir->type != VFS_DIR) return 0;
    for(ramfs_node_t *c=dir->child; c; c=c->next)
        if(kstrcmp(c->name, name)==0) return c;
    return 0;
}

static int ramfs_lookup(vnode_t *dir, const char *name, vnode_t **out)
{
    ramfs_node_t *d = (ramfs_node_t*)dir->fs_data;
    ramfs_node_t *c = rn_find(d, name);
    if(!c) return -1;
    *out = vnode_get(&c->vnode);
    return 0;
}

static int ramfs_readdir(vnode_t *dir, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out)
{
    ramfs_node_t *d = (ramfs_node_t*)dir->fs_data;
    unsigned int i=0;
    for(ramfs_node_t *c=d->child; c; c=c->next, i++) {
        if(i == idx) {
            size_t j=0; for(; c->name[j] && j<VFS_NAME_MAX-1; j++) name_out[j]=c->name[j]; name_out[j]=0;
            if(type_out) *type_out = c->type;
            if(size_out) *size_out = c->size;
            return 0;
        }
    }
    return -1;
}

static int ramfs_read(vnode_t *vn, size_t off, void *buf, size_t len)
{
    ramfs_node_t *rn = (ramfs_node_t*)vn->fs_data;
    if(rn->type != VFS_FILE) return -1;
    if(off >= rn->size) return 0;
    size_t avail = rn->size - off;
    if(len > avail) len = avail;
    kmemcpy(buf, rn->data + off, len);
    return (int)len;
}

static int ramfs_truncate(vnode_t *vn)
{
    ramfs_node_t *rn = (ramfs_node_t*)vn->fs_data;
    if(rn->type != VFS_FILE) return -1;
    rn->size = 0;
    if(rn->data) rn->data[0] = 0;
    return 0;
}

static int ramfs_write(vnode_t *vn, size_t off, const void *buf, size_t len)
{
    ramfs_node_t *rn = (ramfs_node_t*)vn->fs_data;
    if(rn->type != VFS_FILE) return -1;
    size_t end;
    if(__builtin_add_overflow(off, len, &end)) return -2;
    size_t need;
    if(__builtin_add_overflow(end, 1, &need)) return -2;
    if(need > rn->cap) {
        size_t ncap = rn->cap ? rn->cap * 2 : 64;
        while(ncap < need) { size_t nx; if(__builtin_add_overflow(ncap,ncap,&nx)){ ncap=need; break; } ncap=nx; }
        char *nb = (char*)kmalloc(ncap);
        if(!nb) return -3;
        if(rn->data && rn->size) kmemcpy(nb, rn->data, rn->size);
        if(ncap > rn->size) kmemset(nb + rn->size, 0, ncap - rn->size);
        char *old = rn->data;
        rn->data = nb; rn->cap = ncap;
        if(old) kfree(old);
    }
    kmemcpy(rn->data + off, buf, len);
    if(end > rn->size) rn->size = end;
    rn->data[rn->size] = 0;
    return (int)len;
}

static int ramfs_stat_size(vnode_t *vn, size_t *size_out)
{
    ramfs_node_t *rn = (ramfs_node_t*)vn->fs_data;
    if(size_out) *size_out = rn->size;
    return 0;
}

static vnode_t *ramfs_make_vnode(ramfs_node_t *rn, vfs_mount_t *mnt)
{
    rn->vnode.type = rn->type;
    rn->vnode.ops = &ramfs_vnode_ops;
    rn->vnode.mnt = mnt;
    rn->vnode.fs_data = rn;
    rn->vnode.refcount = 1;
    size_t i=0; for(; rn->name[i] && i<VFS_NAME_MAX-1; i++) rn->vnode.name[i]=rn->name[i]; rn->vnode.name[i]=0;
    return &rn->vnode;
}

static int ramfs_create(vnode_t *dir, const char *name, vfs_type_t type, vnode_t **out)
{
    ramfs_node_t *d = (ramfs_node_t*)dir->fs_data;
    if(rn_find(d, name)) return -1;
    ramfs_node_t *rn = rn_new(name, type);
    if(!rn) return -2;
    rn->parent = d;
    rn->next = d->child;
    d->child = rn;
    ramfs_make_vnode(rn, dir->mnt);
    if(out) *out = vnode_get(&rn->vnode);
    return 0;
}

static int ramfs_unlink(vnode_t *dir, const char *name)
{
    ramfs_node_t *d = (ramfs_node_t*)dir->fs_data;
    ramfs_node_t *prev=0, *c=d->child;
    while(c) { if(kstrcmp(c->name,name)==0) break; prev=c; c=c->next; }
    if(!c) return -1;
    if(c->type == VFS_DIR && c->child) return -2;
    if(prev) prev->next = c->next; else d->child = c->next;
    if(c->data) kfree(c->data);
    /* vnode may still have refs; in this simple implementation we leak if referenced.
     * Refcount is usually 1 for idle nodes. */
    if(c->vnode.refcount <= 1) kfree(c);
    else c->vnode.refcount--; /* will be freed when last put happens - not implemented fully; acceptable for now */
    return 0;
}

static const vnode_ops_t ramfs_vnode_ops = {
    .lookup = ramfs_lookup,
    .readdir = ramfs_readdir,
    .read = ramfs_read,
    .write = ramfs_write,
    .truncate = ramfs_truncate,
    .create = ramfs_create,
    .unlink = ramfs_unlink,
    .stat_size = ramfs_stat_size,
};

static int ramfs_mount(vfs_mount_t *mnt, const char *dev)
{
    (void)dev;
    ramfs_node_t *root = rn_new("/", VFS_DIR);
    if(!root) return -1;
    root->parent = root;
    mnt->root = ramfs_make_vnode(root, mnt);
    mnt->fs_data = root;
    return 0;
}

static int ramfs_sync(vfs_mount_t *mnt) { (void)mnt; return 0; }

const vfs_fs_ops_t ramfs_fs_ops = {
    .name = "ramfs",
    .mount = ramfs_mount,
    .sync = ramfs_sync,
};

static void seed_write(vnode_t *root, const char *path, const void *data, size_t len)
{
    file_t f;
    if(vfs_open(path, VFS_O_WRITE|VFS_O_CREAT|VFS_O_TRUNC, &f)==0) {
        vfs_write(&f, data, len);
        vfs_close(&f);
    }
    (void)root;
}

static void seed_mkdir(const char *path) { vfs_mkdir(path); }

void ramfs_seed(vnode_t *root)
{
    (void)root;
    seed_mkdir("/dev");
    seed_mkdir("/proc");
    seed_mkdir("/tmp");
    seed_mkdir("/etc");
    seed_mkdir("/home");
    seed_mkdir("/bin");
    seed_mkdir("/mnt");
    seed_write(0, "/etc/motd", "Welcome to VancOs ARM64\n", 24);
    seed_write(0, "/etc/version", "0.4-arm64-dev\n", 14);
    /* Seed ELF binaries from old fs_init - keep same bytes by including a small helper */
    extern void ramfs_seed_elfs(void);
    ramfs_seed_elfs();
}
