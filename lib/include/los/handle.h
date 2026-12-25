#ifndef LOS_LIB_HANDLE_H
#define LOS_LIB_HANDLE_H

#include <stddef.h>
#include <stdint.h>

#include <los/sched.h>

typedef size_t los_handle_t;

enum : los_handle_t { LOS_HANDLE_INVALID = 0 };

enum los_handle_type : uint8_t {
        LOS_HANDLE_TYPE_NONE,
        LOS_HANDLE_TYPE_FILE,
        LOS_HANDLE_TYPE_DIR,
        LOS_HANDLE_TYPE_PROC,
};

enum los_handle_err : uint32_t {
        LOS_HANDLE_ERR_OK = 0,
        LOS_HANDLE_ERR_GENERIC,
        LOS_HANDLE_ERR_RIGHTS,
        LOS_HANDLE_ERR_INVALID_HANDLE,
        LOS_HANDLE_ERR_TYPE,
        LOS_HANDLE_ERR_INVALID_ARG,
};

struct los_handle_proc_info {
        size_t pid;
        uint8_t has_exited;
        enum los_sched_exit_reason exit_reason;
        uint32_t exit_status;
};

struct los_handle_info {
        enum los_handle_type type;
        union {
                struct los_handle_proc_info proc_info;
        };
};

enum los_handle_err los_handle_query(los_handle_t handle,
                                     struct los_handle_info *out_info);
enum los_handle_err los_handle_close(los_handle_t handle);

#endif
