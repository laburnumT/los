#include <los/handle.h>
#include <los/syscall.h>

enum los_handle_err c_los_handle_query(los_handle_t handle,
                                       struct los_handle_info *out_info)
{
        enum los_handle_err ret;
        __asm__("int 0x80\n"
                : "=a"(ret)
                : "a"(LOS_SYS_HANDLE_QUERY), "b"(handle), "c"(out_info)
                : "memory");
        return ret;
}

enum los_handle_err c_los_handle_close(los_handle_t handle)
{
        enum los_handle_err ret;
        __asm__("int 0x80\n"
                : "=a"(ret)
                : "a"(LOS_SYS_HANDLE_CLOSE), "b"(handle)
                :);
        return ret;
}
