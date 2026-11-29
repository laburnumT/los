#include <sched.h>
#include <los/syscall.h>

enum sched_error sched_yield(void)
{
        __asm__("int 0x80\n" ::"a"(LOS_SYS_SCHED_YIELD) :);
        return SCHED_OK;
}
