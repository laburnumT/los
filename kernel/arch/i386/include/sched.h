#ifndef LOS_KERNEL_ARCH_I386_SCHED_H
#define LOS_KERNEL_ARCH_I386_SCHED_H

#include <stdint.h>

#include "context.h"

struct switch_context {
        uint32_t ebx;
        uint32_t esi;
        uint32_t edi;
        uint32_t ebp;
        uint32_t esp;
        uint32_t eip;
};

struct sched_context {
        struct switch_context sw_con;
        void (*kernel_entry)(void);
        uintptr_t user_eip;
        uintptr_t user_esp;
        uint16_t user_cs;
        uint16_t user_ds;
};

void sched_arch_entry_kernel(void);
void sched_arch_entry_user(void);

#endif
