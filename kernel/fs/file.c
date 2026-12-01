#include <stddef.h>
#include <stdint.h>

#include <kernel/fs/file.h>
#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>

static enum los_fs_rights sanitise_rights(enum los_fs_rights rights)
{
        return rights & (LOS_FS_RIGHT_READ);
}

enum los_fs_err file_read(los_handle_t handle, char *buff, size_t count,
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

        if (vfs_read(file, buff, count, bytes_read))
                return LOS_FS_ERR_GENERIC;

        if (*bytes_read != count)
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

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        switch (vfs_open(current->cwd, path, &file)) {
        case VFS_ERR_OK:
                break;
        case VFS_ERR_INVALID_FILE_TYPE:
                return LOS_FS_ERR_TYPE;
        case VFS_ERR_NOT_FOUND:
                return LOS_FS_ERR_NOT_FOUND;
        case VFS_ERR_GENERIC:
        case VFS_ERR_INVALID_ARG:
        case VFS_ERR_NO_MEMORY:
        case VFS_ERR_OP_NOT_SUPPORTED:
        case VFS_ERR_CORRUPT:
        case VFS_ERR_CHECKSUM:
        case VFS_ERR_BUSY:
        case VFS_ERR_OUT_OF_RANGE:
                return LOS_FS_ERR_GENERIC;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_FILE, rights, file);
        if (h == LOS_INVALID_HANDLE) {
                vfs_file_unref(file);
                return LOS_FS_ERR_GENERIC;
        }

        *handle = h;
        return LOS_FS_ERR_OK;
}
