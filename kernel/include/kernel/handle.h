#ifndef LOS_KERNEL_HANDLE_H
#define LOS_KERNEL_HANDLE_H

#include <stddef.h>
#include <stdint.h>

#include <los/handle.h>

struct los_kernel_handle {
        enum los_handle_type type;
        uint32_t rights;
        void *object;
};

struct los_handle_table;

struct los_handle_table *handle_table_create(void);
void handle_table_free(struct los_handle_table *table);

los_handle_t handle_create(struct los_handle_table *table,
                           enum los_handle_type type, uint32_t rights,
                           void *object);
enum los_handle_err handle_close(struct los_handle_table *table,
                                 los_handle_t handle);
enum los_handle_err handle_inherit(struct los_handle_table *child_table,
                                   const struct los_handle_table *parent_table,
                                   los_handle_t handle, uint32_t req_rights,
                                   los_handle_t *ret);
enum los_handle_err handle_get(const struct los_handle_table *table,
                               los_handle_t handle, enum los_handle_type type,
                               uint32_t rights, void **ret);

enum los_handle_err handle_query(const struct los_handle_table *table,
                                 los_handle_t handle,
                                 struct los_handle_info *out_info);

#endif
