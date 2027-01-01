#include <_dynqueue.h>
#include <libelf.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/interrupt.h>
#include <kernel/panic.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/sched.h>
#include <los/spawn.h>

volatile uint8_t SCHED_DO_RESCHED = 0;

static struct los_process **pqueue  = nullptr;
static struct los_process **pdead   = nullptr;
static struct los_process *pcurrent = nullptr;
static struct los_process *pidle    = nullptr;

struct los_process *sched_get_current(void)
{
        return pcurrent;
}

struct los_process *sched_proc_ref(struct los_process *proc)
{
        if (!proc)
                return nullptr;
        atomic_fetch_add(&proc->ref_cnt, 1);
        return proc;
}

static void proc_teardown_resources(struct los_process *proc)
{
        if (!proc)
                return;

        if (proc->cwd) {
                vfs_node_unref(proc->cwd);
                proc->cwd = nullptr;
        }
}

static void proc_destroy(struct los_process *proc)
{
        if (!proc)
                return;

        sched_arch_free_process(proc);
        handle_table_free(proc->handle_table);
        free(proc->name);
        free(proc->state);
        free(proc);
}

void sched_wait_queue_push(struct sched_wait_queue *wq,
                           struct los_process *proc)
{
        if (!wq || !proc)
                return;
        proc->status = LOS_P_WAITING;
        wq->queue    = los_queue_push(wq->queue, proc);
}

void sched_wait_queue_wake_one(struct sched_wait_queue *wq)
{
        if (!wq || !los_queue_size(wq->queue))
                return;
        auto proc    = los_queue_pop(wq->queue);
        proc->status = LOS_P_RUNNING;

        uint8_t int_enabled = interrupt_check_enabled();
        interrupt_disable();
        pqueue = los_queue_push(pqueue, proc);
        if (int_enabled)
                interrupt_enable();
}

void reap_processes(void)
{
        for (;;) {
                uint8_t int_enabled = interrupt_check_enabled();
                interrupt_disable();
                if (!los_queue_size(pdead)) {
                        if (int_enabled)
                                interrupt_enable();
                        break;
                }
                auto process = los_queue_pop(pdead);
                if (int_enabled)
                        interrupt_enable();

                sched_proc_unref(process);
        }
}

void sched_proc_unref(struct los_process *proc)
{
        if (!proc)
                return;

        if (atomic_fetch_sub(&proc->ref_cnt, 1) == 1) {
                proc_teardown_resources(proc);
                proc_destroy(proc);
        }
}

struct los_process *
sched_create_process(const char *name, size_t argc, const char **argv,
                     struct libelf_state *state, size_t user_stack_size,
                     uint8_t can_preempt, struct vfs_node *cwd,
                     size_t handle_cnt,
                     const struct los_spawn_handle *parent_handles,
                     los_handle_t stdio_in, los_handle_t stdio_out)
{
        static size_t pid_cnt           = 2;
        struct los_process *new_process = malloc(sizeof(*new_process));
        if (!new_process)
                return nullptr;

        *new_process                = (struct los_process){};
        new_process->pid            = pid_cnt++;
        new_process->can_preempt    = can_preempt;
        new_process->is_kernel_task = 0;
        new_process->name           = strdup(name);
        if (!new_process->name) {
                free(new_process);
                return nullptr;
        }

        new_process->state = malloc(sizeof(*new_process->state));
        if (!new_process->state) {
                free(new_process->name);
                free(new_process);
                return nullptr;
        }

        *new_process->state = *state;
        new_process->status = LOS_P_NEW;
        atomic_init(&new_process->ref_cnt, 1);

        new_process->cwd = vfs_node_ref(cwd);

        auto ht = handle_table_create();
        if (!ht)
                goto cleanup_new_proc;

        auto parent = sched_get_current();
        if (handle_cnt) {
                if (!parent_handles || !parent || !parent->handle_table)
                        goto cleanup_ht;

                for (size_t i = 0; i < handle_cnt; ++i) {
                        auto err = handle_inherit(ht,
                                                  parent->handle_table,
                                                  parent_handles[i].handle,
                                                  parent_handles[i].rights,
                                                  nullptr);
                        if (err)
                                goto cleanup_ht;
                }
        }
        los_handle_t c_stdio_in  = LOS_HANDLE_INVALID;
        los_handle_t c_stdio_out = LOS_HANDLE_INVALID;
        if (stdio_in != LOS_HANDLE_INVALID) {
                if (!parent || !parent->handle_table)
                        goto cleanup_ht;
                auto err = handle_inherit(ht,
                                          parent->handle_table,
                                          stdio_in,
                                          LOS_FS_MODE_READ,
                                          &c_stdio_in);
                if (err)
                        goto cleanup_ht;
        }
        if (stdio_out != LOS_HANDLE_INVALID) {
                if (!parent || !parent->handle_table)
                        goto cleanup_ht;
                auto err = handle_inherit(ht,
                                          parent->handle_table,
                                          stdio_out,
                                          LOS_FS_MODE_WRITE,
                                          &c_stdio_out);
                if (err)
                        goto cleanup_ht;
        }

        new_process->handle_table = ht;

        sched_arch_init_process(
            new_process, user_stack_size, argc, argv, c_stdio_in, c_stdio_out);

        return new_process;

cleanup_ht:
        handle_table_free(ht);
cleanup_new_proc:
        vfs_node_unref(new_process->cwd);
        free(new_process->name);
        free(new_process->state);
        free(new_process);
        return nullptr;
}

