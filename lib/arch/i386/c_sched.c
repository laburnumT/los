#include <los/sched.h>
#include <los/syscall.h>

enum los_sched_error los_yield(void)
{
        __asm__("int 0x80\n" ::"a"(LOS_SYS_YIELD) :);
        return LOS_SCHED_OK;
}
