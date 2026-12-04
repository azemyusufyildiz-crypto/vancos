#include "procfs.h"
#include "lib.h"
#include "kheap.h"
#include "sched.h"
#include "pmm.h"
#include "mmu.h"
#include "timer.h"

typedef struct proc_node {
    char name[VFS_NAME_MAX];
    vfs_type_t type;
    int kind; /* 0=dir,1=cpuinfo,2=meminfo,3=uptime,4=mounts,5=ps */
    vnode_t vnode;
    struct proc_node *children[16];
    int child_count;
} proc_node_t;

static const vnode_ops_t proc_ops;

static vnode_t *mk(proc_node_t *n, vfs_mount_t *mnt)
{
    n->vnode.type = n->type;
    n->vnode.ops = &proc_ops;
    n->vnode.mnt = mnt;
    n->vnode.fs_data = n;
    n->vnode.refcount = 1;
    size_t i=0; for(; n->name[i] && i<VFS_NAME_MAX-1; i++) n->vnode.name[i]=n->name[i]; n->vnode.name[i]=0;
    return &n->vnode;
}

static proc_node_t *new_node(const char *name, vfs_type_t type, int kind)
{
    proc_node_t *n = (proc_node_t*)kzalloc(sizeof(proc_node_t));
    if(!n) return 0;
    size_t i=0; for(; name[i] && i<VFS_NAME_MAX-1; i++) n->name[i]=name[i];
    n->name[i]=0; n->type=type; n->kind=kind;
    return n;
}

static void add_child(proc_node_t *dir, proc_node_t *ch)
{
    if(dir->child_count < 16) dir->children[dir->child_count++] = ch;
}

static int proc_lookup(vnode_t *dir, const char *name, vnode_t **out)
{
    proc_node_t *d = (proc_node_t*)dir->fs_data;
    for(int i=0;i<d->child_count;i++) {
        if(kstrcmp(d->children[i]->name, name)==0) { *out = vnode_get(&d->children[i]->vnode); return 0; }
    }
    return -1;
}

static int proc_readdir(vnode_t *dir, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out)
{
    proc_node_t *d = (proc_node_t*)dir->fs_data;
    if(idx >= (unsigned int)d->child_count) return -1;
    proc_node_t *c = d->children[idx];
    size_t j=0; for(; c->name[j] && j<VFS_NAME_MAX-1; j++) name_out[j]=c->name[j]; name_out[j]=0;
    if(type_out) *type_out = c->type;
    if(size_out) *size_out = 0;
    return 0;
}

static int append(char *buf, size_t cap, size_t *pos, const char *s)
{
    while(*s && *pos + 1 < cap) buf[(*pos)++] = *s++;
    buf[*pos] = 0;
    return 0;
}
static void append_u64(char *buf, size_t cap, size_t *pos, unsigned long v)
{
    char tmp[24]; int i=0;
    if(v==0) tmp[i++]='0';
    else { while(v){ tmp[i++]=(char)('0'+v%10); v/=10; } }
    while(i-- && *pos + 1 < cap) buf[(*pos)++]=tmp[i];
    buf[*pos]=0;
}
static void append_hex(char *buf, size_t cap, size_t *pos, unsigned long v)
{
    static const char h[]="0123456789abcdef";
    append(buf,cap,pos,"0x");
    for(int i=15;i>=0 && *pos+1<cap;i--) buf[(*pos)++]=h[(v>>(i*4))&0xF];
    buf[*pos]=0;
}

extern unsigned int smp_online_mask(void);

