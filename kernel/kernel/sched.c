#include <_dynqueue.h>
#include <libelf.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/spawn.h>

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
        static size_t pid_cnt           = 1;
        struct los_process *new_process = malloc(sizeof(*new_process));
        *new_process                    = (struct los_process){0};
        new_process->pid                = pid_cnt++;
        new_process->name               = strdup(name);
        new_process->can_preempt        = can_preempt;
        new_process->state              = malloc(sizeof(*new_process->state));
        *new_process->state             = *state;
        new_process->status             = LOS_P_NEW;
        atomic_init(&new_process->ref_cnt, 1);

        if (cwd)
                vfs_node_ref(cwd);
        new_process->cwd = cwd;

        auto ht = handle_table_create();
        if (!ht) {
                free(new_process->name);
                free(new_process);
                vfs_node_unref(cwd);
                return nullptr;
        }

        auto parent = sched_get_current();
        if (handle_cnt) {
                if (!parent_handles || !parent || !parent->handle_table) {
                        handle_table_free(ht);
                        free(new_process->name);
                        free(new_process);
                        vfs_node_unref(cwd);
                        return nullptr;
                }
                for (size_t i = 0; i < handle_cnt; ++i) {
                        auto err = handle_inherit(ht,
                                                  parent->handle_table,
                                                  parent_handles[i].handle,
                                                  parent_handles[i].rights,
                                                  nullptr);
                        if (err) {
                                handle_table_free(ht);
                                free(new_process->name);
                                free(new_process);
                                vfs_node_unref(cwd);
                                return nullptr;
                        }
                }
        }
        los_handle_t c_stdio_in  = LOS_HANDLE_INVALID;
        los_handle_t c_stdio_out = LOS_HANDLE_INVALID;
        if (stdio_in != LOS_HANDLE_INVALID) {
                auto err = handle_inherit(ht,
                                          parent->handle_table,
                                          stdio_in,
                                          LOS_FS_MODE_READ,
                                          &c_stdio_in);
                if (err) {
                        handle_table_free(ht);
                        free(new_process->name);
                        free(new_process);
                        vfs_node_unref(cwd);
                        return nullptr;
                }
        }
        if (stdio_out != LOS_HANDLE_INVALID) {
                auto err = handle_inherit(ht,
                                          parent->handle_table,
                                          stdio_out,
                                          LOS_FS_MODE_WRITE,
                                          &c_stdio_out);
                if (err) {
                        handle_table_free(ht);
                        free(new_process->name);
                        free(new_process);
                        vfs_node_unref(cwd);
                        return nullptr;
                }
        }

        new_process->handle_table = ht;

        sched_arch_init_process(
            new_process, user_stack_size, argc, argv, c_stdio_in, c_stdio_out);

        return new_process;
}

void sched_add_process(struct los_process *process)
{
        if (!process)
                return;
        process->status = LOS_P_RUNNING;
        sched_proc_ref(process);
        pqueue = los_queue_push(pqueue, process);
}

static void reap_processes(void)
{
        for (; los_queue_size(pdead);) {
                auto process = los_queue_pop(pdead);
                sched_proc_unref(process);
        }
}

void sched_remove_process(int status)
{
        auto process          = pcurrent;
        process->status       = LOS_P_DEAD;
        pcurrent->exit_status = status;
        pdead                 = los_queue_push(pdead, process);
        pcurrent              = nullptr;
        schedule();
}

void schedule(void)
{
        if (!pcurrent && !los_queue_size(pqueue)) {
                pcurrent = pidle;
                sched_arch_switch_context(pidle);
        }

        if (pcurrent)
                reap_processes();

        if (!los_queue_size(pqueue))
                return;
        if (pcurrent && !pcurrent->can_preempt)
                return;
        auto process = los_queue_pop(pqueue);
        if (process->status == LOS_P_DEAD) {
                sched_proc_unref(process);
                return;
        }
        if (pcurrent && pcurrent != pidle)
                pqueue = los_queue_push(pqueue, pcurrent);

        pcurrent = process;

        sched_arch_switch_context(pcurrent);
}

void sched_init(void)
{
        pidle              = malloc(sizeof(*pidle));
        *pidle             = (struct los_process){0};
        pidle->pid         = 0;
        pidle->name        = strdup("idle");
        pidle->can_preempt = 1;
        pidle->state       = nullptr;
        atomic_init(&pidle->ref_cnt, 1);

        sched_arch_init_idle(pidle);

        pidle->status = LOS_P_IDLE;
}
