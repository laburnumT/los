#include <_helper.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/ext2.h>
#include <kernel/fs/romfs.h>
#include <kernel/fs/vfs.h>

enum : uint64_t {
        HASH_CALC = 0x9E3779B97F4A7C15ULL,
        HASH_BITS = sizeof(HASH_CALC) * 8,
};

struct vfs_vnode_table {
        size_t cnt, size;
        struct vfs_node **nodes;
};

static size_t scramble(uint64_t vfs_id, size_t size)
{
        uint64_t hash = vfs_id * HASH_CALC;
        size_t shift  = HASH_BITS - __builtin_ctzg(size);
        return (size_t)(hash >> shift);
}

static void split_path(const char *path, char **parent, char **child)
{
        char *p = strdup(path);
        if (!p)
                return;
        char *c         = nullptr;
        size_t name_len = strlen(path);
        for (size_t i = 0; i <= name_len; ++i) {
                if (p[name_len - i] == '/') {
                        p[name_len - i] = '\0';
                        c               = strdup(path + name_len - i + 1);
                        break;
                }
                if (i == name_len) {
                        p[0] = '\0';
                        c    = strdup(path);
                }
        }
        *parent = p;
        *child  = c;
}

static enum vfs_err vfs_create(struct vfs_node *root, const char *path,
                               enum vfs_filetype ft,
                               enum vfs_node_permissions perm,
                               struct vfs_node **ret)
{
        struct vfs_node *parent = nullptr;
        char *p_path            = nullptr;
        char *c_path            = nullptr;
        split_path(path, &p_path, &c_path);
        defer
        {
                free(p_path);
                free(c_path);
        };
        auto err = vfs_lookup(root, p_path, &parent);
        if (err)
                return err;
        defer
        {
                vfs_node_unref(parent);
        };

        if (parent->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;
        if (!(parent->permissions & VFS_NODE_PERM_W) || !parent->ops->create)
                return VFS_ERR_OP_NOT_SUPPORTED;

        struct vfs_node *child = nullptr;
        err                    = vfs_lookup(parent, c_path, &child);
        if (err != VFS_ERR_NOT_FOUND) {
                if (err)
                        return err;
                vfs_node_unref(child);
                return VFS_ERR_ALREADY_EXISTS;
        }
        err = parent->ops->create(parent, c_path, ft, perm, &child);
        if (err)
                return err;

        *ret = child;
        return VFS_ERR_OK;
}

static enum vfs_err vfs_open(struct vfs_node *root, const char *path,
                             enum vfs_filetype ft, struct vfs_node **ret)
{
        if (!root || !path || !ret)
                return VFS_ERR_INVALID_ARG;

        struct vfs_node *node = nullptr;
        auto err              = vfs_lookup(root, path, &node);
        if (err)
                return err;

        if (node->type != ft) {
                vfs_node_unref(node);
                return VFS_ERR_INVALID_FILE_TYPE;
        }

        *ret = node;
        return VFS_ERR_OK;
}

struct vfs_node *vfs_node_ref(struct vfs_node *node)
{
        if (!node)
                return nullptr;
        if (atomic_fetch_add(&node->ref_cnt, 1) == 0)
                vfs_lookup_table_add(node->mnt, node);
        return node;
}

struct vfs_node *vfs_node_ref_init(struct vfs_node *node)
{
        if (!node)
                return nullptr;
        atomic_init(&node->ref_cnt, 0);
        return vfs_node_ref(node);
}

void vfs_node_unref(struct vfs_node *node)
{
        if (!node)
                return;
        if (atomic_fetch_sub(&node->ref_cnt, 1) == 1) {
                vfs_lookup_table_remove(node->mnt, node);
                if (node->mnt->free_node)
                        node->mnt->free_node(node);
                free(node);
        }
}

struct vfs_file *vfs_file_ref(struct vfs_file *file)
{
        if (!file)
                return nullptr;

        atomic_fetch_add(&file->ref_cnt, 1);

