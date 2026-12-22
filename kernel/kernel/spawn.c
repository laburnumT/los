#include <libelf.h>
#include <stddef.h>
#include <stdlib.h>

#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>
#include <kernel/spawn.h>

#include <los/handle.h>
#include <los/spawn.h>

enum los_spawn_err spawn_process(const char *path, size_t argc,
                                 const char **argv, size_t handle_cnt,
                                 const struct los_spawn_handle *handles,
                                 los_handle_t stdio_in, los_handle_t stdio_out,
                                 los_handle_t *ret)
{
        auto current = sched_get_current();

        struct vfs_file *fp;
        switch (vfs_file_open(current->cwd, path, 0, &fp)) {
        case VFS_ERR_OK:
                break;
        case VFS_ERR_NOT_FOUND:
                return LOS_SPAWN_ERR_NOT_FOUND;
        case VFS_ERR_PERM:
                return LOS_SPAWN_ERR_PERM;
        case VFS_ERR_GENERIC:
        case VFS_ERR_INVALID_ARG:
        case VFS_ERR_INVALID_FILE_TYPE:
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
                return LOS_SPAWN_ERR_EXEC_FILE;
        }

        unsigned char *file = malloc(fp->node->size);
        if (!file) {
                vfs_file_close(fp);
                return LOS_SPAWN_ERR_NO_MEMORY;
        }

        defer
        {
                free(file);
        };
        if (vfs_file_read(fp, file, fp->node->size, &(size_t){})) {
                vfs_file_close(fp);
                return LOS_SPAWN_ERR_EXEC_FILE;
        }

        if (vfs_file_close(fp))
                return LOS_SPAWN_ERR_EXEC_FILE;

        struct libelf_state state;
        if (libelf_load_elf(file, &state))
                return LOS_SPAWN_ERR_EXEC_FILE;

        auto new_process = sched_create_process(path,
                                                argc,
                                                argv,
                                                &state,
                                                16834,
                                                1,
                                                current->cwd,
                                                handle_cnt,
                                                handles,
                                                stdio_in,
                                                stdio_out);
        if (!new_process)
                return LOS_SPAWN_ERR_PROCESS;

        los_handle_t h = handle_create(
            current->handle_table, LOS_HANDLE_TYPE_PROC, 0, new_process);
        sched_proc_unref(new_process);
        if (h == LOS_HANDLE_INVALID)
                return LOS_SPAWN_ERR_GENERIC;

        sched_add_process(new_process);
        *ret = h;
        return LOS_SPAWN_ERR_OK;
}
