#ifndef LOS_LIB_SCHED_H
#define LOS_LIB_SCHED_H

#include <stdint.h>

enum los_sched_error {
        LOS_SCHED_OK,
        LOS_SCHED_UNDEFINED,
};

enum los_sched_exit_reason : uint8_t {
        LOS_SCHED_EXIT_REASON_NORMAL,
        LOS_SCHED_EXIT_REASON_KERNEL,
};

enum los_sched_error los_yield(void);

#endif