        return file;
}

void vfs_file_unref(struct vfs_file *file)
{
        if (!file)
                return;

        if (atomic_fetch_sub(&file->ref_cnt, 1) > 1)
                return;

        if (file->node) {
                vfs_node_unref(file->node);
                file->node = nullptr;
        }
        free(file);
}

struct vfs_dir *vfs_dir_ref(struct vfs_dir *dir)
{
        if (!dir)
                return nullptr;

        atomic_fetch_add(&dir->ref_cnt, 1);

        return dir;
}

void vfs_dir_unref(struct vfs_dir *dir)
{
        if (!dir)
                return;

        if (atomic_fetch_sub(&dir->ref_cnt, 1) > 1)
                return;

        if (dir->node) {
                vfs_node_unref(dir->node);
                dir->node = nullptr;
        }
        free(dir);
}

struct vfs_node *vfs_lookup_table_find(const struct vfs_mount *mnt,
                                       uint64_t vfs_id)
{
        auto table  = mnt->table;
        size_t hash = scramble(vfs_id, table->size);
        size_t h    = hash;
        do {
                auto node = table->nodes[h];
                if (!node)
                        return nullptr;
                if (node->vfs_id == vfs_id)
                        return node;
                h = (h + 1) & (table->size - 1);
        } while (h != hash);

        return nullptr;
}

void vfs_lookup_table_add(struct vfs_mount *mnt, struct vfs_node *node)
{
        if (mnt->table->cnt * 2 >= mnt->table->size) {
                auto old_nodes = mnt->table->nodes;
                auto old_size  = mnt->table->size;
                mnt->table->size *= 2;
                mnt->table->cnt = 0;
                mnt->table->nodes =
                    malloc(mnt->table->size * sizeof(*mnt->table->nodes));
                for (size_t i = 0; i < mnt->table->size; ++i)
                        mnt->table->nodes[i] = nullptr;

                for (size_t i = 0; i < old_size; ++i) {
                        if (old_nodes[i])
                                vfs_lookup_table_add(mnt, old_nodes[i]);
                }
                free(old_nodes);
        }
        auto table  = mnt->table;
        size_t hash = scramble(node->vfs_id, table->size);
        size_t h    = hash;
        do {
                if (!table->nodes[h]) {
                        table->nodes[h] = node;
                        ++table->cnt;
                        return;
                }
                if (table->nodes[h]->vfs_id == node->vfs_id)
                        return;
                h = (h + 1) & (table->size - 1);
        } while (h != hash);
}

void vfs_lookup_table_remove(struct vfs_mount *mnt, const struct vfs_node *node)
{
        auto table  = mnt->table;
        size_t hash = scramble(node->vfs_id, table->size);
        size_t h    = hash;
        do {
                if (!table->nodes[h])
                        return;
                if (table->nodes[h]->vfs_id == node->vfs_id) {
                        table->nodes[h] = nullptr;
                        --table->cnt;
                        size_t hole = h;
                        for (size_t i = (h + 1) & (table->size - 1); i != h;
                             i        = (i + 1) & (table->size - 1)) {
                                auto next_node = table->nodes[i];
                                if (!next_node)
                                        break;
                                size_t ideal =
                                    scramble(next_node->vfs_id, table->size);
                                if (is_between_cyclic(ideal, i, hole)) {
                                        table->nodes[hole] = table->nodes[i];
                                        table->nodes[i]    = nullptr;
                                        hole               = i;
                                }
                        }
                        return;
                }
                h = (h + 1) & (table->size - 1);
        } while (h != hash);
}

enum vfs_err vfs_iface_read_bytes(struct vfs_dev_iface *iface, uint64_t offset,
                                  size_t size, void *buffer, size_t *bytes_read)
{
        uint64_t lba         = offset / iface->block_size;
        size_t offset_in_lba = offset % iface->block_size;

        uint64_t block_cnt =
            ((uint64_t)offset_in_lba + size + iface->block_size - 1) /
            iface->block_size;

        if (block_cnt > SIZE_MAX / iface->block_size)
                return VFS_ERR_NO_MEMORY;

        unsigned char *tmp_blocks = malloc(block_cnt * iface->block_size);
        if (!tmp_blocks)
                return VFS_ERR_NO_MEMORY;
        defer
        {
                free(tmp_blocks);
        };

        auto err = iface->read(iface, lba, block_cnt, tmp_blocks, bytes_read);
        if (err)
                return err;
        memcpy(buffer, tmp_blocks + offset_in_lba, size);

        return VFS_ERR_OK;
}

enum vfs_err vfs_iface_write_bytes(struct vfs_dev_iface *iface, uint64_t offset,
                                   size_t size, const void *buffer,
                                   size_t *bytes_written)
{
        uint64_t lba         = offset / iface->block_size;
        size_t offset_in_lba = offset % iface->block_size;

        uint64_t block_cnt =
            ((uint64_t)offset_in_lba + size + iface->block_size - 1) /
            iface->block_size;

        if (block_cnt > SIZE_MAX / iface->block_size)
                return VFS_ERR_NO_MEMORY;

        return iface->write(iface, lba, block_cnt, buffer, bytes_written);
}

enum vfs_err vfs_lookup(struct vfs_node *root, const char *path,
                        struct vfs_node **ret)
{
        if (!root || !path || !ret)
                return VFS_ERR_INVALID_ARG;
        if (root->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        if (*path == '/') {
                if (!root->mnt || !root->mnt->root)
                        return VFS_ERR_INVALID_ARG;
                root = root->mnt->root;
                for (; *path == '/'; ++path)
                        ;
        }

        if (!*path) {
                *ret = vfs_node_ref(root);
                return VFS_ERR_OK;
        }

        auto current     = vfs_node_ref(root);
        size_t name_size = 16;
        char *tmp_name   = malloc(name_size * sizeof(*tmp_name));
        defer
        {
                free(tmp_name);
        };
        for (size_t len = 0; *path;) {
                len = 0;
                for (; path[len] && path[len] != '/'; ++len)
                        ;

                if (len + 1 >= name_size) {
                        name_size *= 2;
                        char *tmp =
                            realloc(tmp_name, name_size * sizeof(*tmp_name));
                        if (!tmp) {
                                vfs_node_unref(current);
                                return VFS_ERR_NO_MEMORY;
                        }
                        tmp_name = tmp;
                }
                memcpy(tmp_name, path, len);
                tmp_name[len] = '\0';

                path += len;
                for (; *path == '/'; ++path)
                        ;

                if (current->type != VFS_FT_DIR) {
                        vfs_node_unref(current);
                        return VFS_ERR_INVALID_FILE_TYPE;
                }
                if (!current->ops->lookup) {
                        vfs_node_unref(current);
                        return VFS_ERR_OP_NOT_SUPPORTED;
                }
                struct vfs_node *child = nullptr;
                enum vfs_err err =
                    current->ops->lookup(current, tmp_name, &child);
                if (err) {
                        vfs_node_unref(current);
                        return err;
                }
                vfs_node_ref(child);
                vfs_node_unref(current);
                current = child;
        }

        *ret = current;
        return VFS_ERR_OK;
}

enum vfs_err vfs_mount(enum vfs_filesystem fs_type, struct vfs_dev_iface *iface,
                       struct vfs_mount **ret)
{
        enum vfs_err err;
        switch (fs_type) {
        case VFS_FS_ROMFS:
                err = romfs_mount(iface, ret);
                break;
        case VFS_FS_EXT2:
                err = ext2_mount(iface, ret);
                break;
        default:
                return VFS_ERR_INVALID_ARG;
        }
        if (err)
                return err;
        auto mnt         = *ret;
        mnt->table       = malloc(sizeof(*mnt->table));
        mnt->table->size = 1 << 4;
        mnt->table->cnt  = 0;
        mnt->table->nodes =
            malloc(mnt->table->size * sizeof(*mnt->table->nodes));
        for (size_t i = 0; i < mnt->table->size; ++i)
                mnt->table->nodes[i] = nullptr;

