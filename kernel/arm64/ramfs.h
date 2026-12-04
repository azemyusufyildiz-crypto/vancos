#ifndef VANCOS_ARM64_RAMFS_H
#define VANCOS_ARM64_RAMFS_H

#include "vfs.h"

extern const vfs_fs_ops_t ramfs_fs_ops;

/* Populate initial / contents. Called after mount. */
void ramfs_seed(vnode_t *root);

#endif