static int gen_content(proc_node_t *n, char *buf, size_t cap)
{
    size_t pos=0; buf[0]=0;
    if(n->kind==1) {
        unsigned long midr, mpidr;
        __asm__ volatile("mrs %0, midr_el1":"=r"(midr));
        __asm__ volatile("mrs %0, mpidr_el1":"=r"(mpidr));
        append(buf,cap,&pos,"processor\t: 0\nmidr\t\t: "); append_hex(buf,cap,&pos,midr); append(buf,cap,&pos,"\n");
        append(buf,cap,&pos,"mpidr\t\t: "); append_hex(buf,cap,&pos,mpidr); append(buf,cap,&pos,"\n");
        append(buf,cap,&pos,"smp_online\t: "); append_hex(buf,cap,&pos,(unsigned long)smp_online_mask()); append(buf,cap,&pos,"\n");
    } else if(n->kind==2) {
        pmm_stats_t st; pmm_get_stats(&st);
        append(buf,cap,&pos,"total_pages\t: "); append_u64(buf,cap,&pos,st.pages); append(buf,cap,&pos,"\n");
        append(buf,cap,&pos,"used_pages\t: "); append_u64(buf,cap,&pos,st.used); append(buf,cap,&pos,"\n");
        append(buf,cap,&pos,"free_pages\t: "); append_u64(buf,cap,&pos,st.free); append(buf,cap,&pos,"\n");
    } else if(n->kind==3) {
        unsigned long t = timer_ticks();
        append(buf,cap,&pos,"ticks\t: "); append_u64(buf,cap,&pos,t); append(buf,cap,&pos,"\n");
        append(buf,cap,&pos,"hz\t: 100\n");
    } else if(n->kind==4) {
        append(buf,cap,&pos,"/ ramfs\n");
        append(buf,cap,&pos,"/proc proc\n");
    } else if(n->kind==5) {
        append(buf,cap,&pos,"pid state cpu name\n");
        /* simple: no direct task table access; report count */
        append(buf,cap,&pos,"(use ps command for full table)\n");
    }
    return (int)pos;
}

static int proc_read(vnode_t *vn, size_t off, void *out, size_t len)
{
    proc_node_t *n = (proc_node_t*)vn->fs_data;
    char buf[512];
    int sz = gen_content(n, buf, sizeof(buf));
    if(sz < 0) return -1;
    if(off >= (size_t)sz) return 0;
    size_t avail = (size_t)sz - off;
    if(len > avail) len = avail;
    kmemcpy(out, buf + off, len);
    return (int)len;
}

static int proc_stat_size(vnode_t *vn, size_t *size_out)
{
    proc_node_t *n = (proc_node_t*)vn->fs_data;
    char buf[512];
    int sz = gen_content(n, buf, sizeof(buf));
    if(size_out) *size_out = sz > 0 ? (size_t)sz : 0;
    return 0;
}

static const vnode_ops_t proc_ops = {
    .lookup = proc_lookup,
    .readdir = proc_readdir,
    .read = proc_read,
    .write = 0,
    .truncate = 0,
    .create = 0,
    .unlink = 0,
    .stat_size = proc_stat_size,
};

static int proc_mount(vfs_mount_t *mnt, const char *dev)
{
    (void)dev;
    proc_node_t *root = new_node("/", VFS_DIR, 0);
    if(!root) return -1;
    proc_node_t *cpuinfo = new_node("cpuinfo", VFS_FILE, 1);
    proc_node_t *meminfo = new_node("meminfo", VFS_FILE, 2);
    proc_node_t *uptime = new_node("uptime", VFS_FILE, 3);
    proc_node_t *mounts = new_node("mounts", VFS_FILE, 4);
    proc_node_t *ps = new_node("ps", VFS_FILE, 5);
    add_child(root, cpuinfo); add_child(root, meminfo); add_child(root, uptime); add_child(root, mounts); add_child(root, ps);
    mnt->root = mk(root, mnt);
    mk(cpuinfo, mnt); mk(meminfo, mnt); mk(uptime, mnt); mk(mounts, mnt); mk(ps, mnt);
    mnt->fs_data = root;
    return 0;
}

static int proc_sync(vfs_mount_t *mnt){ (void)mnt; return 0; }
const vfs_fs_ops_t procfs_fs_ops = { .name="proc", .mount=proc_mount, .sync=proc_sync };
