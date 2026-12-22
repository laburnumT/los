#include <stddef.h>
#include <stdio.h>

#include <kernel/fs/dir.h>
#include <kernel/fs/file.h>

#include <los/fs.h>
#include <los/handle.h>

enum los_fs_err k_fseek(los_handle_t handle, long offset,
                        enum stdio_seek_origin origin)
{
        return file_seek(handle, offset, origin);
}

enum los_fs_err k_fopen(const char *restrict filename, enum los_fs_mode mode,
                        los_handle_t *out_handle)
{
        return file_open(filename, mode, out_handle);
}

enum los_fs_err k_file_remove(const char *restrict path)
{
        return file_remove(path);
}

enum los_fs_err k_fread(void *restrict ptr, size_t size, los_handle_t handle,
                        size_t *bytes_read)
{
        return file_read(handle, ptr, size, bytes_read);
}

enum los_fs_err k_fwrite(const void *restrict ptr, size_t size,
                         los_handle_t handle, size_t *bytes_read)
{
        return file_write(handle, ptr, size, bytes_read);
}

enum los_fs_err k_dir_open(const char *restrict path, enum los_fs_mode mode,
                           los_handle_t *out_handle)
{
        return dir_open(path, mode, out_handle);
}

enum los_fs_err k_dir_create(const char *restrict path,
                             los_handle_t *out_handle)
{
        return dir_create(path, out_handle);
}

enum los_fs_err k_dir_remove(const char *restrict path)
{
        return dir_remove(path);
}

enum los_fs_err k_dir_read(los_handle_t handle, struct los_dir_entry *entry)
{
        return dir_read(handle, entry);
}
