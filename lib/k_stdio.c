#include <stdint.h>

#include <kernel/fs/file.h>

#include <los/file.h>
#include <los/handle.h>

los_handle_t k_fopen(const char *restrict filename, enum los_file_rights rights)
{
        los_handle_t h;
        file_open(filename, rights, &h);
        return h;
}
