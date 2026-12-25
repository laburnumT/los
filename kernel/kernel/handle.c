#include <stdint.h>
#include <stdlib.h>

#include <kernel/fs/vfs.h>
#include <kernel/handle.h>
#include <kernel/sched.h>

#include <los/handle.h>

struct los_handle_table {
        size_t size, cnt;
        struct los_kernel_handle *handles;
};

static void handle_ref(struct los_kernel_handle *handle)
{
        if (!handle)
                return;

        switch (handle->type) {
        case LOS_HANDLE_TYPE_NONE:
                break;
        case LOS_HANDLE_TYPE_FILE:
                vfs_file_ref(handle->object);
                break;
        case LOS_HANDLE_TYPE_DIR:
                vfs_dir_ref(handle->object);
                break;
        case LOS_HANDLE_TYPE_PROC:
                sched_proc_ref(handle->object);
                break;
        }
}

static void handle_unref(struct los_kernel_handle *handle)
{
        if (!handle)
                return;

        switch (handle->type) {
        case LOS_HANDLE_TYPE_NONE:
                break;
        case LOS_HANDLE_TYPE_FILE:
                vfs_file_unref(handle->object);
                break;
        case LOS_HANDLE_TYPE_DIR:
                vfs_dir_unref(handle->object);
                break;
        case LOS_HANDLE_TYPE_PROC:
                sched_proc_unref(handle->object);
                break;
        }
}

static enum los_handle_err
handle_query_internal(const struct los_kernel_handle *h,
                      struct los_handle_info *info)
{
        *info = (struct los_handle_info){};
        switch (h->type) {
        case LOS_HANDLE_TYPE_NONE:
                return LOS_HANDLE_ERR_INVALID_HANDLE;
        case LOS_HANDLE_TYPE_FILE:
        case LOS_HANDLE_TYPE_DIR:
                return LOS_HANDLE_ERR_TYPE;
        case LOS_HANDLE_TYPE_PROC:
                struct los_process *proc = h->object;
                info->type               = LOS_HANDLE_TYPE_PROC;
                info->proc_info          = (struct los_handle_proc_info){
                             .pid        = proc->pid,
                             .has_exited = proc->status == LOS_P_DEAD,
                };
                if (info->proc_info.has_exited) {
                        info->proc_info.exit_status = proc->exit_status;
                        info->proc_info.exit_reason = proc->exit_reason;
                }
                return LOS_HANDLE_ERR_OK;
        }
        return LOS_HANDLE_ERR_INVALID_HANDLE;
}

static void handle_slot_clear(struct los_kernel_handle *handle)
{
        if (!handle || handle->type == LOS_HANDLE_TYPE_NONE)
                return;

        handle_unref(handle);

        *handle = (struct los_kernel_handle){
            .type   = LOS_HANDLE_TYPE_NONE,
            .rights = 0,
            .object = nullptr,
        };
}

static uint8_t handle_table_resize(struct los_handle_table *table)
{
        size_t new_size = table->size * 2;
        struct los_kernel_handle *new_handles =
            realloc(table->handles, new_size * sizeof(*new_handles));
        if (!new_handles)
                return 0;
        for (size_t i = table->size; i < new_size; ++i) {
                new_handles[i] = (struct los_kernel_handle){
                    .type   = LOS_HANDLE_TYPE_NONE,
                    .rights = 0,
                    .object = nullptr,
                };
        }
        table->handles = new_handles;
        table->size    = new_size;
        return 1;
}

static struct los_kernel_handle *
handle_get_internal(const struct los_handle_table *table, los_handle_t handle)
{
        if (!table || handle == LOS_HANDLE_INVALID)
                return nullptr;

        size_t idx = (size_t)handle - 1;
        if (idx >= table->size)
                return nullptr;

        struct los_kernel_handle *h = table->handles + idx;
        if (h->type == LOS_HANDLE_TYPE_NONE)
                return nullptr;

        return h;
}

