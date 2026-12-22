#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <kernel/fs/file.h>
#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>

#include "fs_internal.h"

enum los_fs_err file_seek(los_handle_t handle, long offset,
                          enum stdio_seek_origin origin)
{
        if (handle == LOS_HANDLE_INVALID)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        auto err              = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_FILE,
                              0,
                              (void **)&file);
        if (err)
                return LOS_FS_ERR_GENERIC;

        switch (origin) {
        case SEEK_SET:
                if (offset < 0 || (size_t)offset > file->node->size)
                        return LOS_FS_ERR_OUT_OF_RANGE;
                file->offset = offset;
                break;
        case SEEK_CUR:
                if (offset < 0 && (size_t)(-1 * offset) > file->offset)
                        return LOS_FS_ERR_OUT_OF_RANGE;
                if (offset > 0 &&
                    file->offset + (size_t)offset > file->node->size)
                        return LOS_FS_ERR_OUT_OF_RANGE;
                file->offset += offset;
                break;
        case SEEK_END:
                if (offset < 0 || (size_t)offset > file->node->size)
                        return LOS_FS_ERR_OUT_OF_RANGE;
                file->offset = file->node->size - offset;
                break;
        default:
                return LOS_FS_ERR_INVALID_ARG;
        }

        return LOS_FS_ERR_OK;
}

enum los_fs_err file_read(los_handle_t handle, void *buff, size_t count,
                          size_t *bytes_read)
{
        if (handle == LOS_HANDLE_INVALID || !buff)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        auto err              = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_FILE,
                              VFS_NODE_PERM_R,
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
        if (handle == LOS_HANDLE_INVALID || !buff)
                return LOS_FS_ERR_INVALID_ARG;

        auto current = sched_get_current();
        if (!current || !current->handle_table)
                return LOS_FS_ERR_GENERIC;

        struct vfs_file *file = nullptr;
        auto err              = handle_get(current->handle_table,
                              handle,
                              LOS_HANDLE_TYPE_FILE,
                              VFS_NODE_PERM_W,
                              (void **)&file);
        if (err)
                return LOS_FS_ERR_GENERIC;

        if (vfs_file_write(file, buff, count, bytes_written))
                return LOS_FS_ERR_GENERIC;

        if (*bytes_written != count)
                return LOS_FS_ERR_GENERIC;

        return LOS_FS_ERR_OK;
}

enum los_fs_err file_open(const char *path, enum los_fs_mode mode,
                          los_handle_t *handle)
{
        if (!path || !handle)
                return LOS_FS_ERR_INVALID_ARG;

        if (mode != sanitise_mode(mode))
                return LOS_FS_ERR_INVALID_MODE;

        auto current = sched_get_current();
        if (!current || !current->handle_table || !current->cwd)
                return LOS_FS_ERR_GENERIC;

        enum vfs_node_permissions perms =
            (VFS_NODE_PERM_R | VFS_NODE_PERM_W) & current->cwd->permissions;

        uint8_t was_created   = 0;
        struct vfs_file *file = nullptr;
        if ((mode & LOS_FS_MODE_MUST_CREATE) ||
            (mode & LOS_FS_MODE_CAN_CREATE)) {
                auto err    = vfs_file_create(current->cwd,
                                           path,
                                           perms,
                                           !!(mode & LOS_FS_MODE_APPEND),
                                           &file);
                was_created = 1;
                if (err) {
                        if (err == VFS_ERR_ALREADY_EXISTS &&
                            (mode & LOS_FS_MODE_CAN_CREATE)) {
                                auto err =
                                    vfs_file_open(current->cwd,
                                                  path,
                                                  !!(mode & LOS_FS_MODE_APPEND),
                                                  &file);
                                was_created = 0;
                                if (err)
                                        return convert_error(err);
                        } else {
                                return convert_error(err);
                        }
                }
        } else if (mode & LOS_FS_MODE_TRUNC_OR_CREATE) {
                auto err = vfs_remove(current->cwd, path, 0);
                if (err && err != VFS_ERR_NOT_FOUND)
                        return convert_error(err);
                err         = vfs_file_create(current->cwd,
                                      path,
                                      perms,
                                      !!(mode & LOS_FS_MODE_APPEND),
                                      &file);
                was_created = 1;
                if (err)
                        return convert_error(err);
        } else {
                auto err = vfs_file_open(
                    current->cwd, path, !!(mode & LOS_FS_MODE_APPEND), &file);
                if (err)
                        return convert_error(err);
        }

        if ((file->node->permissions & perms) != perms) {
                if (was_created)
                        vfs_remove(current->cwd, path, 0);
                vfs_file_close(file);
                return LOS_FS_ERR_RIGHTS;
        }

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_FILE, perms, file);
        if (h == LOS_HANDLE_INVALID) {
                if (was_created)
                        vfs_remove(current->cwd, path, 0);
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

        return convert_error(vfs_remove(current->cwd, path, 0));
}
