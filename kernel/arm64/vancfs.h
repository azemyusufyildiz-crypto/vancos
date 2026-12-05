#ifndef VANCOS_ARM64_VANCFS_H
#define VANCOS_ARM64_VANCFS_H

#include "vfs.h"
#include "block.h"

extern const vfs_fs_ops_t vancfs_fs_ops;

int vancfs_format(block_dev_t *dev);
int vancfs_probe(block_dev_t *dev);
int vancfs_fsck_cmd(void);
void cmd_fsck(void);
void cmd_vancfs_debug_dirty(void);
void cmd_vancfs_debug_corrupt(void);
void cmd_vancfs_debug_badsb(void);
void cmd_vancfs_debug_failcommit(void);

#endif
