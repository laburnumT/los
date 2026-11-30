#include <los/file.h>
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

__attribute__((weak)) enum los_file_err c_fopen(const char *restrict filename,
                                                enum los_file_rights rights,
                                                los_handle_t *out_handle)
{
        enum los_file_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_FILE_OPEN),
                  "b"(filename),
                  "c"(rights),
                  "d"(out_handle)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_file_err c_fread(void *restrict ptr, size_t size,
                                                los_handle_t handle,
                                                size_t *bytes_read)
{
        enum los_file_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_READ_FROM_FILE),
                  "b"(handle),
                  "c"(ptr),
                  "d"(size),
                  "S"(bytes_read)
                : "memory");
        return err;
}
