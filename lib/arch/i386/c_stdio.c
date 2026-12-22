#include <stddef.h>
#include <stdio.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/syscall.h>

__attribute__((weak)) int c_putchar(int c)
{
        __asm__("int 0x80\n" : "=a"(c) : "a"(LOS_SYS_WRITE_CHAR), "b"(c) :);
        return c;
}

__attribute__((weak)) int c_vga_source(void)
{
        int c;
        __asm__("int 0x80\n" : "=a"(c) : "a"(LOS_SYS_READ_CHAR) :);
        return c;
}

__attribute__((weak)) int c_vga_sink(int c)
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

__attribute__((weak)) enum los_fs_err c_fopen(const char *restrict filename,
                                              enum los_fs_mode mode,
                                              los_handle_t *out_handle)
{
        enum los_fs_err err;
        __asm__(
            "int 0x80\n"
            : "=a"(err)
            : "a"(LOS_SYS_FILE_OPEN), "b"(filename), "c"(mode), "d"(out_handle)
            : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_file_remove(const char *restrict path)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_FILE_REMOVE), "b"(path)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_fread(void *restrict ptr, size_t size,
                                              los_handle_t handle,
                                              size_t *bytes_read)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_FILE_READ),
                  "b"(handle),
                  "c"(ptr),
                  "d"(size),
                  "S"(bytes_read)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_fwrite(const void *restrict ptr,
                                               size_t size, los_handle_t handle,
                                               size_t *bytes_written)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_FILE_WRITE),
                  "b"(handle),
                  "c"(ptr),
                  "d"(size),
                  "S"(bytes_written)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_fseek(los_handle_t handle, long offset,
                                              enum stdio_seek_origin origin)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_FILE_SEEK), "b"(handle), "c"(offset), "d"(origin)
                :);
        return err;
}

__attribute__((weak)) enum los_fs_err c_dir_open(const char *restrict path,
                                                 enum los_fs_mode mode,
                                                 los_handle_t *out_handle)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_DIR_OPEN), "b"(path), "c"(mode), "d"(out_handle)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_dir_create(const char *restrict path,
                                                   los_handle_t *out_handle)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_DIR_CREATE), "b"(path), "c"(out_handle)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err c_dir_remove(const char *restrict path)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_DIR_REMOVE), "b"(path)
                : "memory");
        return err;
}

__attribute__((weak)) enum los_fs_err
c_dir_read(los_handle_t handle, struct los_dir_entry *entry, size_t n)
{
        enum los_fs_err err;
        __asm__("int 0x80\n"
                : "=a"(err)
                : "a"(LOS_SYS_DIR_READ), "b"(handle), "c"(entry), "d"(n)
                : "memory");
        return err;
}
