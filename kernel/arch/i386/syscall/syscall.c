#include <_helper.h>
#include <mm/mm.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/dir.h>
#include <kernel/fs/file.h>
#include <kernel/handle.h>
#include <kernel/interrupt.h>
#include <kernel/mm.h>
#include <kernel/sched.h>
#include <kernel/spawn.h>
#include <kernel/syscall.h>
#include <kernel/timer.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/sched.h>
#include <los/spawn.h>
#include <los/syscall.h>

#include "context.h"
#include "gdt.h"
#include "idt.h"
#include "interrupt.h"
#include "sched.h"

static uint32_t _write_char(uint32_t c, [[maybe_unused]] uint32_t arg2,
                            [[maybe_unused]] uint32_t arg3,
                            [[maybe_unused]] uint32_t arg4,
                            [[maybe_unused]] uint32_t arg5,
                            [[maybe_unused]] uint32_t arg6)
{
        return putchar((char)c);
}

static uint32_t
_read_char([[maybe_unused]] uint32_t arg1, [[maybe_unused]] uint32_t arg2,
           [[maybe_unused]] uint32_t arg3, [[maybe_unused]] uint32_t arg4,
           [[maybe_unused]] uint32_t arg5, [[maybe_unused]] uint32_t arg6)
{
        return getchar();
}

static uint32_t _file_read(uint32_t handle, uint32_t buff, uint32_t count,
                           uint32_t bytes_read, [[maybe_unused]] uint32_t arg5,
                           [[maybe_unused]] uint32_t arg6)
{
        if (!count || !(void *)bytes_read)
                return LOS_FS_ERR_INVALID_ARG;

        void *k_buff = malloc(count);
        if (!k_buff)
                return LOS_FS_ERR_NO_MEMORY;

        defer
        {
                free(k_buff);
        };

        size_t k_bytes_read = 0;

        auto err =
            file_read((los_handle_t)handle, k_buff, count, &k_bytes_read);
        if (err)
                return err;

        if (mm_copy_to_user((uintptr_t)buff, k_buff, k_bytes_read) !=
            k_bytes_read)
                return LOS_FS_ERR_GENERIC;
        if (mm_copy_to_user((uintptr_t)bytes_read,
                            &k_bytes_read,
                            sizeof(k_bytes_read)) != sizeof(k_bytes_read))
                return LOS_FS_ERR_GENERIC;

        return err;
}

static uint32_t _file_write(uint32_t handle, uint32_t buff, uint32_t count,
                            uint32_t bytes_written,
                            [[maybe_unused]] uint32_t arg5,
                            [[maybe_unused]] uint32_t arg6)
{
        if (!count || !(void *)bytes_written)
                return LOS_FS_ERR_INVALID_ARG;

        void *k_buff = malloc(count);
        if (!k_buff)
                return LOS_FS_ERR_NO_MEMORY;

        defer
        {
                free(k_buff);
        };

        if (mm_copy_from_user(k_buff, (uintptr_t)buff, count) != count)
                return LOS_FS_ERR_GENERIC;

        size_t k_bytes_written = 0;

        auto err =
            file_write((los_handle_t)handle, k_buff, count, &k_bytes_written);
        if (err)
                return err;

        if (mm_copy_to_user((uintptr_t)bytes_written,
                            &k_bytes_written,
                            sizeof(k_bytes_written)) != sizeof(k_bytes_written))
                return LOS_FS_ERR_GENERIC;

        return err;
}

static uint32_t _alloc(uint32_t cnt, uint32_t attributes,
                       [[maybe_unused]] uint32_t arg3,
                       [[maybe_unused]] uint32_t arg4,
                       [[maybe_unused]] uint32_t arg5,
                       [[maybe_unused]] uint32_t arg6)
{
        return (uint32_t)mm_alloc_pages((size_t)cnt, (enum mm_gp)attributes);
}

static uint32_t _sleep(uint32_t millis, [[maybe_unused]] uint32_t arg2,
                       [[maybe_unused]] uint32_t arg3,
                       [[maybe_unused]] uint32_t arg4,
                       [[maybe_unused]] uint32_t arg5,
                       [[maybe_unused]] uint32_t arg6)
{
        timer_sleep((size_t)millis);
        return 0;
}

static uint32_t
_yield([[maybe_unused]] uint32_t arg1, [[maybe_unused]] uint32_t arg2,
       [[maybe_unused]] uint32_t arg3, [[maybe_unused]] uint32_t arg4,
       [[maybe_unused]] uint32_t arg5, [[maybe_unused]] uint32_t arg6)
{
        schedule();
        return 0;
}

