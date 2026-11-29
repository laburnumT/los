#ifndef LOS_LIB_ARCH_I386_SYSCALL_H
#define LOS_LIB_ARCH_I386_SYSCALL_H

#include <stdint.h>

enum : uint32_t {
        LOS_SYS_WRITE_CHAR = 0,
        LOS_SYS_READ_CHAR,
        LOS_SYS_ALLOC_PAGES,
        LOS_SYS_SLEEP,
        LOS_SYS_SCHED_YIELD,
        LOS_SYS_EXIT,
};

#endif
