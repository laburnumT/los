#ifndef LOS_KERNEL_FS_DIR_H
#define LOS_KERNEL_FS_DIR_H

#include <los/fs.h>
#include <los/handle.h>

enum los_fs_err dir_create(const char *path, los_handle_t *handle);
enum los_fs_err dir_open(const char *path, enum los_fs_mode mode,
                         los_handle_t *handle);
enum los_fs_err dir_remove(const char *path);
enum los_fs_err dir_read(los_handle_t handle, struct los_dir_entry *out_entry);

#endif
