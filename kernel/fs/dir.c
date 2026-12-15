#include <stddef.h>
#include <stdint.h>

#include <kernel/fs/dir.h>
#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>

#include "fs_internal.h"

enum los_fs_err dir_read(los_handle_t handle, struct los_dir_entry *out_entry)
{
        if (handle == LOS_INVALID_HANDLE || !out_entry)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_dir *dir = nullptr;
        auto err            = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_DIR,
                              LOS_FS_RIGHT_READ,
                              (void **)&dir);
        if (err)
                return LOS_FS_ERR_GENERIC;

        struct vfs_dir_entry *entry = nullptr;
        if (vfs_dir_read(dir, &entry))
                return LOS_FS_ERR_GENERIC;

        out_entry->type = convert_filetype(entry->type);
        out_entry->name = entry->name;

        entry->name = nullptr;
        vfs_dir_entry_free(entry);

        return LOS_FS_ERR_OK;
}

enum los_fs_err dir_open(const char *path, enum los_fs_rights rights,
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

        struct vfs_dir *dir = nullptr;
        switch (vfs_dir_open(current->cwd,
                             path,
                             perms,
                             !!(rights & LOS_FS_RIGHT_CREATE),
                             &dir)) {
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
        case VFS_ERR_FEAT_NOT_SUPPORTED:
        case VFS_ERR_OUT_OF_SPACE:
        case VFS_ERR_ALREADY_EXISTS:
        case VFS_ERR_NOT_EMPTY:
        case VFS_ERR_PERM:
                return LOS_FS_ERR_GENERIC;
        }

        if ((dir->node->permissions & perms) != perms) {
                vfs_dir_close(dir);
                return LOS_FS_ERR_RIGHTS;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_DIR, rights, dir);
        if (h == LOS_INVALID_HANDLE) {
                vfs_dir_close(dir);
                return LOS_FS_ERR_GENERIC;
        }
        vfs_dir_unref(dir);

        *handle = h;
        return LOS_FS_ERR_OK;
}

enum los_fs_err dir_remove(const char *path)
{
        if (!path)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        switch (vfs_remove(current->cwd, path, 1)) {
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