        atomic_init(&mnt->ref_cnt, 1);
        vfs_node_ref_init(mnt->root);
        return VFS_ERR_OK;
}

enum vfs_err vfs_unmount(struct vfs_mount *mnt)
{
        if (!mnt)
                return VFS_ERR_INVALID_ARG;

        // mnt->table->cnt == 1 is for mnt->root
        if (atomic_load(&mnt->ref_cnt) > 1 || mnt->table->cnt > 1 ||
            atomic_load(&mnt->root->ref_cnt) > 1)
                return VFS_ERR_BUSY;

        vfs_node_unref(mnt->root);

        free(mnt->table->nodes);
        free(mnt->table);

        if (mnt->unmount)
                mnt->unmount(mnt);

        free(mnt);

        return VFS_ERR_OK;
}

enum vfs_err vfs_file_read(struct vfs_file *file, void *buffer, size_t count,
                           size_t *bytes_read)
{
        if (!file || !file->node || !buffer || !bytes_read)
                return VFS_ERR_INVALID_ARG;
        if (file->node->type != VFS_FT_FILE)
                return VFS_ERR_INVALID_FILE_TYPE;
        if (!(file->node->permissions & VFS_NODE_PERM_R) ||
            !file->node->ops->read)
                return VFS_ERR_OP_NOT_SUPPORTED;

        auto err = file->node->ops->read(
            file->node, file->offset, count, buffer, bytes_read);
        if (err)
                return err;

        file->offset += *bytes_read;

        return VFS_ERR_OK;
}

enum vfs_err vfs_file_write(struct vfs_file *file, const void *buffer,
                            size_t count, size_t *bytes_written)
{
        if (!file || !file->node || !buffer || !bytes_written)
                return VFS_ERR_INVALID_ARG;
        if (file->node->type != VFS_FT_FILE)
                return VFS_ERR_INVALID_FILE_TYPE;
        if (!(file->node->permissions & VFS_NODE_PERM_W) ||
            !file->node->ops->write)
                return VFS_ERR_OP_NOT_SUPPORTED;

        if (file->append)
                file->offset = file->node->size;

        auto err = file->node->ops->write(
            file->node, file->offset, count, buffer, bytes_written);
        if (err)
                return err;

        file->offset += *bytes_written;

        return VFS_ERR_OK;
}

enum vfs_err vfs_remove(struct vfs_node *root, const char *path, uint8_t rm_dir)
{
        if (!root || !path)
                return VFS_ERR_INVALID_ARG;
        struct vfs_node *parent = nullptr;
        char *p_path            = nullptr;
        char *c_path            = nullptr;
        split_path(path, &p_path, &c_path);
        defer
        {
                free(p_path);
                free(c_path);
        };
        auto err = vfs_lookup(root, p_path, &parent);
        if (err)
                return err;
        defer
        {
                vfs_node_unref(parent);
        };

