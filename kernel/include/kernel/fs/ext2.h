#ifndef LOS_KERNEL_FS_EXT2_H
#define LOS_KERNEL_FS_EXT2_H

#include <kernel/fs/vfs.h>

enum vfs_err ext2_mount(struct vfs_dev_iface *iface, struct vfs_mount **ret);

#endif
