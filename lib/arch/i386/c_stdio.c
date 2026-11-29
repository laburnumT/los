#include <stdint.h>

#include <los/handle.h>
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

// TODO(laburnumT): Return error
__attribute__((weak)) los_handle_t c_fopen(const char *restrict filename,
                                       uint32_t rights)
{
        los_handle_t ret = LOS_INVALID_HANDLE;
        __asm__("int 0x80\n"
                :
                : "a"(LOS_SYS_FILE_OPEN), "b"(filename), "c"(rights), "d"(&ret)
                : "memory");
        return ret;
}