static uint32_t _exit(uint32_t status, [[maybe_unused]] uint32_t arg2,
                      [[maybe_unused]] uint32_t arg3,
                      [[maybe_unused]] uint32_t arg4,
                      [[maybe_unused]] uint32_t arg5,
                      [[maybe_unused]] uint32_t arg6)
{
        sched_remove_process(LOS_SCHED_EXIT_REASON_NORMAL, (int)status);
        return 0;
}

static uint32_t _file_open(uint32_t path, uint32_t flags, uint32_t out_handle,
                           [[maybe_unused]] uint32_t arg4,
                           [[maybe_unused]] uint32_t arg5,
                           [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)path || !(void *)out_handle)
                return LOS_FS_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user(path, 0);
        if (!k_path)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        los_handle_t k_handle = LOS_HANDLE_INVALID;

        auto err = file_open(k_path, (enum los_fs_mode)flags, &k_handle);

        if (mm_copy_to_user((uintptr_t)out_handle,
                            &k_handle,
                            sizeof(k_handle)) != sizeof(k_handle))
                return LOS_FS_ERR_GENERIC;

        return err;
}

static uint32_t _file_remove(uint32_t path, [[maybe_unused]] uint32_t arg2,
                             [[maybe_unused]] uint32_t arg3,
                             [[maybe_unused]] uint32_t arg4,
                             [[maybe_unused]] uint32_t arg5,
                             [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)path)
                return LOS_FS_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user(path, 0);
        if (!k_path)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        return file_remove(k_path);
}

static uint32_t _dir_create(uint32_t path, uint32_t out_handle,
                            [[maybe_unused]] uint32_t arg3,
                            [[maybe_unused]] uint32_t arg4,
                            [[maybe_unused]] uint32_t arg5,
                            [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)path || !(void *)out_handle)
                return LOS_FS_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user(path, 0);
        if (!k_path)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        los_handle_t k_handle = LOS_HANDLE_INVALID;

        auto err = dir_create(k_path, &k_handle);

        if (mm_copy_to_user((uintptr_t)out_handle,
                            &k_handle,
                            sizeof(k_handle)) != sizeof(k_handle))
                return LOS_FS_ERR_GENERIC;

        return err;
}

static uint32_t _dir_open(uint32_t path, uint32_t flags, uint32_t out_handle,
                          [[maybe_unused]] uint32_t arg4,
                          [[maybe_unused]] uint32_t arg5,
                          [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)path || !(void *)out_handle)
                return LOS_FS_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user(path, 0);
        if (!k_path)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        los_handle_t k_handle = LOS_HANDLE_INVALID;

        auto err = dir_open(k_path, (enum los_fs_mode)flags, &k_handle);

        if (mm_copy_to_user((uintptr_t)out_handle,
                            &k_handle,
                            sizeof(k_handle)) != sizeof(k_handle))
                return LOS_FS_ERR_GENERIC;

        return err;
}

static uint32_t _dir_remove(uint32_t path, [[maybe_unused]] uint32_t arg2,
                            [[maybe_unused]] uint32_t arg3,
                            [[maybe_unused]] uint32_t arg4,
                            [[maybe_unused]] uint32_t arg5,
                            [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)path)
                return LOS_FS_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user(path, 0);
        if (!k_path)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        return dir_remove(k_path);
}

static enum los_fs_err _dir_read_helper(los_handle_t handle,
                                        struct los_dir_entry *c_entry, size_t n)
{
        if (!c_entry || n == 1)
                return LOS_FS_ERR_INVALID_ARG;

        struct los_dir_entry user_cpy;
        if (mm_copy_from_user(&user_cpy,
                              (uintptr_t)c_entry,
                              sizeof(user_cpy)) != sizeof(user_cpy))
                return LOS_FS_ERR_GENERIC;

        if (!user_cpy.name)
                return LOS_FS_ERR_INVALID_ARG;

        struct los_dir_entry k_entry = {};
        auto err                     = dir_read(handle, &k_entry);
        if (err)
                return err;

        if (!k_entry.name)
                return LOS_FS_ERR_GENERIC;

        defer
        {
                free(k_entry.name);
        };

        size_t len     = strlen(k_entry.name);
        size_t to_copy = n ? min(len, n - 1) : len;
        if (to_copy > 0 &&
            mm_copy_to_user((uintptr_t)user_cpy.name, k_entry.name, to_copy) !=
                to_copy)
                return LOS_FS_ERR_GENERIC;

