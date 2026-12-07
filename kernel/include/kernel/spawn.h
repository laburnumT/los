#ifndef LOS_KERNEL_SPAWN_H
#define LOS_KERNEL_SPAWN_H

#include <stddef.h>

#include <los/handle.h>
#include <los/spawn.h>

enum los_spawn_err spawn_process(const char *path, size_t argc,
                                 const char **argv, size_t handle_cnt,
                                 const los_handle_t *handles,
                                 los_handle_t *ret);

#endif
