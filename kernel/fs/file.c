#include <stddef.h>
#include <stdint.h>

#include <kernel/fs/file.h>
#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>

#include "fs_internal.h"

enum los_fs_err file_read(los_handle_t handle, void *buff, size_t count,
                          size_t *bytes_read)
{
        if (handle == LOS_INVALID_HANDLE || !buff)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        auto err              = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_FILE,
                              LOS_FS_RIGHT_READ,
                              (void **)&file);
        if (err)
                return LOS_FS_ERR_GENERIC;

        if (vfs_file_read(file, buff, count, bytes_read))
                return LOS_FS_ERR_GENERIC;

        if (*bytes_read != count)
                return LOS_FS_ERR_GENERIC;

        return LOS_FS_ERR_OK;
}

enum los_fs_err file_write(los_handle_t handle, const void *buff, size_t count,
                           size_t *bytes_written)
{
        if (handle == LOS_INVALID_HANDLE || !buff)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        auto err              = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_FILE,
                              LOS_FS_RIGHT_WRITE,
                              (void **)&file);
        if (err)
                return LOS_FS_ERR_GENERIC;

        if (vfs_file_write(file, buff, count, bytes_written))
                return LOS_FS_ERR_GENERIC;

        if (*bytes_written != count)
                return LOS_FS_ERR_GENERIC;

        return LOS_FS_ERR_OK;
}

enum los_fs_err file_open(const char *path, enum los_fs_rights rights,
                          los_handle_t *handle)
{
        if (!path || !handle)
                return LOS_FS_ERR_INVALID_ARG;

        if (rights != sanitise_rights(rights))
                return LOS_FS_ERR_RIGHTS;
        auto perms = rights_to_perms(rights);

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        switch (vfs_file_open(current->cwd,
                              path,
                              perms,
                              !!(rights & LOS_FS_RIGHT_CREATE),
                              &file)) {
        case VFS_ERR_OK:
                break;
        case VFS_ERR_INVALID_FILE_TYPE:
                return LOS_FS_ERR_TYPE;
        case VFS_ERR_NOT_FOUND:
                return LOS_FS_ERR_NOT_FOUND;
        case VFS_ERR_ALREADY_EXISTS:
                return LOS_FS_ERR_ALREADY_EXISTS;
        case VFS_ERR_GENERIC:
        case VFS_ERR_INVALID_ARG:
        case VFS_ERR_NO_MEMORY:
        case VFS_ERR_OP_NOT_SUPPORTED:
        case VFS_ERR_CORRUPT:
        case VFS_ERR_CHECKSUM:
        case VFS_ERR_BUSY:
        case VFS_ERR_OUT_OF_RANGE:
        case VFS_ERR_FEAT_NOT_SUPPORTED:
        case VFS_ERR_OUT_OF_SPACE:
        case VFS_ERR_NOT_EMPTY:
        case VFS_ERR_PERM:
                return LOS_FS_ERR_GENERIC;
        }

        if ((file->node->permissions & perms) != perms) {
                vfs_file_close(file);
                return LOS_FS_ERR_RIGHTS;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_FILE, rights, file);
        if (h == LOS_INVALID_HANDLE) {
                vfs_file_close(file);
                return LOS_FS_ERR_GENERIC;
        }
        vfs_file_unref(file);

        *handle = h;
        return LOS_FS_ERR_OK;
}

enum los_fs_err file_remove(const char *path)
{
        if (!path)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        switch (vfs_remove(current->cwd, path, 0)) {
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
        case VFS_ERR_GENERIC:
        case VFS_ERR_OP_NOT_SUPPORTED:
        case VFS_ERR_CORRUPT:
        case VFS_ERR_CHECKSUM:
        case VFS_ERR_BUSY:
        case VFS_ERR_OUT_OF_RANGE:
        case VFS_ERR_FEAT_NOT_SUPPORTED:
        case VFS_ERR_OUT_OF_SPACE:
        case VFS_ERR_ALREADY_EXISTS:
        case VFS_ERR_NOT_EMPTY:
        case VFS_ERR_PERM:
                return LOS_FS_ERR_GENERIC;
        }
        return LOS_FS_ERR_GENERIC;
}
