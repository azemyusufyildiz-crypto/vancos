#include "fs.h"
#include "kheap.h"
#include "uart.h"
#include "virtio_blk.h"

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
    if(!path) return -1;
    while(*path=='/') path++;
    while(*path) {
        if(n >= maxp) return -1; /* too many components */
        int i=0;
        while(*path && *path!='/') {
            if(i >= 31) return -1; /* component too long */
            parts[n][i++] = *path++;
        }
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
    if(n < 0) return 0;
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
    size_t oldsz = append ? (size_t)n->size : 0;
    size_t need;
    if(__builtin_add_overflow(oldsz, len, &need) || __builtin_add_overflow(need, 1, &need)) return -4;
    if(need > (size_t)(16 * 1024 * 1024)) return -4; /* simple RAMFS cap */
    if(need > n->cap) {
        size_t ncap = n->cap ? n->cap * 2 : 64;
        while(ncap < need) {
            size_t next;
            if(__builtin_add_overflow(ncap, ncap, &next)) { ncap = need; break; }
            ncap = next;
        }
        char *buf = (char*)kmalloc(ncap);
        if(!buf) return -3;
        if(append && n->data && n->size) kmemcpy(buf, n->data, n->size);
        char *oldbuf = n->data;
        n->data = buf;
        n->cap = ncap;
        if(oldbuf) kfree(oldbuf);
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
    if(c->data) kfree(c->data);
    kfree(c);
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

static void node_free_tree(fs_node_t *n)
{
    if(!n) return;
    for(fs_node_t *c=n->child; c; ) {
        fs_node_t *nx = c->next;
        node_free_tree(c);
        c = nx;
    }
    if(n->data) kfree(n->data);
    kfree(n);
}

static void fs_clear(void)
{
    if(root) node_free_tree(root);
    root = node_new("/", FS_DIR);
    root->parent = root;
    cwd = root;
}

void fs_init(void)
{
    fs_clear();
    fs_mkdir("/dev");
    fs_mkdir("/etc");
    fs_mkdir("/tmp");
    fs_mkdir("/home");
    fs_write("/etc/motd", "Welcome to VancOs ARM64\n", 24, 0);
    fs_write("/etc/version", "0.4-arm64-dev\n", 14, 0);
    { static const unsigned char elf_demo[] = { 0x7f, 0x45, 0x4c, 0x46, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0xb7, 0x00, 0x01, 0x00, 0x00, 0x00, 0x78, 0x00, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x38, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0xa8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xd2, 0x01, 0x14, 0x80, 0xd2, 0x41, 0x00, 0xa2, 0xf2, 0xe2, 0x00, 0x80, 0xd2, 0x01, 0x00, 0x00, 0xd4, 0x20, 0x00, 0x80, 0xd2, 0x01, 0x00, 0x80, 0xd2, 0x01, 0x00, 0x00, 0xd4, 0x1f, 0x20, 0x03, 0xd5, 0x1f, 0x20, 0x03, 0xd5, 0x45, 0x4c, 0x46, 0x20, 0x4f, 0x4b, 0x0a, 0x00 };
      fs_mkdir("/bin");
      fs_write("/bin/helloelf", (const char*)elf_demo, sizeof(elf_demo), 0); }
    { static const unsigned char badread[] = { 0x7f,0x45,0x4c,0x46,0x2,0x1,0x1,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x2,0x0,0xb7,0x0,0x1,0x0,0x0,0x0,0x78,0x0,0x2,0x10,0x0,0x0,0x0,0x0,0x40,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x40,0x0,0x38,0x0,0x1,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x1,0x0,0x0,0x0,0x5,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x2,0x10,0x0,0x0,0x0,0x0,0x0,0x0,0x2,0x10,0x0,0x0,0x0,0x0,0x90,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x90,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x10,0x0,0x0,0x0,0x0,0x0,0x0,0x1,0x0,0x90,0xd2,0x1,0x0,0xa2,0xf2,0x20,0x0,0x40,0xf9,0x20,0x0,0x80,0xd2,0x1,0x0,0x0,0xd4,0x0,0x0,0x0,0x14 };
      fs_write("/bin/badread", (const char*)badread, sizeof(badread), 0); }
    { static const unsigned char forktest[] = { 127,69,76,70,2,1,1,0,0,0,0,0,0,0,0,0,2,0,183,0,1,0,0,0,120,0,0,16,0,0,0,0,64,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,64,0,56,0,1,0,0,0,0,0,0,0,1,0,0,0,5,0,0,0,120,0,0,0,0,0,0,0,120,0,0,16,0,0,0,0,120,0,0,16,0,0,0,0,147,0,0,0,0,0,0,0,147,0,0,0,0,0,0,0,0,16,0,0,0,0,0,0,160,1,128,210,1,0,0,212,64,1,0,181,0,0,128,210,33,0,128,210,2,3,0,16,227,1,128,210,1,0,0,212,32,0,128,210,65,5,128,210,1,0,0,212,0,0,0,20,255,67,0,209,255,3,0,185,224,1,128,210,1,0,128,146,226,3,0,145,1,0,0,212,243,3,64,185,255,67,0,145,0,0,128,210,33,0,128,210,66,1,0,112,3,2,128,210,1,0,0,212,32,0,128,210,225,3,19,170,1,0,0,212,0,0,0,20,102,111,114,107,119,97,105,116,45,99,104,105,108,100,10,102,111,114,107,119,97,105,116,45,112,97,114,101,110,116,10 };
      fs_write("/bin/forktest", (const char*)forktest, sizeof(forktest), 0); }
    { static const unsigned char spawntest[] = { 127,69,76,70,2,1,1,0,0,0,0,0,0,0,0,0,2,0,183,0,1,0,0,0,120,0,0,16,0,0,0,0,64,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,64,0,56,0,1,0,0,0,0,0,0,0,1,0,0,0,5,0,0,0,120,0,0,0,0,0,0,0,120,0,0,16,0,0,0,0,120,0,0,16,0,0,0,0,93,0,0,0,0,0,0,0,93,0,0,0,0,0,0,0,0,16,0,0,0,0,0,0,0,2,128,210,1,2,0,16,1,0,0,212,243,3,0,170,224,1,128,210,225,3,19,170,2,0,128,210,1,0,0,212,0,0,128,210,33,0,128,210,66,1,0,80,99,1,128,210,1,0,0,212,32,0,128,210,1,0,128,210,1,0,0,212,0,0,0,20,47,98,105,110,47,104,101,108,108,111,101,108,102,0,115,112,97,119,110,45,100,111,110,101,10 };
      fs_write("/bin/spawntest", (const char*)spawntest, sizeof(spawntest), 0); }
    { static const unsigned char exectest[] = { 127,69,76,70,2,1,1,0,0,0,0,0,0,0,0,0,2,0,183,0,1,0,0,0,120,0,0,16,0,0,0,0,64,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,64,0,56,0,1,0,0,0,0,0,0,0,1,0,0,0,5,0,0,0,120,0,0,0,0,0,0,0,120,0,0,16,0,0,0,0,120,0,0,16,0,0,0,0,72,0,0,0,0,0,0,0,72,0,0,0,0,0,0,0,0,16,0,0,0,0,0,0,192,1,128,210,97,1,0,16,1,0,0,212,0,0,128,210,33,0,128,210,66,1,0,80,67,1,128,210,1,0,0,212,32,0,128,210,33,0,128,210,1,0,0,212,0,0,0,20,47,98,105,110,47,104,101,108,108,111,101,108,102,0,101,120,101,99,45,102,97,105,108,10 };
      fs_write("/bin/exectest", (const char*)exectest, sizeof(exectest), 0); }
}

/* --- Persistent snapshot on virtio-blk sector 1 (experimental) --- */
#define FS_IMG_SECTOR 1UL
#define FS_IMG_SECTORS 32UL
#define FS_IMG_SIZE (FS_IMG_SECTORS * 512UL)
#define FS_MAGIC "VANCOSFS"
#define FS_VERSION 2u
#define FS_HDR_SIZE 24u /* magic8 + count4 + version4 + checksum4 + payload_size4 */

static unsigned char fs_img[FS_IMG_SIZE] __attribute__((aligned(16)));
static size_t img_off;
static int img_overflow;

static void img_put(const void *src, size_t n)
{
    if(img_off + n > FS_IMG_SIZE) { img_overflow = 1; return; }
    kmemcpy(fs_img + img_off, src, n);
    img_off += n;
}

static unsigned int count_nodes(fs_node_t *n)
{
    unsigned int c = 0;
    for(fs_node_t *child=n->child; child; child=child->next) {
        c++;
        c += count_nodes(child);
    }
    return c;
}

static void build_path(fs_node_t *n, const char *parent, char *out, size_t max)
{
    size_t pos = 0;
    if(parent && parent[0]) {
        while(parent[pos] && pos+1<max) { out[pos]=parent[pos]; pos++; }
    }
    if(pos == 0 || out[pos-1] != '/') { if(pos+1<max) out[pos++]='/'; }
    for(size_t i=0; n->name[i] && pos+1<max; i++) out[pos++]=n->name[i];
    out[pos]=0;
}

static void emit_node(fs_node_t *n, const char *parent_path)
{
    if(img_overflow) return;
    if(n == root) {
        for(fs_node_t *c=n->child; c; c=c->next) emit_node(c, "");
        return;
    }

    char path[128];
    build_path(n, parent_path, path, sizeof(path));

    char p[64];
    kmemset(p, 0, sizeof(p));
    for(size_t i=0; path[i] && i<sizeof(p)-1; i++) p[i]=path[i];
    unsigned char type = (unsigned char)n->type;
    unsigned char pad[3] = {0,0,0};
    unsigned int size = n->type == FS_FILE ? (unsigned int)n->size : 0u;

    img_put(p, sizeof(p));
    img_put(&type, 1);
    img_put(pad, 3);
    img_put(&size, 4);
    if(size && n->data) img_put(n->data, size);

    for(fs_node_t *c=n->child; c; c=c->next) emit_node(c, path);
}

static unsigned int fs_checksum(const unsigned char *p, size_t n)
{
    /* Simple FNV-1a 32-bit; experimental integrity, not cryptographic. */
    unsigned int h = 2166136261u;
    for(size_t i=0;i<n;i++){ h ^= p[i]; h *= 16777619u; }
    return h;
}

int fs_save(void)
{
    if(!virtio_blk_ready()) return -1;

    kmemset(fs_img, 0, sizeof(fs_img));
    img_off = FS_HDR_SIZE;
    img_overflow = 0;

    unsigned int count = count_nodes(root);
    unsigned int version = FS_VERSION;
    emit_node(root, "");
    if(img_overflow) return -2;

    unsigned int payload_size = (unsigned int)(img_off - FS_HDR_SIZE);
    unsigned int csum = fs_checksum(fs_img + FS_HDR_SIZE, payload_size);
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

    size_t off = FS_HDR_SIZE;
    size_t end = FS_HDR_SIZE + payload_size;
    fs_clear();
    for(unsigned int i=0; i<count; i++) {
        if(off + 72 > end) return -5;
        const char *path = (const char*)(fs_img + off);
        unsigned char type = fs_img[off + 64];
        unsigned int size = *(unsigned int*)(fs_img + off + 68);
        off += 72;
        if(off + size > end) return -6;

        if(type == FS_DIR) {
            if(fs_mkdir(path) != 0 && fs_cd(path) != 0) return -7;
        } else {
            if(fs_write(path, (const char*)(fs_img + off), size, 0) != 0) return -8;
        }
        off += size;
    }
    cwd = root;
    return (int)count;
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
