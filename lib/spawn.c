#include <stddef.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/spawn.h>

enum los_spawn_err
c_los_spawn(const char *path, size_t argc, const char **argv,
            const struct los_spawn_handles *handles,
            const struct los_spawn_stdio_red_handle *stdio_red,
            los_handle_t *out_handle);

enum los_spawn_err los_spawn(const char *path, size_t argc, const char **argv,
                             const struct los_spawn_handles *handles,
                             const struct los_spawn_stdio_red_file *stdio_red,
                             los_handle_t *out_handle)
{
        return c_los_spawn(path,
                           argc,
                           argv,
                           handles,
                           stdio_red ? &(struct los_spawn_stdio_red_handle){
                               .in  = los_file_get_handle(stdio_red->in),
                               .out = los_file_get_handle(stdio_red->out),
                           } : nullptr,
                           out_handle);
}