enum los_handle_err handle_get(const struct los_handle_table *table,
                               los_handle_t handle, enum los_handle_type type,
                               uint32_t rights, void **ret)
{
        if (!table || !ret)
                return LOS_HANDLE_ERR_GENERIC;

        if (handle == LOS_HANDLE_INVALID)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        size_t idx = (size_t)handle - 1;
        if (idx >= table->size)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        const struct los_kernel_handle *h = table->handles + idx;
        if (h->type == LOS_HANDLE_TYPE_NONE)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        if (h->type != type)
                return LOS_HANDLE_ERR_TYPE;

        if ((h->rights & rights) != rights)
                return LOS_HANDLE_ERR_RIGHTS;

        *ret = h->object;

        return LOS_HANDLE_ERR_OK;
}

enum los_handle_err handle_close(struct los_handle_table *table,
                                 los_handle_t handle)
{
        if (!table)
                return LOS_HANDLE_ERR_GENERIC;

        if (handle == LOS_HANDLE_INVALID)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        size_t idx = (size_t)handle - 1;
        if (idx >= table->size)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        auto h = table->handles + idx;
        if (h->type == LOS_HANDLE_TYPE_NONE)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        handle_slot_clear(h);
        --table->cnt;
        return LOS_HANDLE_ERR_OK;
}

enum los_handle_err handle_inherit(struct los_handle_table *child_table,
                                   const struct los_handle_table *parent_table,
                                   los_handle_t handle, uint32_t req_rights,
                                   los_handle_t *ret)
{
        if (!child_table || !parent_table)
                return LOS_HANDLE_ERR_GENERIC;

        struct los_kernel_handle *p_handle =
            handle_get_internal(parent_table, handle);
        if (!p_handle)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        if ((p_handle->rights & req_rights) != req_rights)
                return LOS_HANDLE_ERR_RIGHTS;

        auto c_handle = handle_create(
            child_table, p_handle->type, req_rights, p_handle->object);
        if (ret)
                *ret = c_handle;

        if (c_handle == LOS_HANDLE_INVALID)
                return LOS_HANDLE_ERR_GENERIC;

        return LOS_HANDLE_ERR_OK;
}

los_handle_t handle_create(struct los_handle_table *table,
                           enum los_handle_type type, uint32_t rights,
                           void *object)
{
        if (!table || type == LOS_HANDLE_TYPE_NONE || !object)
                return LOS_HANDLE_INVALID;

        if (table->cnt >= table->size && !handle_table_resize(table))
                return LOS_HANDLE_INVALID;

        for (size_t i = 0; i < table->size; ++i) {
                auto h = table->handles + i;
                if (h->type != LOS_HANDLE_TYPE_NONE)
                        continue;
                *h = (struct los_kernel_handle){
                    .type   = type,
                    .rights = rights,
                    .object = object,
                };
                ++table->cnt;
                handle_ref(h);
                return (los_handle_t)(i + 1);
        }

        return LOS_HANDLE_INVALID;
}

enum los_handle_err handle_query(const struct los_handle_table *table,
                                 los_handle_t handle,
                                 struct los_handle_info *out_info)
{
        if (!table || !out_info)
                return LOS_HANDLE_ERR_INVALID_ARG;

        if (handle == LOS_HANDLE_INVALID)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        auto h = handle_get_internal(table, handle);
        if (!h)
                return LOS_HANDLE_ERR_INVALID_HANDLE;

        return handle_query_internal(h, out_info);
}

struct los_handle_table *handle_table_create(void)
{
        struct los_handle_table *table = malloc(sizeof(*table));
        if (!table)
                return nullptr;

        *table         = (struct los_handle_table){};
        table->size    = 10;
        table->cnt     = 0;
        table->handles = malloc(table->size * sizeof(*table->handles));
        if (!table->handles) {
                free(table);
                return nullptr;
        }

        for (size_t i = 0; i < table->size; ++i)
                table->handles[i] = (struct los_kernel_handle){
                    .type   = LOS_HANDLE_TYPE_NONE,
                    .rights = 0,
                    .object = nullptr,
                };

        return table;
}

void handle_table_free(struct los_handle_table *table)
{
        if (!table)
                return;

        for (size_t i = 0; i < table->size; ++i)
                handle_slot_clear(table->handles + i);

        free(table->handles);
        free(table);
}
