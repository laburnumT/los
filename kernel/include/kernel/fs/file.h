#ifndef LOS_KERNEL_FS_FILE_H
#define LOS_KERNEL_FS_FILE_H

#include <stddef.h>

#include <los/file.h>
#include <los/handle.h>

struct vfs_node;

enum los_file_err file_open(const char *path, enum los_file_rights rights,
                            los_handle_t *handle);
enum los_file_err file_close(los_handle_t handle);
enum los_file_err file_read(los_handle_t handle, char *buff, size_t count,
                            size_t *bytes_read);

#endif
