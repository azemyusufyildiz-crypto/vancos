#ifndef VANCOS_ARM64_FS_H
#define VANCOS_ARM64_FS_H

#include "lib.h"

typedef enum { FS_FILE = 0, FS_DIR = 1 } fs_type_t;

typedef struct fs_node {
    char name[32];
    fs_type_t type;
    struct fs_node *parent;
    struct fs_node *child;
    struct fs_node *next;
    char *data;
    size_t size;
    size_t cap;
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

void cmd_ls(const char *path);
void cmd_cat(const char *path);
void cmd_write_cmd(const char *args);  /* write <path> <text> */
void cmd_append_cmd(const char *args); /* append <path> <text> */
void cmd_mkdir(const char *path);
void cmd_touch(const char *path);
void cmd_rm(const char *path);
void cmd_cd(const char *path);
void cmd_pwd(void);
void cmd_stat(const char *path);
void cmd_fssave(void);
void cmd_fsload(void);

#endif
