#ifndef LOS_LIB_FILE_H
#define LOS_LIB_FILE_H

#include <stdint.h>

enum los_file_err {
        LOS_FILE_ERR_OK = 0,
        LOS_FILE_ERR_GENERIC,
        LOS_FILE_ERR_INVALID_ARG,
        LOS_FILE_ERR_NO_MEMORY,
        LOS_FILE_ERR_RIGHTS,
        LOS_FILE_ERR_TYPE,
        LOS_FILE_ERR_NOT_FOUND,
};

enum los_file_rights : uint32_t {
        LOS_FILE_RIGHT_READ = 0x1 << 0,
};

#endif
