#ifndef LOS_KERNEL_INIT_H
#define LOS_KERNEL_INIT_H

#include <stddef.h>
#include <stdint.h>

struct module {
        enum : uint8_t {
                MOD_BYTES,
                MOD_ROMFS,
                MOD_EXT2,
        } type;
        char *name;
        unsigned char *addr;
        size_t len;
};

struct startup_info {
        struct module *mods;
        char *disk;
        char *cmdline;
};

struct startup_info *init_arch(void *mb_info_loc, uint32_t magic);

void jump_to_userspace(unsigned char *exec, size_t stack_size);

#endif
