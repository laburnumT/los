#ifndef LOS_KERNEL_FS_INTERNAL_H
#define LOS_KERNEL_FS_INTERNAL_H

#include <stdint.h>

#include <kernel/fs/vfs.h>

#include <los/fs.h>

inline static enum los_fs_mode sanitise_mode(enum los_fs_mode mode)
{
        mode &= (LOS_FS_MODE_READ | LOS_FS_MODE_WRITE | LOS_FS_MODE_TRUNC |
                 LOS_FS_MODE_MUST_CREATE | LOS_FS_MODE_APPEND |
                 LOS_FS_MODE_TRUNC_OR_CREATE | LOS_FS_MODE_CAN_CREATE);
        if ((mode & LOS_FS_MODE_WRITE) && (mode & LOS_FS_MODE_APPEND))
                return 0;
        if ((mode & LOS_FS_MODE_WRITE) && (mode & LOS_FS_MODE_APPEND))
                return 0;
        return mode;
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

inline static enum los_fs_err convert_error(enum vfs_err err)
{
        switch (err) {
        case VFS_ERR_OK:
                return LOS_FS_ERR_OK;
        case VFS_ERR_INVALID_ARG:
                return LOS_FS_ERR_INVALID_ARG;
        case VFS_ERR_NO_MEMORY:
                return LOS_FS_ERR_NO_MEMORY;
        case VFS_ERR_INVALID_FILE_TYPE:
                return LOS_FS_ERR_TYPE;
        case VFS_ERR_NOT_FOUND:
                return LOS_FS_ERR_NOT_FOUND;
        case VFS_ERR_FEAT_NOT_SUPPORTED:
        case VFS_ERR_OP_NOT_SUPPORTED:
                return LOS_FS_ERR_NOT_SUPPORTED;
        case VFS_ERR_PERM:
                return LOS_FS_ERR_RIGHTS;
        case VFS_ERR_NOT_EMPTY:
                return LOS_FS_ERR_NOT_EMPTY;
        case VFS_ERR_OUT_OF_RANGE:
                return LOS_FS_ERR_OUT_OF_RANGE;
        case VFS_ERR_CORRUPT:
        case VFS_ERR_CHECKSUM:
        case VFS_ERR_BUSY:
        case VFS_ERR_OUT_OF_SPACE:
        case VFS_ERR_ALREADY_EXISTS:
        case VFS_ERR_GENERIC:
                break;
        }
        return LOS_FS_ERR_GENERIC;
}

#endif