        char nul = '\0';
        if (mm_copy_to_user((uintptr_t)user_cpy.name + to_copy * sizeof(nul),
                            &nul,
                            sizeof(nul)) != sizeof(nul))
                return LOS_FS_ERR_GENERIC;

        if (mm_copy_to_user((uintptr_t)c_entry +
                                offsetof(typeof(*c_entry), type),
                            &k_entry.type,
                            sizeof(k_entry.type)) != sizeof(k_entry.type))
                return LOS_FS_ERR_GENERIC;

        return LOS_FS_ERR_OK;
}

static uint32_t _dir_read(uint32_t handle, uint32_t entry, uint32_t n,
                          [[maybe_unused]] uint32_t arg4,
                          [[maybe_unused]] uint32_t arg5,
                          [[maybe_unused]] uint32_t arg6)
{
        return _dir_read_helper(
            (los_handle_t)handle, (struct los_dir_entry *)entry, (size_t)n);
}

static uint32_t _spawn(uint32_t path, uint32_t argc, uint32_t argv,
                       uint32_t handles, uint32_t stdio_red,
                       uint32_t out_handle)
{
        if (!(void *)path || !(void *)out_handle)
                return LOS_SPAWN_ERR_INVALID_ARG;

        if ((size_t)argc > SIZE_MAX / sizeof(uintptr_t) - 1)
                return LOS_SPAWN_ERR_INVALID_ARG;

        char *k_path = mm_strdup_from_user((uintptr_t)path, 0);
        if (!k_path)
                return LOS_SPAWN_ERR_GENERIC;

        defer
        {
                free(k_path);
        };

        size_t argv_size  = (size_t)argc * sizeof(uintptr_t);
        uintptr_t *u_argv = argv_size ? malloc(argv_size) : nullptr;
        if (argv_size && !u_argv)
                return LOS_SPAWN_ERR_NO_MEMORY;

        defer
        {
                free(u_argv);
        };

        if (mm_copy_from_user(u_argv, (uintptr_t)argv, argv_size) != argv_size)
                return LOS_SPAWN_ERR_GENERIC;

        char **k_argv = malloc(((size_t)argc + 1) * sizeof(*k_argv));
        if (!k_argv)
                return LOS_SPAWN_ERR_NO_MEMORY;

        for (size_t i = 0; i < (size_t)argc; ++i) {
                k_argv[i] = mm_strdup_from_user(u_argv[i], 0);
                if (!k_argv[i]) {
                        for (size_t j = 0; j < i; ++j)
                                free(k_argv[j]);
                        free(k_argv);
                        return LOS_SPAWN_ERR_GENERIC;
                }
        }

        k_argv[(size_t)argc] = nullptr;

        defer
        {
                for (size_t i = 0; i < (size_t)argc; ++i)
                        free(k_argv[i]);

                free(k_argv);
        };

        struct los_spawn_handles k_spawn_handles;
        size_t handle_cnt;
        if (!(void *)handles) {
                handle_cnt = 0;
        } else {
                if (mm_copy_from_user(&k_spawn_handles,
                                      (uintptr_t)handles,
                                      sizeof(k_spawn_handles)) !=
                    sizeof(k_spawn_handles))
                        return LOS_SPAWN_ERR_GENERIC;
                handle_cnt = k_spawn_handles.cnt;
        }

        size_t handles_size = handle_cnt * sizeof(struct los_spawn_handle);
        struct los_spawn_handle *k_handles =
            handles_size ? malloc(handles_size) : nullptr;
        if (handles_size && !k_handles)
                return LOS_SPAWN_ERR_NO_MEMORY;

        defer
        {
                free(k_handles);
        };

        if (handles_size &&
            mm_copy_from_user(k_handles,
                              (uintptr_t)k_spawn_handles.handles,
                              handles_size) != handles_size)
                return LOS_SPAWN_ERR_GENERIC;

        struct los_spawn_stdio_red_handle k_stdio_red;
        if (!(void *)stdio_red) {
                k_stdio_red = (struct los_spawn_stdio_red_handle){
                    .in = LOS_HANDLE_INVALID, .out = LOS_HANDLE_INVALID};
        } else {
                if (mm_copy_from_user(&k_stdio_red,
                                      (uintptr_t)stdio_red,
                                      sizeof(k_stdio_red)) !=
                    sizeof(k_stdio_red))
                        return LOS_SPAWN_ERR_GENERIC;
        }

        los_handle_t k_out_handle = LOS_HANDLE_INVALID;

        auto err = spawn_process(k_path,
                                 (size_t)argc,
                                 (const char **)k_argv,
                                 handle_cnt,
                                 k_handles,
                                 k_stdio_red.in,
                                 k_stdio_red.out,
                                 &k_out_handle);
        if (err)
                return err;

        if (mm_copy_to_user((uintptr_t)out_handle,
                            &k_out_handle,
                            sizeof(k_out_handle)) != sizeof(k_out_handle))
                return LOS_SPAWN_ERR_GENERIC;

        return err;
}

