#ifndef LOS_KERNEL_FS_INTERNAL_H
#define LOS_KERNEL_FS_INTERNAL_H

#include <stdint.h>

#include <kernel/fs/vfs.h>

#include <los/fs.h>

inline static enum los_fs_rights sanitise_rights(enum los_fs_rights rights)
{
        return rights &
               (LOS_FS_RIGHT_READ | LOS_FS_RIGHT_WRITE | LOS_FS_RIGHT_CREATE);
}

inline static enum vfs_node_permissions
rights_to_perms(enum los_fs_rights rights)
{
        enum vfs_node_permissions perms = 0;
        if (rights & LOS_FS_RIGHT_READ)
                perms |= VFS_NODE_PERM_R;
        if (rights & LOS_FS_RIGHT_WRITE)
                perms |= VFS_NODE_PERM_W;
        return perms;
}

inline static enum los_fs_filetype convert_filetype(enum vfs_filetype type)
{
        switch (type) {
        case VFS_FT_FILE:
                return LOS_FS_FT_FILE;
        case VFS_FT_DIR:
                return LOS_FS_FT_DIR;
        case VFS_FT_HARD_LINK:
                return LOS_FS_FT_HARD_LINK;
        case VFS_FT_SYM_LINK:
                return LOS_FS_FT_SYM_LINK;
        }
        unreachable();
}

#endif
