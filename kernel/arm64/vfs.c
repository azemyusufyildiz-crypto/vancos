#include "vfs.h"
#include "kheap.h"
#include "lib.h"
#include "spinlock.h"

static vfs_mount_t mounts[VFS_MOUNT_MAX];
static char cwd_path[VFS_PATH_MAX] = "/";
static spinlock_t vfs_lock = SPINLOCK_INIT;

vnode_t *vnode_get(vnode_t *vn)
{
    if(!vn) return 0;
    unsigned long f; spin_lock_irqsave(&vfs_lock, &f);
    vn->refcount++;
    spin_unlock_irqrestore(&vfs_lock, f);
    return vn;
}

void vnode_put(vnode_t *vn)
{
    if(!vn) return;
    unsigned long f; spin_lock_irqsave(&vfs_lock, &f);
    if(vn->refcount > 0) vn->refcount--;
    unsigned int rc = vn->refcount;
    spin_unlock_irqrestore(&vfs_lock, f);
    /* We don't auto-free vnodes yet; backends own them. refcount prevents
     * premature reuse in future; for now it's bookkeeping. */
    (void)rc;
}

const char *vfs_cwd(void) { return cwd_path; }

static size_t s_len(const char *s){ return kstrlen(s); }
static void s_copy(char *d, const char *s, size_t max)
{
    size_t i=0; if(max==0) return;
    for(; s[i] && i+1<max; i++) d[i]=s[i];
    d[i]=0;
}

static int path_normalize(const char *in, char *out, size_t outsz)
{
    char tmp[VFS_PATH_MAX];
    char parts[16][VFS_NAME_MAX];
    int n = 0;
    const char *p = in;
    if(!p || !*p) { s_copy(out, cwd_path, outsz); return 0; }
    if(*p != '/') {
        /* relative to cwd */
        s_copy(tmp, cwd_path, sizeof(tmp));
        size_t l = s_len(tmp);
        if(l + 1 < sizeof(tmp)) { tmp[l] = '/'; tmp[l+1] = 0; }
        /* append in */
        size_t j = s_len(tmp);
        for(size_t i=0; in[i] && j+1<sizeof(tmp); i++) tmp[j++]=in[i];
        tmp[j]=0;
        p = tmp;
    } else {
        s_copy(tmp, in, sizeof(tmp));
        p = tmp;
    }
    /* split */
    while(*p) {
        while(*p=='/') p++;
        if(!*p) break;
        char comp[VFS_NAME_MAX];
        int i=0;
        while(*p && *p!='/') {
            if(i < VFS_NAME_MAX-1) comp[i++] = *p;
            p++;
        }
        comp[i]=0;
        if(kstrcmp(comp, ".")==0) continue;
        if(kstrcmp(comp, "..")==0) { if(n>0) n--; continue; }
        if(n >= 16) return -1;
        s_copy(parts[n], comp, VFS_NAME_MAX);
        n++;
    }
    size_t pos=0;
    if(outsz==0) return -1;
    out[pos++]='/';
    for(int i=0;i<n;i++) {
        size_t cl = s_len(parts[i]);
        if(pos + cl + 1 >= outsz) return -1;
        for(size_t j=0;j<cl;j++) out[pos++]=parts[i][j];
        if(i != n-1) out[pos++]='/';
    }
    if(pos > 1 && out[pos-1]=='/') pos--;
    out[pos]=0;
    return 0;
}

/* Find longest matching mountpoint. Returns mount and relative path inside it. */
static vfs_mount_t *find_mount(const char *abs, const char **rel_out)
{
    vfs_mount_t *best = 0;
    size_t best_len = 0;
    for(int i=0;i<VFS_MOUNT_MAX;i++) {
        if(!mounts[i].used) continue;
        size_t ml = s_len(mounts[i].path);
        if(ml == 1 && mounts[i].path[0]=='/') {
            if(!best || best_len < 1) { best=&mounts[i]; best_len=1; }
            continue;
        }
        if(kstrncmp(abs, mounts[i].path, ml)==0) {
            if(abs[ml]==0 || abs[ml]=='/') {
                if(ml > best_len) { best=&mounts[i]; best_len=ml; }
            }
        }
    }
    if(!best) return 0;
    const char *rel = abs + best_len;
    if(*rel=='/') rel++;
    if(*rel==0) rel = "";
    *rel_out = rel;
    return best;
}

