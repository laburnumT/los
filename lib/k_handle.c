#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/handle.h>

enum los_handle_err k_los_handle_query(los_handle_t handle,
                                       struct los_handle_info *out_info)
{
        auto current = sched_get_current();
        return handle_query(current->handle_table, handle, out_info);
}

enum los_handle_err k_los_handle_close(los_handle_t handle)
{
        auto current = sched_get_current();
        return handle_close(current->handle_table, handle);
}
