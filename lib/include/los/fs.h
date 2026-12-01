#ifndef LOS_LIB_FS_H
#define LOS_LIB_FS_H

#include <stdint.h>

enum los_fs_err {
        LOS_FS_ERR_OK = 0,
        LOS_FS_ERR_GENERIC,
        LOS_FS_ERR_INVALID_ARG,
        LOS_FS_ERR_NO_MEMORY,
        LOS_FS_ERR_RIGHTS,
        LOS_FS_ERR_TYPE,
        LOS_FS_ERR_NOT_FOUND,
};

enum los_fs_filetype : uint8_t {
        LOS_FS_FT_FILE,
        LOS_FS_FT_DIR,
        LOS_FS_FT_HARD_LINK,
        LOS_FS_FT_SYM_LINK,
};

enum los_fs_rights : uint32_t {
        LOS_FS_RIGHT_READ = 0x1 << 0,
};

struct los_dir_entry {
        enum los_fs_filetype type;
        char *name;
};

#endif
