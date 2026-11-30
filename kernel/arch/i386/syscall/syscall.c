#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <kernel/fs/file.h>
#include <kernel/handle.h>
#include <kernel/interrupt.h>
#include <kernel/mm.h>
#include <kernel/sched.h>
#include <kernel/spawn.h>
#include <kernel/syscall.h>
#include <kernel/timer.h>

#include <los/file.h>
#include <los/handle.h>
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

static uint32_t _read_from_file(uint32_t handle, uint32_t buff, uint32_t count,
                                uint32_t bytes_read,
                                [[maybe_unused]] uint32_t arg5,
                                [[maybe_unused]] uint32_t arg6)
{
        return file_read(
            (los_handle_t)handle, (void *)buff, count, (size_t *)bytes_read);
}

static uint32_t _alloc(uint32_t cnt, uint32_t attributes,
                       [[maybe_unused]] uint32_t arg3,
                       [[maybe_unused]] uint32_t arg4,
                       [[maybe_unused]] uint32_t arg5,
                       [[maybe_unused]] uint32_t arg6)
{
        return (uint32_t)mm_alloc_pages(cnt, attributes);
}

static uint32_t _sleep(uint32_t millis, [[maybe_unused]] uint32_t arg2,
                       [[maybe_unused]] uint32_t arg3,
                       [[maybe_unused]] uint32_t arg4,
                       [[maybe_unused]] uint32_t arg5,
                       [[maybe_unused]] uint32_t arg6)
{
        timer_sleep(millis);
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
        sched_remove_process((int)status);
        return 0;
}

static uint32_t _file_open(uint32_t path, uint32_t flags, uint32_t handle,
                           [[maybe_unused]] uint32_t arg4,
                           [[maybe_unused]] uint32_t arg5,
                           [[maybe_unused]] uint32_t arg6)
{
        file_open((const char *)(uintptr_t)path,
                  (enum los_file_rights)flags,
                  (los_handle_t *)(uintptr_t)handle);
        return 0;
}

static uint32_t _spawn(uint32_t path, uint32_t argc, uint32_t argv,
                       uint32_t handle_cnt, uint32_t handles,
                       uint32_t out_handle)
{
        return spawn_process((const char *)path,
                             (int)argc,
                             (const char **)argv,
                             (size_t)handle_cnt,
                             (const los_handle_t *)handles,
                             (los_handle_t *)out_handle);
}

static uint32_t _handle_query(uint32_t handle, uint32_t out_info,
                              [[maybe_unused]] uint32_t arg3,
                              [[maybe_unused]] uint32_t arg4,
                              [[maybe_unused]] uint32_t arg5,
                              [[maybe_unused]] uint32_t arg6)
{
        auto current = sched_get_current();
        return handle_query(current->handle_table,
                            (los_handle_t)handle,
                            (struct los_handle_info *)out_info);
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

static uint32_t (*syscall_funcs[])(uint32_t arg1, uint32_t arg2, uint32_t arg3,
                                   uint32_t arg4, uint32_t arg5,
                                   uint32_t arg6) = {
    [LOS_SYS_WRITE_CHAR]     = _write_char,
    [LOS_SYS_READ_CHAR]      = _read_char,
    [LOS_SYS_ALLOC_PAGES]    = _alloc,
    [LOS_SYS_SLEEP]          = _sleep,
    [LOS_SYS_YIELD]          = _yield,
    [LOS_SYS_EXIT]           = _exit,
    [LOS_SYS_FILE_OPEN]      = _file_open,
    [LOS_SYS_READ_FROM_FILE] = _read_from_file,
    [LOS_SYS_SPAWN]          = _spawn,
    [LOS_SYS_HANDLE_QUERY]   = _handle_query,
    [LOS_SYS_HANDLE_CLOSE]   = _handle_close,
};

static void interrupt_irq_128(struct interrupt_stack_frame *frame)
{
        interrupt_enable();
        sched_arch_save_frame(frame);
        if (frame->eax >= sizeof(syscall_funcs) / sizeof(*syscall_funcs))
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
