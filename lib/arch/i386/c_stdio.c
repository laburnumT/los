#include <los/syscall.h>

__attribute__((weak)) int c_putchar(int c)
{
        __asm__("int 0x80\n" : "=a"(c) : "a"(LOS_SYS_WRITE_CHAR), "b"(c) :);
        return c;
}

__attribute__((weak)) int c_getchar(void)
{
        int c;
        __asm__("int 0x80\n" : "=a"(c) : "a"(LOS_SYS_READ_CHAR) :);
        return c;
}
