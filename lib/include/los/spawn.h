#ifndef LOS_LIB_SPAWN_H
#define LOS_LIB_SPAWN_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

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

struct los_spawn_handles {
        size_t cnt;
        struct los_spawn_handle {
                los_handle_t handle;
                uint32_t rights;
        } *handles;
};

struct los_spawn_stdio_red_file {
        FILE *in, *out;
};

struct los_spawn_stdio_red_handle {
        los_handle_t in, out;
};

enum los_spawn_err los_spawn(const char *path, size_t argc, const char **argv,
                             const struct los_spawn_handles *handles,
                             const struct los_spawn_stdio_red_file *stdio_red,
                             los_handle_t *out_handle);

#endif
