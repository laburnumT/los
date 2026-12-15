#include <mm/mm.h>
#include <stddef.h>

#include <los/syscall.h>

__attribute__((weak)) void *c_mm_alloc_pages(size_t cnt, enum mm_gp attributes)
{
        void *ret = nullptr;
        __asm__ volatile("int 0x80\n"
                         : "=a"(ret)
                         : "a"(LOS_SYS_ALLOC_PAGES), "b"(cnt), "c"(attributes)
                         : "memory");
        return ret;
}
