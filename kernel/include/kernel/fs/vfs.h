#ifndef LOS_KERNEL_FS_VFS_H
#define LOS_KERNEL_FS_VFS_H

#include <_helper.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

enum vfs_filetype : uint8_t {
        VFS_FT_FILE,
        VFS_FT_DIR,
        VFS_FT_HARD_LINK,
        VFS_FT_SYM_LINK,
};

enum vfs_filesystem : uint8_t {
        VFS_FS_ROMFS,
        VFS_FS_EXT2,
};

enum vfs_err {
        VFS_ERR_OK = 0,
        VFS_ERR_GENERIC,
        VFS_ERR_INVALID_ARG,
        VFS_ERR_INVALID_FILE_TYPE,
        VFS_ERR_NO_MEMORY,
        VFS_ERR_OP_NOT_SUPPORTED,
        VFS_ERR_NOT_FOUND,
        VFS_ERR_CORRUPT,
        VFS_ERR_CHECKSUM,
        VFS_ERR_BUSY,
        VFS_ERR_OUT_OF_RANGE,
        VFS_ERR_FEAT_NOT_SUPPORTED,
        VFS_ERR_OUT_OF_SPACE,
        VFS_ERR_ALREADY_EXISTS,
        VFS_ERR_NOT_EMPTY,
        VFS_ERR_PERM,
};

struct vfs_dev_iface {
        size_t block_size;
        union {
                void *ptr;
        } private;
        enum vfs_err (*read)(const struct vfs_dev_iface *iface, uint64_t lba,
                             size_t count, void *buffer, size_t *bytes_read);
        enum vfs_err (*write)(const struct vfs_dev_iface *iface, uint64_t lba,
                              size_t count, const void *buffer,
                              size_t *bytes_written);
};

struct vfs_mount {
        enum vfs_filesystem fs_type;
        struct vfs_node *root;
        struct vfs_dev_iface *iface;
        struct vfs_vnode_table *table;
        union {
                void *ptr;
        } private;
        enum vfs_err (*unmount)(struct vfs_mount *mnt);
        void (*free_node)(struct vfs_node *node);
        atomic_size_t ref_cnt;
};

struct vfs_node {
        enum vfs_filetype type;
        uint64_t size;
        const struct vfs_ops *ops;
        struct vfs_mount *mnt;
        union {
                void *ptr;
                size_t offset;
        } private;
        uint64_t vfs_id;
        enum FLAG_ENUM vfs_node_permissions : uint8_t {
                VFS_NODE_PERM_R = 1 << 0,
                VFS_NODE_PERM_W = 1 << 1,
        } permissions;
        atomic_size_t ref_cnt;
};

struct vfs_dir_entry {
        enum vfs_filetype type;
        char *name;
};

struct vfs_ops {
        enum vfs_err (*read)(struct vfs_node *node, uint64_t offset,
                             size_t size, void *buffer, size_t *bytes_read);
        enum vfs_err (*write)(struct vfs_node *node, uint64_t offset,
                              size_t size, const void *buffer,
                              size_t *bytes_written);
        enum vfs_err (*lookup)(struct vfs_node *node, const char *name,
                               struct vfs_node **ret);
        enum vfs_err (*dir_read)(struct vfs_node *node, size_t *idx,
                                 struct vfs_dir_entry **ret);
        enum vfs_err (*create)(struct vfs_node *parent, const char *name,
                               enum vfs_filetype ft,
                               enum vfs_node_permissions perm,
                               struct vfs_node **ret);
        enum vfs_err (*remove)(struct vfs_node *parent, const char *name,
                               struct vfs_node *child);
};

struct vfs_file {
        struct vfs_node *node;
        uint64_t offset;
        atomic_size_t ref_cnt;
        uint8_t append;
};

struct vfs_dir {
        struct vfs_node *node;
        size_t idx;
        atomic_size_t ref_cnt;
};

enum vfs_err vfs_mount(enum vfs_filesystem fs_type, struct vfs_dev_iface *iface,
                       struct vfs_mount **ret);
enum vfs_err vfs_unmount(struct vfs_mount *mnt);
enum vfs_err vfs_file_create(struct vfs_node *root, const char *path,
                             enum vfs_node_permissions perm, uint8_t append,
                             struct vfs_file **ret);
enum vfs_err vfs_file_open(struct vfs_node *root, const char *path,
                           uint8_t append, struct vfs_file **ret);
enum vfs_err vfs_remove(struct vfs_node *root, const char *path,
                        uint8_t rm_dir);
enum vfs_err vfs_file_close(struct vfs_file *file);

enum vfs_err vfs_file_read(struct vfs_file *file, void *buffer, size_t count,
                           size_t *bytes_read);
enum vfs_err vfs_file_write(struct vfs_file *file, const void *buffer,
                            size_t count, size_t *bytes_written);
enum vfs_err vfs_lookup(struct vfs_node *root, const char *path,
                        struct vfs_node **ret);
enum vfs_err vfs_dir_open(struct vfs_node *root, const char *path,
                          struct vfs_dir **ret);
enum vfs_err vfs_dir_close(struct vfs_dir *dir);
enum vfs_err vfs_dir_read(struct vfs_dir *dir, struct vfs_dir_entry **ret);
enum vfs_err vfs_dir_create(struct vfs_node *root, const char *path,
                            enum vfs_node_permissions perm,
                            struct vfs_dir **ret);
void vfs_dir_entry_free(struct vfs_dir_entry *entry);

enum vfs_err vfs_iface_read_bytes(struct vfs_dev_iface *iface, uint64_t offset,
                                  size_t size, void *buffer,
                                  size_t *bytes_read);
enum vfs_err vfs_iface_write_bytes(struct vfs_dev_iface *iface, uint64_t offset,
                                   size_t size, const void *buffer,
                                   size_t *bytes_written);

struct vfs_node *vfs_lookup_table_find(const struct vfs_mount *mnt,
                                       uint64_t vfs_id);
void vfs_lookup_table_add(struct vfs_mount *mnt, struct vfs_node *node);
void vfs_lookup_table_remove(struct vfs_mount *mnt,
                             const struct vfs_node *node);

struct vfs_node *vfs_node_ref(struct vfs_node *node);
struct vfs_node *vfs_node_ref_init(struct vfs_node *node);
void vfs_node_unref(struct vfs_node *node);
struct vfs_file *vfs_file_ref(struct vfs_file *file);
void vfs_file_unref(struct vfs_file *file);
struct vfs_dir *vfs_dir_ref(struct vfs_dir *dir);
void vfs_dir_unref(struct vfs_dir *dir);

#endif