void sched_add_process(struct los_process *process)
{
        if (!process)
                return;
        process->status = LOS_P_RUNNING;
        sched_proc_ref(process);

        uint8_t int_enabled = interrupt_check_enabled();
        interrupt_disable();
        pqueue = los_queue_push(pqueue, process);
        if (int_enabled)
                interrupt_enable();
}

void sched_remove_process(enum los_sched_exit_reason reason, int status)
{
        uint8_t int_enabled = interrupt_check_enabled();
        interrupt_disable();
        auto process         = pcurrent;
        process->status      = LOS_P_DEAD;
        process->exit_reason = reason;
        process->exit_status = status;

        pdead    = los_queue_push(pdead, process);
        pcurrent = nullptr;
        if (int_enabled)
                interrupt_enable();

        schedule();
}

void schedule(void)
{
        uint8_t int_enabled = interrupt_check_enabled();
        interrupt_disable();
        defer
        {
                if (int_enabled)
                        interrupt_enable();
        };

        if (!pcurrent && !los_queue_size(pqueue)) {
                pcurrent = pidle;
                sched_arch_switch_context(nullptr, pidle);
                return;
        }

        if (!los_queue_size(pqueue))
                return;
        if (pcurrent && !pcurrent->can_preempt)
                return;
        struct los_process *process = pidle;
        for (; los_queue_size(pqueue);) {
                process = los_queue_pop(pqueue);
                if (process->status == LOS_P_RUNNING ||
                    process->status == LOS_P_NEW)
                        break;
                switch (process->status) {
                case LOS_P_IDLE:
                case LOS_P_WAITING:
                        break;
                case LOS_P_DEAD:
                        if (!los_queue_is_present(pdead, process))
                                pdead = los_queue_push(pdead, process);
                        break;
                case LOS_P_RUNNING:
                case LOS_P_NEW:
                        unreachable();
                }
                process = pidle;
        }

        if (process == pidle && pcurrent)
                return;

        auto prev = pcurrent;
        if (prev && prev != pidle)
                pqueue = los_queue_push(pqueue, prev);

        pcurrent = process;

        sched_arch_switch_context(prev, pcurrent);
}

void sched_init(void)
{
        pidle = malloc(sizeof(*pidle));
        if (!pidle)
                panic();

        *pidle = (struct los_process){
            .pid            = 0,
            .name           = strdup("idle"),
            .can_preempt    = 1,
            .state          = nullptr,
            .is_kernel_task = 1,
            .status         = LOS_P_IDLE,
        };
        if (!pidle->name)
                panic();

        atomic_init(&pidle->ref_cnt, 1);
        sched_arch_init_kernel(pidle, idle_func);

        struct los_process *reaper = malloc(sizeof(*reaper));
        if (!reaper)
                panic();
        *reaper = (struct los_process){
            .pid            = 1,
            .name           = strdup("reaper"),
            .can_preempt    = 1,
            .state          = nullptr,
            .is_kernel_task = 1,
            .status         = LOS_P_NEW,
        };
        if (!reaper->name)
                panic();

        atomic_init(&reaper->ref_cnt, 1);
        sched_arch_init_kernel(reaper, reaper_func);
        sched_add_process(reaper);

        SCHED_DO_RESCHED = 0;
}
