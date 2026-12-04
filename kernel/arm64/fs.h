#ifndef VANCOS_ARM64_FS_H
#define VANCOS_ARM64_FS_H

#include "lib.h"
#include "vfs.h"

/* Compatibility shim over VFS. Existing code uses fs_node_t fields directly;
 * we keep them populated for read-only resolved nodes. New code should use VFS. */
typedef enum { FS_FILE = VFS_FILE, FS_DIR = VFS_DIR } fs_type_t;

typedef struct fs_node {
    char name[32];
    fs_type_t type;
    struct fs_node *parent;
    struct fs_node *child;
    struct fs_node *next;
    char *data;
    size_t size;
    size_t cap;
    /* VFS backing */
    vnode_t *vn;
    char path[128];
} fs_node_t;

void fs_init(void);
fs_node_t *fs_resolve(const char *path);
int fs_mkdir(const char *path);
int fs_touch(const char *path);
int fs_write(const char *path, const char *data, size_t len, int append);
int fs_rm(const char *path);
const char *fs_cwd_path(void);
int fs_cd(const char *path);
int fs_save(void);
int fs_load(void);

/* Expose vfs path normalization/cwd */
const char *fs_cwd(void);

void cmd_ls(const char *path);
void cmd_cat(const char *path);
void cmd_write_cmd(const char *args);
void cmd_append_cmd(const char *args);
void cmd_mkdir(const char *path);
void cmd_touch(const char *path);
void cmd_rm(const char *path);
void cmd_cd(const char *path);
void cmd_pwd(void);
void cmd_stat(const char *path);
void cmd_fssave(void);
void cmd_fsload(void);

#endif
