#ifndef LOS_KERNEL_FS_FILE_H
#define LOS_KERNEL_FS_FILE_H

#include <stddef.h>

#include <los/fs.h>
#include <los/handle.h>

struct vfs_node;

enum los_fs_err file_open(const char *path, enum los_fs_rights rights,
                          los_handle_t *handle);
enum los_fs_err file_close(los_handle_t handle);
enum los_fs_err file_read(los_handle_t handle, void *buff, size_t count,
                          size_t *bytes_read);
enum los_fs_err file_write(los_handle_t handle, const void *buff, size_t count,
                           size_t *bytes_written);
enum los_fs_err file_remove(const char *path);

#endif
