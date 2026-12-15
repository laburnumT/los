#include <stdio.h>

#include <kernel/panic.h>

[[noreturn]] void k_exit(int status)
{
        (void)status;
        puts("Cannot call exit from kernel space");
        panic();
}