static uint32_t _handle_query(uint32_t handle, uint32_t out_info,
                              [[maybe_unused]] uint32_t arg3,
                              [[maybe_unused]] uint32_t arg4,
                              [[maybe_unused]] uint32_t arg5,
                              [[maybe_unused]] uint32_t arg6)
{
        if (!(void *)out_info)
                return LOS_HANDLE_ERR_INVALID_ARG;

        auto current = sched_get_current();

        struct los_handle_info k_out_info;

        auto err = handle_query(
            current->handle_table, (los_handle_t)handle, &k_out_info);
        if (err)
                return err;

        if (mm_copy_to_user((uintptr_t)out_info,
                            &k_out_info,
                            sizeof(k_out_info)) != sizeof(k_out_info))
                return LOS_HANDLE_ERR_GENERIC;

        return err;
}

static uint32_t _handle_close(uint32_t handle, [[maybe_unused]] uint32_t arg2,
                              [[maybe_unused]] uint32_t arg3,
                              [[maybe_unused]] uint32_t arg4,
                              [[maybe_unused]] uint32_t arg5,
                              [[maybe_unused]] uint32_t arg6)
{
        auto current = sched_get_current();
        return handle_close(current->handle_table, handle);
}

static uint32_t _file_seek(uint32_t handle, uint32_t offset, uint32_t origin,
                           [[maybe_unused]] uint32_t arg4,
                           [[maybe_unused]] uint32_t arg5,
                           [[maybe_unused]] uint32_t arg6)
{
        return file_seek(
            (los_handle_t)handle, (long)offset, (enum stdio_seek_origin)origin);
}

static uint32_t (*syscall_funcs[])(uint32_t arg1, uint32_t arg2, uint32_t arg3,
                                   uint32_t arg4, uint32_t arg5,
                                   uint32_t arg6) = {
    [LOS_SYS_WRITE_CHAR]   = _write_char,
    [LOS_SYS_READ_CHAR]    = _read_char,
    [LOS_SYS_ALLOC_PAGES]  = _alloc,
    [LOS_SYS_SLEEP]        = _sleep,
    [LOS_SYS_YIELD]        = _yield,
    [LOS_SYS_EXIT]         = _exit,
    [LOS_SYS_FILE_OPEN]    = _file_open,
    [LOS_SYS_FILE_REMOVE]  = _file_remove,
    [LOS_SYS_FILE_READ]    = _file_read,
    [LOS_SYS_FILE_WRITE]   = _file_write,
    [LOS_SYS_FILE_SEEK]    = _file_seek,
    [LOS_SYS_SPAWN]        = _spawn,
    [LOS_SYS_HANDLE_QUERY] = _handle_query,
    [LOS_SYS_HANDLE_CLOSE] = _handle_close,
    [LOS_SYS_DIR_OPEN]     = _dir_open,
    [LOS_SYS_DIR_READ]     = _dir_read,
    [LOS_SYS_DIR_REMOVE]   = _dir_remove,
    [LOS_SYS_DIR_CREATE]   = _dir_create,
};

static void interrupt_irq_128(struct interrupt_stack_frame *frame)
{
        interrupt_enable();
        sched_arch_save_frame(frame);
        if (frame->eax >= sizeof(syscall_funcs) / sizeof(*syscall_funcs) ||
            !syscall_funcs[frame->eax])
                return;

        frame->eax = syscall_funcs[frame->eax](frame->ebx,
                                               frame->ecx,
                                               frame->edx,
                                               frame->esi,
                                               frame->edi,
                                               frame->ebp);
}

void syscall_init(void)
{
        idt_update_entry(128,
                         offsetof(struct gdt, kernel_mode_code),
                         IDT_INTERRUPT_32,
                         3,
                         1);
        interrupt_set_handler(128, interrupt_irq_128);
}
