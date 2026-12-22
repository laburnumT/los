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
        if (handle == LOS_HANDLE_INVALID || !out_entry)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_dir *dir = nullptr;
        auto err            = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_DIR,
                              LOS_FS_MODE_READ,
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

enum los_fs_err dir_open(const char *path, enum los_fs_mode mode,
                         los_handle_t *handle)
{
        if (!path || !handle)
                return LOS_FS_ERR_INVALID_ARG;

        if (mode != sanitise_mode(mode))
                return LOS_FS_ERR_RIGHTS;

        auto current = sched_get_current();
        if (!current || !current->handle_table || !current->cwd)
                return LOS_FS_ERR_GENERIC;

        enum vfs_node_permissions perms =
            (VFS_NODE_PERM_R | VFS_NODE_PERM_W) & current->cwd->permissions;

        struct vfs_dir *dir = nullptr;
        auto err            = vfs_dir_open(current->cwd, path, &dir);
        if (err)
                return convert_error(err);

        if ((dir->node->permissions & perms) != perms) {
                vfs_dir_close(dir);
                return LOS_FS_ERR_RIGHTS;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_DIR, mode, dir);
        if (h == LOS_HANDLE_INVALID) {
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

        return convert_error(vfs_remove(current->cwd, path, 1));
}

enum los_fs_err dir_create(const char *path, los_handle_t *handle)
{
        if (!path || !handle)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table || !current->cwd)
                return LOS_FS_ERR_GENERIC;

        auto perms = current->cwd->permissions;

        struct vfs_dir *dir;
        auto err = vfs_dir_create(current->cwd, path, perms, &dir);
        if (err)
                return convert_error(err);

        if ((dir->node->permissions & perms) != perms) {
                vfs_remove(current->cwd, path, 1);
                vfs_dir_close(dir);
                return LOS_FS_ERR_RIGHTS;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_DIR, perms, dir);
        if (h == LOS_HANDLE_INVALID) {
                vfs_remove(current->cwd, path, 1);
                vfs_dir_close(dir);
                return LOS_FS_ERR_GENERIC;
        }
        vfs_dir_unref(dir);

        *handle = h;
        return LOS_FS_ERR_OK;
}
