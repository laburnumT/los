#ifndef LOS_LIB_ARCH_I386_SYSCALL_H
#define LOS_LIB_ARCH_I386_SYSCALL_H

#include <stdint.h>

enum : uint32_t {
        LOS_SYS_WRITE_CHAR = 0,
        LOS_SYS_READ_CHAR,
        LOS_SYS_ALLOC_PAGES,
        LOS_SYS_SLEEP,
        LOS_SYS_YIELD,
        LOS_SYS_EXIT,
        LOS_SYS_FILE_OPEN,
        LOS_SYS_FILE_READ,
        LOS_SYS_SPAWN,
        LOS_SYS_FILE_WRITE,
        LOS_SYS_HANDLE_QUERY,
        LOS_SYS_HANDLE_CLOSE,
        LOS_SYS_DIR_OPEN,
        LOS_SYS_DIR_READ,
        LOS_SYS_FILE_REMOVE,
        LOS_SYS_DIR_REMOVE,
        LOS_SYS_FILE_SEEK,
        LOS_SYS_DIR_CREATE,
};

#endif
