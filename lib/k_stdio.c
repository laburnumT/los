#include <stddef.h>
#include <types/file.h>

#include <kernel/fs/file.h>

#include <los/fs.h>
#include <los/handle.h>

enum los_fs_err k_fopen(const char *restrict filename,
                        enum los_fs_rights rights, los_handle_t *out_handle)
{
        return file_open(filename, rights, out_handle);
}

enum los_fs_err k_fread(void *restrict ptr, size_t size, los_handle_t handle,
                        size_t *bytes_read)
{
        return file_read(handle, ptr, size, bytes_read);
}
