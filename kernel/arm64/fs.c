#include "fs.h"
#include "kheap.h"
#include "uart.h"

static fs_node_t *root;
static fs_node_t *cwd;

static fs_node_t *node_new(const char *name, fs_type_t type)
{
    fs_node_t *n = (fs_node_t*)kzalloc(sizeof(fs_node_t));
    if(!n) return 0;
    size_t i=0;
    for(; name[i] && i<sizeof(n->name)-1; i++) n->name[i]=name[i];
    n->name[i]=0;
    n->type = type;
    return n;
}

static fs_node_t *child_find(fs_node_t *dir, const char *name)
{
    if(!dir || dir->type!=FS_DIR) return 0;
    for(fs_node_t *c=dir->child; c; c=c->next) {
        if(kstrcmp(c->name, name)==0) return c;
    }
    return 0;
}

static int child_add(fs_node_t *dir, fs_node_t *n)
{
    if(!dir || dir->type!=FS_DIR || !n) return -1;
    if(child_find(dir, n->name)) return -2;
    n->parent = dir;
    n->next = dir->child;
    dir->child = n;
    return 0;
}

static int split_path(const char *path, char parts[][32], int maxp)
{
    int n=0;
    while(*path=='/') path++;
    while(*path && n<maxp) {
        int i=0;
        while(*path && *path!='/' && i<31) parts[n][i++]=*path++;
        parts[n][i]=0;
        if(i>0) n++;
        while(*path=='/') path++;
    }
    return n;
}

static fs_node_t *resolve_parent(const char *path, char out_name[32])
{
    char parts[16][32];
    int n = split_path(path, parts, 16);
    if(n<=0) return 0;
    fs_node_t *cur = (path[0]=='/') ? root : cwd;
    for(int i=0;i<n-1;i++) {
        if(kstrcmp(parts[i], ".")==0) continue;
        if(kstrcmp(parts[i], "..")==0) { if(cur->parent) cur=cur->parent; continue; }
        fs_node_t *c = child_find(cur, parts[i]);
        if(!c || c->type!=FS_DIR) return 0;
        cur = c;
    }
    size_t i=0; while(parts[n-1][i] && i<31){ out_name[i]=parts[n-1][i]; i++; } out_name[i]=0;
    return cur;
}

fs_node_t *fs_resolve(const char *path)
{
    if(!path || !*path) return cwd;
    if(kstrcmp(path, "/")==0) return root;
    char parts[16][32];
    int n = split_path(path, parts, 16);
    fs_node_t *cur = (path[0]=='/') ? root : cwd;
    for(int i=0;i<n;i++) {
        if(kstrcmp(parts[i], ".")==0) continue;
        if(kstrcmp(parts[i], "..")==0) { if(cur->parent) cur=cur->parent; continue; }
        fs_node_t *c = child_find(cur, parts[i]);
        if(!c) return 0;
        cur = c;
    }
    return cur;
}

int fs_mkdir(const char *path)
{
    char name[32];
    fs_node_t *p = resolve_parent(path, name);
    if(!p) return -1;
    if(child_find(p,name)) return -2;
    fs_node_t *n = node_new(name, FS_DIR);
    if(!n) return -3;
    return child_add(p,n);
}

int fs_touch(const char *path)
{
    char name[32];
    fs_node_t *p = resolve_parent(path, name);
    if(!p) return -1;
    fs_node_t *e = child_find(p,name);
    if(e) return e->type==FS_FILE ? 0 : -2;
    fs_node_t *n = node_new(name, FS_FILE);
    if(!n) return -3;
    return child_add(p,n);
}

int fs_write(const char *path, const char *data, size_t len, int append)
{
    if(fs_touch(path) != 0) {
        /* touch may return 0 if exists as file */
        fs_node_t *n = fs_resolve(path);
        if(!n || n->type!=FS_FILE) return -1;
    }
    fs_node_t *n = fs_resolve(path);
    if(!n || n->type!=FS_FILE) return -1;
    size_t old = append ? n->size : 0;
    size_t need = old + len + 1;
    if(need > n->cap) {
        size_t ncap = n->cap ? n->cap * 2 : 64;
        while(ncap < need) ncap *= 2;
        char *buf = (char*)kmalloc(ncap);
        if(!buf) return -3;
        if(append && n->data && n->size) kmemcpy(buf, n->data, n->size);
        n->data = buf;
        n->cap = ncap;
    } else if(!append) {
        n->size = 0;
    }
    if(append) {
        kmemcpy(n->data + n->size, data, len);
        n->size += len;
    } else {
        kmemcpy(n->data, data, len);
        n->size = len;
    }
    n->data[n->size] = 0;
    return 0;
}

