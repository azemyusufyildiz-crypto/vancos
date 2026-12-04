#ifndef VANCOS_ARM64_VFS_H
#define VANCOS_ARM64_VFS_H

#include "lib.h"

#define VFS_NAME_MAX 32
#define VFS_PATH_MAX 128
#define VFS_MOUNT_MAX 8

typedef enum { VFS_FILE = 0, VFS_DIR = 1 } vfs_type_t;

struct vnode;
struct vfs_mount;
struct file;

/* Per-filesystem-type operations (superblock/volume level). */
typedef struct vfs_fs_ops {
    const char *name;
    int (*mount)(struct vfs_mount *mnt, const char *dev);
    int (*sync)(struct vfs_mount *mnt);
} vfs_fs_ops_t;

/* Per-node operations. All paths are relative to the node/filesystem. */
typedef struct vnode_ops {
    int (*lookup)(struct vnode *dir, const char *name, struct vnode **out);
    int (*readdir)(struct vnode *dir, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out);
    int (*read)(struct vnode *vn, size_t off, void *buf, size_t len);
    int (*write)(struct vnode *vn, size_t off, const void *buf, size_t len);
    int (*truncate)(struct vnode *vn);
    int (*create)(struct vnode *dir, const char *name, vfs_type_t type, struct vnode **out);
    int (*unlink)(struct vnode *dir, const char *name);
    int (*stat_size)(struct vnode *vn, size_t *size_out);
} vnode_ops_t;

typedef struct vnode {
    char name[VFS_NAME_MAX];
    vfs_type_t type;
    const vnode_ops_t *ops;
    struct vfs_mount *mnt;
    void *fs_data;      /* backend-private */
    unsigned int refcount;
} vnode_t;

typedef struct vfs_mount {
    char path[VFS_PATH_MAX];  /* mountpoint absolute path, "/" for root */
    const vfs_fs_ops_t *fs_ops;
    vnode_t *root;
    void *fs_data;
    int used;
} vfs_mount_t;

/* Open file description (kernel-side). */
typedef struct file {
    vnode_t *vn;
    size_t off;
    unsigned int flags;
    int used;
} file_t;

#define VFS_O_READ  0x1u
#define VFS_O_WRITE 0x2u
#define VFS_O_CREAT 0x4u
#define VFS_O_TRUNC 0x8u
#define VFS_O_APPEND 0x10u

void vfs_init(void);
int vfs_mount(const char *path, const vfs_fs_ops_t *fs_ops, const char *dev);
int vfs_lookup(const char *path, vnode_t **out);
int vfs_open(const char *path, unsigned int flags, file_t *out);
int vfs_close(file_t *f);
int vfs_read(file_t *f, void *buf, size_t len);
int vfs_write(file_t *f, const void *buf, size_t len);
int vfs_mkdir(const char *path);
int vfs_create_file(const char *path);
int vfs_unlink(const char *path);
int vfs_stat(const char *path, vfs_type_t *type, size_t *size);
int vfs_readdir(const char *path, unsigned int idx, char *name_out, vfs_type_t *type_out, size_t *size_out);

/* Helpers */
vnode_t *vnode_get(vnode_t *vn);
void vnode_put(vnode_t *vn);
const char *vfs_cwd(void);
int vfs_chdir(const char *path);

/* Debug */
void cmd_mounts(void);

#endif