static int split_first(const char *rel, char *name, size_t name_sz, const char **rest)
{
    while(*rel=='/') rel++;
    if(!*rel) { if(name_sz) name[0]=0; *rest=rel; return 0; }
    size_t i=0;
    while(*rel && *rel!='/') {
        if(i+1 < name_sz) name[i++] = *rel;
        rel++;
    }
    if(name_sz) name[i]=0;
    while(*rel=='/') rel++;
    *rest = rel;
    return 1;
}

int vfs_lookup(const char *path, vnode_t **out)
{
    if(out) *out = 0;
    char abs[VFS_PATH_MAX];
    if(path_normalize(path, abs, sizeof(abs)) != 0) return -1;
    const char *rel = 0;
    vfs_mount_t *m = find_mount(abs, &rel);
    if(!m || !m->root) return -2;
    vnode_t *cur = vnode_get(m->root);
    if(!*rel) { if(out) *out = cur; else vnode_put(cur); return 0; }
    const char *p = rel;
    char name[VFS_NAME_MAX];
    while(split_first(p, name, sizeof(name), &p)) {
        if(cur->type != VFS_DIR || !cur->ops || !cur->ops->lookup) { vnode_put(cur); return -3; }
        vnode_t *next = 0;
        int r = cur->ops->lookup(cur, name, &next);
        vnode_put(cur);
        if(r != 0 || !next) return -4;
        cur = next;
        if(!*p) break;
    }
    if(out) *out = cur; else vnode_put(cur);
    return 0;
}

static int lookup_parent(const char *path, vnode_t **dir_out, char *name_out, size_t name_sz)
{
    char abs[VFS_PATH_MAX];
    if(path_normalize(path, abs, sizeof(abs)) != 0) return -1;
    /* find last component */
    size_t l = s_len(abs);
    if(l == 1 && abs[0]=='/') return -2;
    while(l>1 && abs[l-1]=='/') abs[--l]=0;
    size_t slash = l;
    while(slash>0 && abs[slash-1]!='/') slash--;
    char parent[VFS_PATH_MAX];
    if(slash <= 1) { parent[0]='/'; parent[1]=0; }
    else { size_t i=0; for(; i<slash-1 && i+1<sizeof(parent); i++) parent[i]=abs[i]; parent[i]=0; }
    s_copy(name_out, abs+slash, name_sz);
    if(name_out[0]==0) return -2;
    return vfs_lookup(parent, dir_out);
}

int vfs_open(const char *path, unsigned int flags, file_t *out)
{
    if(!out) return -1;
    kmemset(out, 0, sizeof(*out));
    vnode_t *vn = 0;
    int r = vfs_lookup(path, &vn);
    if(r != 0) {
        if(!(flags & VFS_O_CREAT)) return -2;
        vnode_t *dir = 0;
        char name[VFS_NAME_MAX];
        if(lookup_parent(path, &dir, name, sizeof(name)) != 0) return -3;
        if(!dir->ops || !dir->ops->create) { vnode_put(dir); return -4; }
        r = dir->ops->create(dir, name, VFS_FILE, &vn);
        vnode_put(dir);
        if(r != 0 || !vn) return -5;
    } else {
        if((flags & VFS_O_TRUNC) && vn->ops && vn->ops->truncate) vn->ops->truncate(vn);
    }
    if(vn->type == VFS_DIR) { vnode_put(vn); return -6; }
    out->vn = vn;
    out->off = 0;
    out->flags = flags;
    out->used = 1;
    if(flags & VFS_O_APPEND) {
        size_t sz=0;
        if(vn->ops && vn->ops->stat_size) vn->ops->stat_size(vn, &sz);
        out->off = sz;
    }
    return 0;
}

int vfs_close(file_t *f)
{
    if(!f || !f->used) return -1;
    if(f->vn) vnode_put(f->vn);
    kmemset(f, 0, sizeof(*f));
    return 0;
}

int vfs_read(file_t *f, void *buf, size_t len)
{
    if(!f || !f->used || !f->vn) return -1;
    if(!(f->flags & VFS_O_READ)) return -2;
    if(!f->vn->ops || !f->vn->ops->read) return -3;
    int r = f->vn->ops->read(f->vn, f->off, buf, len);
    if(r > 0) f->off += (size_t)r;
    return r;
}

