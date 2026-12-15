#ifndef LOS_LIB_SPAWN_H
#define LOS_LIB_SPAWN_H

#include <stddef.h>
#include <stdint.h>

#include <los/handle.h>

enum los_spawn_err : uint32_t {
        LOS_SPAWN_ERR_OK,
        LOS_SPAWN_ERR_GENERIC,
        LOS_SPAWN_ERR_NO_MEMORY,
        LOS_SPAWN_ERR_EXEC_FILE,
        LOS_SPAWN_ERR_PROCESS,
        LOS_SPAWN_ERR_NOT_FOUND,
        LOS_SPAWN_ERR_INVALID_ARG,
        LOS_SPAWN_ERR_PERM,
};

enum los_spawn_err los_spawn(const char *path, size_t argc, const char **argv,
                             size_t handle_cnt, const los_handle_t *handles,
                             los_handle_t *out_handle);

#endif