int fs_rm(const char *path)
{
    char name[32];
    fs_node_t *p = resolve_parent(path, name);
    if(!p) return -1;
    fs_node_t *prev=0, *c=p->child;
    while(c) {
        if(kstrcmp(c->name,name)==0) break;
        prev=c; c=c->next;
    }
    if(!c) return -2;
    if(c->type==FS_DIR && c->child) return -3; /* non-empty */
    if(prev) prev->next = c->next; else p->child = c->next;
    if(cwd==c) cwd=root;
    return 0;
}

static void path_build(fs_node_t *n, char *out, size_t max)
{
    if(n==root){ out[0]='/'; out[1]=0; return; }
    const char *parts[16]; int depth=0;
    while(n && n!=root && depth<16){ parts[depth++]=n->name; n=n->parent; }
    size_t pos=0;
    for(int i=depth-1;i>=0 && pos+1<max;i--) {
        out[pos++]='/';
        const char *p=parts[i];
        while(*p && pos+1<max) out[pos++]=*p++;
    }
    if(pos==0) out[pos++]='/';
    out[pos]=0;
}

const char *fs_cwd_path(void)
{
    static char buf[128];
    path_build(cwd, buf, sizeof(buf));
    return buf;
}

int fs_cd(const char *path)
{
    fs_node_t *n = fs_resolve(path);
    if(!n || n->type!=FS_DIR) return -1;
    cwd = n;
    return 0;
}

void fs_init(void)
{
    root = node_new("/", FS_DIR);
    root->parent = root;
    cwd = root;
    fs_mkdir("/dev");
    fs_mkdir("/etc");
    fs_mkdir("/tmp");
    fs_mkdir("/home");
    fs_write("/etc/motd", "Welcome to VancOs ARM64\n", 24, 0);
    fs_write("/etc/version", "0.4-arm64-dev\n", 14, 0);
}

void cmd_ls(const char *path)
{
    fs_node_t *d = (path && *path) ? fs_resolve(path) : cwd;
    if(!d) { kprintf("ls: not found: %s\n", path); return; }
    if(d->type==FS_FILE) { kprintf("%s\n", d->name); return; }
    for(fs_node_t *c=d->child; c; c=c->next) {
        kprintf("%s%s  %lu\n", c->name, c->type==FS_DIR?"/":"", (unsigned long)c->size);
    }
}

void cmd_cat(const char *path)
{
    if(!path || !*path){ kprintf("cat: path required\n"); return; }
    fs_node_t *n = fs_resolve(path);
    if(!n){ kprintf("cat: not found: %s\n", path); return; }
    if(n->type==FS_DIR){ kprintf("cat: is directory: %s\n", path); return; }
    if(n->data && n->size) {
        for(size_t i=0;i<n->size;i++) uart_putc(n->data[i]);
        if(n->size==0 || n->data[n->size-1] != '\n') uart_putc('\n');
    }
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

void cmd_mkdir(const char *path)
{
    if(!path||!*path){ kprintf("mkdir: path required\n"); return; }
    int r=fs_mkdir(path);
    if(r==0) kprintf("ok\n"); else kprintf("mkdir: err %d\n", r);
}

void cmd_touch(const char *path)
{
    if(!path||!*path){ kprintf("touch: path required\n"); return; }
    int r=fs_touch(path);
    if(r==0) kprintf("ok\n"); else kprintf("touch: err %d\n", r);
}

void cmd_rm(const char *path)
{
    if(!path||!*path){ kprintf("rm: path required\n"); return; }
    int r=fs_rm(path);
    if(r==0) kprintf("ok\n"); else kprintf("rm: err %d (non-empty dir?)\n", r);
}

void cmd_cd(const char *path)
{
    if(!path||!*path) path="/";
    if(fs_cd(path)!=0) kprintf("cd: not found: %s\n", path);
}

void cmd_pwd(void) { kprintf("%s\n", fs_cwd_path()); }

void cmd_stat(const char *path)
{
    if(!path||!*path){ kprintf("stat: path required\n"); return; }
    fs_node_t *n = fs_resolve(path);
    if(!n){ kprintf("stat: not found: %s\n", path); return; }
    kprintf("name: %s\n", n->name);
    kprintf("type: %s\n", n->type==FS_DIR?"dir":"file");
    kprintf("size: %lu\n", (unsigned long)n->size);
    kprintf("cap:  %lu\n", (unsigned long)n->cap);
}