int vfs_write(file_t *f, const void *buf, size_t len)
{
    if(!f || !f->used || !f->vn) return -1;
    if(!(f->flags & VFS_O_WRITE)) return -2;
    if(!f->vn->ops || !f->vn->ops->write) return -3;
    if(f->flags & VFS_O_APPEND) {
        size_t sz=0; if(f->vn->ops->stat_size) f->vn->ops->stat_size(f->vn, &sz);
        f->off = sz;
    }
    int r = f->vn->ops->write(f->vn, f->off, buf, len);
    if(r > 0) f->off += (size_t)r;
    return r;
}

int vfs_mkdir(const char *path)
{
    vnode_t *dir=0; char name[VFS_NAME_MAX];
    int r = lookup_parent(path, &dir, name, sizeof(name));
    if(r != 0) return r;
    if(!dir->ops || !dir->ops->create) { vnode_put(dir); return -3; }
    vnode_t *out = 0;
    r = dir->ops->create(dir, name, VFS_DIR, &out);
    if(out) vnode_put(out);
    vnode_put(dir);
    return r;
}

int vfs_create_file(const char *path)
{
    file_t f;
    int r = vfs_open(path, VFS_O_WRITE|VFS_O_CREAT, &f);
    if(r==0) vfs_close(&f);
    return r;
}

int vfs_unlink(const char *path)
{
    vnode_t *dir=0; char name[VFS_NAME_MAX];
    int r = lookup_parent(path, &dir, name, sizeof(name));
    if(r != 0) return r;
    if(!dir->ops || !dir->ops->unlink) { vnode_put(dir); return -3; }
    r = dir->ops->unlink(dir, name);
    vnode_put(dir);
    return r;
}

int vfs_stat(const char *path, vfs_type_t *type, size_t *size)
{
    vnode_t *vn=0;
    int r = vfs_lookup(path, &vn);
    if(r!=0) return r;
    if(type) *type = vn->type;
    if(size) {
        *size = 0;
        if(vn->ops && vn->ops->stat_size) vn->ops->stat_size(vn, size);
    }
    vnode_put(vn);
    return 0;
}

int vfs_readdir(const char *path, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out)
{
    vnode_t *vn=0;
    int r = vfs_lookup(path, &vn);
    if(r!=0) return r;
    if(vn->type != VFS_DIR || !vn->ops || !vn->ops->readdir) { vnode_put(vn); return -2; }
    r = vn->ops->readdir(vn, idx, name_out, type_out, size_out);
    vnode_put(vn);
    return r;
}

int vfs_chdir(const char *path)
{
    vnode_t *vn=0;
    int r = vfs_lookup(path, &vn);
    if(r!=0) return r;
    if(vn->type != VFS_DIR) { vnode_put(vn); return -2; }
    char abs[VFS_PATH_MAX];
    if(path_normalize(path, abs, sizeof(abs)) == 0) s_copy(cwd_path, abs, sizeof(cwd_path));
    vnode_put(vn);
    return 0;
}

int vfs_mount(const char *path, const vfs_fs_ops_t *fs_ops, const char *dev)
{
    if(!path || !fs_ops || !fs_ops->mount) return -1;
    char abs[VFS_PATH_MAX];
    if(path_normalize(path, abs, sizeof(abs)) != 0) return -2;
    for(int i=0;i<VFS_MOUNT_MAX;i++) {
        if(mounts[i].used && kstrcmp(mounts[i].path, abs)==0) return -3;
    }
    for(int i=0;i<VFS_MOUNT_MAX;i++) {
        if(mounts[i].used) continue;
        kmemset(&mounts[i], 0, sizeof(mounts[i]));
        s_copy(mounts[i].path, abs, sizeof(mounts[i].path));
        mounts[i].fs_ops = fs_ops;
        mounts[i].used = 1;
        int r = fs_ops->mount(&mounts[i], dev);
        if(r != 0) { kmemset(&mounts[i], 0, sizeof(mounts[i])); return -4; }
        return 0;
    }
    return -5;
}

void cmd_mounts(void)
{
    kprintf("Mounts:\n");
    for(int i=0;i<VFS_MOUNT_MAX;i++) {
        if(!mounts[i].used) continue;
        kprintf("  %s type=%s\n", mounts[i].path, mounts[i].fs_ops?mounts[i].fs_ops->name:"(none)");
    }
}

void vfs_init(void)
{
    for(int i=0;i<VFS_MOUNT_MAX;i++) kmemset(&mounts[i], 0, sizeof(mounts[i]));
    s_copy(cwd_path, "/", sizeof(cwd_path));
}
