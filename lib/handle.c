#include <_helper.h>
#include <stddef.h>

#include <los/handle.h>

enum los_handle_err c_los_handle_query(los_handle_t handle,
                                       struct los_handle_info *out_info);
enum los_handle_err k_los_handle_query(los_handle_t handle,
                                       struct los_handle_info *out_info);
enum los_handle_err c_los_handle_close(los_handle_t handle);
enum los_handle_err k_los_handle_close(los_handle_t handle);

enum los_handle_err los_handle_query(los_handle_t handle,
                                     struct los_handle_info *out_info)
{
        if (__is_defined(__is_libc))
                return c_los_handle_query(handle, out_info);
        if (__is_defined(__is_libk))
                return k_los_handle_query(handle, out_info);
        unreachable();
}

enum los_handle_err los_handle_close(los_handle_t handle)
{
        if (__is_defined(__is_libc))
                return c_los_handle_close(handle);
        if (__is_defined(__is_libk))
                return k_los_handle_close(handle);
        unreachable();
}