        if (parent->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;
        if (!(parent->permissions & VFS_NODE_PERM_W))
                return VFS_ERR_PERM;
        if (!parent->ops->remove)
                return VFS_ERR_OP_NOT_SUPPORTED;
        if (!strcmp(c_path, ".") || !strcmp(c_path, ".."))
                return VFS_ERR_OP_NOT_SUPPORTED;

        struct vfs_node *child = nullptr;
        err                    = vfs_lookup(parent, c_path, &child);
        if (err)
                return err;
        if (!!(rm_dir) != (child->type == VFS_FT_DIR))
                return VFS_ERR_INVALID_FILE_TYPE;

        defer
        {
                vfs_node_unref(child);
        };

        return parent->ops->remove(parent, c_path, child);
}

enum vfs_err vfs_file_open(struct vfs_node *root, const char *path,
                           uint8_t append, struct vfs_file **ret)
{

        struct vfs_node *node = nullptr;
        auto err              = vfs_open(root, path, VFS_FT_FILE, &node);
        if (err)
                return err;

        struct vfs_file *file = malloc(sizeof(*file));
        if (!file) {
                vfs_node_unref(node);
                return VFS_ERR_NO_MEMORY;
        }

        atomic_init(&file->ref_cnt, 1);
        file->node   = node;
        file->offset = append ? node->size : 0;
        file->append = append;

        *ret = file;
        return VFS_ERR_OK;
}

enum vfs_err vfs_file_close(struct vfs_file *file)
{
        if (!file)
                return VFS_ERR_INVALID_ARG;

