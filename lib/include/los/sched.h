#ifndef LOS_LIB_SCHED_H
#define LOS_LIB_SCHED_H

enum los_sched_error {
        LOS_SCHED_OK,
        LOS_SCHED_UNDEFINED,
};

enum los_sched_error los_yield(void);

#endif
