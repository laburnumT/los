#ifndef LOS_KERNEL_SCHED_H
#define LOS_KERNEL_SCHED_H

#include <libelf.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#include <kernel/fs/vfs.h>
#include <kernel/handle.h>

#include <los/handle.h>
#include <los/sched.h>
#include <los/spawn.h>

enum {
        SCHED_TIME_SLICE = 50,
};

extern volatile uint8_t SCHED_DO_RESCHED;

struct sched_wait_queue {
        struct los_process **queue;
};

struct los_process {
        size_t pid;
        char *name;
        void *context;
        unsigned char *kernel_stack_bottom;
        unsigned char *kernel_stack_top;
        size_t user_stack_size;
        struct libelf_state *state;
        enum : uint8_t {
                LOS_P_RUNNING,
                LOS_P_IDLE,
                LOS_P_NEW,
                LOS_P_DEAD,
                LOS_P_WAITING,
        } status;
        uint8_t can_preempt;
        enum los_sched_exit_reason exit_reason;
        uint8_t is_kernel_task;
        uint32_t exit_status;
        struct vfs_node *cwd;
        struct los_handle_table *handle_table;
        atomic_size_t ref_cnt;
};

void sched_init(void);

struct los_process *sched_get_current(void);
struct los_process *
sched_create_process(const char *name, size_t argc, const char **argv,
                     struct libelf_state *state, size_t user_stack_size,
                     uint8_t can_preempt, struct vfs_node *cwd,
                     size_t handle_cnt,
                     const struct los_spawn_handle *parent_handles,
                     los_handle_t stdio_in, los_handle_t stdio_out);
void sched_add_process(struct los_process *process);
void sched_remove_process(enum los_sched_exit_reason reason, int status);
void schedule(void);

void sched_arch_init_kernel(struct los_process *process, void (*func)(void));
void sched_arch_init_process(struct los_process *process,
                             size_t user_stack_size, size_t argc,
                             const char **argv, los_handle_t stdio_in,
                             los_handle_t stdio_out);
void sched_arch_switch_context(struct los_process *prev,
                               struct los_process *next);
void sched_arch_free_process(struct los_process *process);

struct los_process *sched_proc_ref(struct los_process *proc);
void sched_proc_unref(struct los_process *proc);

void idle_func(void);
void reaper_func(void);

void reap_processes(void);

void sched_wait_queue_push(struct sched_wait_queue *wq,
                           struct los_process *proc);
void sched_wait_queue_wake_one(struct sched_wait_queue *wq);

#endif