        vfs_file_unref(file);
        return VFS_ERR_OK;
}

enum vfs_err vfs_file_create(struct vfs_node *root, const char *path,
                             enum vfs_node_permissions perm, uint8_t append,
                             struct vfs_file **ret)
{
        if (!root || !path || !ret)
                return VFS_ERR_INVALID_ARG;

        struct vfs_node *node = nullptr;
        auto err = vfs_create(root, path, VFS_FT_FILE, perm, &node);
        if (err)
                return err;

        vfs_node_ref(node);

        struct vfs_file *file = malloc(sizeof(*file));
        if (!file) {
                vfs_node_unref(node);
                return VFS_ERR_NO_MEMORY;
        }

        file->node   = node;
        file->offset = 0;
        file->append = append;
        atomic_init(&file->ref_cnt, 1);

        *ret = file;
        return VFS_ERR_OK;
}

enum vfs_err vfs_dir_read(struct vfs_dir *dir, struct vfs_dir_entry **ret)
{
        if (!dir || !dir->node || !ret)
                return VFS_ERR_INVALID_ARG;

        if (dir->node->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        if (!(dir->node->permissions & VFS_NODE_PERM_R) ||
            !dir->node->ops->dir_read)
                return VFS_ERR_OP_NOT_SUPPORTED;

        size_t next_idx = dir->idx;

        auto err = dir->node->ops->dir_read(dir->node, &next_idx, ret);
        if (err)
                return err;

        dir->idx = next_idx;
        return VFS_ERR_OK;
}

enum vfs_err vfs_dir_create(struct vfs_node *root, const char *path,
                            enum vfs_node_permissions perm,
                            struct vfs_dir **ret)
{
        if (!root || !path || !ret)
                return VFS_ERR_INVALID_ARG;

        struct vfs_node *node = nullptr;
        auto err              = vfs_create(root, path, VFS_FT_DIR, perm, &node);
        if (err)
                return err;

        vfs_node_ref(node);

        struct vfs_dir *dir = malloc(sizeof(*dir));
        if (!dir) {
                vfs_node_unref(node);
                return VFS_ERR_NO_MEMORY;
        }

        dir->node = node;
        dir->idx  = 0;
        atomic_init(&dir->ref_cnt, 1);

        *ret = dir;
        return VFS_ERR_OK;
}

enum vfs_err vfs_dir_open(struct vfs_node *root, const char *path,
                          struct vfs_dir **ret)
{
        struct vfs_node *node = nullptr;
        auto err              = vfs_open(root, path, VFS_FT_DIR, &node);
        if (err)
                return err;

        struct vfs_dir *dir = malloc(sizeof(*dir));
        if (!dir) {
                vfs_node_unref(node);
                return VFS_ERR_NO_MEMORY;
        }

        atomic_init(&dir->ref_cnt, 1);
        dir->node = node;
        dir->idx  = 0;

        *ret = dir;
        return VFS_ERR_OK;
}

enum vfs_err vfs_dir_close(struct vfs_dir *dir)
{
        if (!dir)
                return VFS_ERR_INVALID_ARG;

        vfs_dir_unref(dir);
        return VFS_ERR_OK;
}

void vfs_dir_entry_free(struct vfs_dir_entry *entry)
{
        if (!entry)
                return;
        free(entry->name);
        entry->name = nullptr;
        free(entry);
}
