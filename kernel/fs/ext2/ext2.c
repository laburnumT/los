#include <_helper.h>
#include <bytes.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/ext2.h>
#include <kernel/fs/vfs.h>
#include <kernel/panic.h>

#include "ext2_internal.h"

static const struct vfs_ops ext2_file_ops    = {.read  = ext2_file_read,
                                                .write = ext2_file_write};
static const struct vfs_ops ext2_file_ops_ro = {.read = ext2_file_read};
static const struct vfs_ops ext2_dir_ops     = {.lookup   = ext2_dir_lookup,
                                                .dir_read = ext2_dir_read,
                                                .create   = ext2_create,
                                                .remove   = ext2_remove};
static const struct vfs_ops ext2_dir_ops_ro  = {.lookup   = ext2_dir_lookup,
                                                .dir_read = ext2_dir_read};

static void normalise_bgdt(struct ext2_bg_descriptor_table *bgdt)
{
        bgdt->block_bitmap    = convert_if_not_le_32(bgdt->block_bitmap);
        bgdt->inode_bitmap    = convert_if_not_le_32(bgdt->inode_bitmap);
        bgdt->inode_table     = convert_if_not_le_32(bgdt->inode_table);
        bgdt->free_blocks_cnt = convert_if_not_le_16(bgdt->free_blocks_cnt);
        bgdt->free_inodes_cnt = convert_if_not_le_16(bgdt->free_inodes_cnt);
        bgdt->used_dirs_cnt   = convert_if_not_le_16(bgdt->used_dirs_cnt);
}

static void normalise_inode(struct ext2_inode *inode)
{
        inode->mode          = convert_if_not_le_16(inode->mode);
        inode->uid           = convert_if_not_le_16(inode->uid);
        inode->size          = convert_if_not_le_32(inode->size);
        inode->atime         = convert_if_not_le_32(inode->atime);
        inode->ctime         = convert_if_not_le_32(inode->ctime);
        inode->mtime         = convert_if_not_le_32(inode->mtime);
        inode->dtime         = convert_if_not_le_32(inode->dtime);
        inode->gid           = convert_if_not_le_16(inode->gid);
        inode->links_cnt     = convert_if_not_le_16(inode->links_cnt);
        inode->blocks        = convert_if_not_le_32(inode->blocks);
        inode->flags         = convert_if_not_le_32(inode->flags);
        inode->os_specific_1 = convert_if_not_le_32(inode->os_specific_1);
        inode->direct_blk_ptr[0] =
            convert_if_not_le_32(inode->direct_blk_ptr[0]);
        inode->direct_blk_ptr[1] =
            convert_if_not_le_32(inode->direct_blk_ptr[1]);
        inode->direct_blk_ptr[2] =
            convert_if_not_le_32(inode->direct_blk_ptr[2]);
        inode->direct_blk_ptr[3] =
            convert_if_not_le_32(inode->direct_blk_ptr[3]);
        inode->direct_blk_ptr[4] =
            convert_if_not_le_32(inode->direct_blk_ptr[4]);
        inode->direct_blk_ptr[5] =
            convert_if_not_le_32(inode->direct_blk_ptr[5]);
        inode->direct_blk_ptr[6] =
            convert_if_not_le_32(inode->direct_blk_ptr[6]);
        inode->direct_blk_ptr[7] =
            convert_if_not_le_32(inode->direct_blk_ptr[7]);
        inode->direct_blk_ptr[8] =
            convert_if_not_le_32(inode->direct_blk_ptr[8]);
        inode->direct_blk_ptr[9] =
            convert_if_not_le_32(inode->direct_blk_ptr[9]);
        inode->direct_blk_ptr[10] =
            convert_if_not_le_32(inode->direct_blk_ptr[10]);
        inode->direct_blk_ptr[11] =
            convert_if_not_le_32(inode->direct_blk_ptr[11]);
        inode->single_indirect_blk_ptr =
            convert_if_not_le_32(inode->single_indirect_blk_ptr);
        inode->double_indirect_blk_ptr =
            convert_if_not_le_32(inode->double_indirect_blk_ptr);
        inode->triple_indirect_blk_ptr =
            convert_if_not_le_32(inode->triple_indirect_blk_ptr);
        inode->generation    = convert_if_not_le_32(inode->generation);
        inode->file_acl      = convert_if_not_le_32(inode->file_acl);
        inode->dir_acl       = convert_if_not_le_32(inode->dir_acl);
        inode->fragment_addr = convert_if_not_le_32(inode->fragment_addr);
}

static void normalise_dir_entry(struct ext2_dir_entry *de)
{
        de->ino_num = convert_if_not_le_32(de->ino_num);
        de->len     = convert_if_not_le_16(de->len);
}

static enum ext2_filetype convert_mode_to_ft(enum ext2_inode_mode mode)
{
        if (mode & EXT2_IMODE_FIFO)
                return EXT2_FT_FIFO;
        if (mode & EXT2_IMODE_CHAR_DEV)
                return EXT2_FT_CHAR_DEV;
        if (mode & EXT2_IMODE_DIR)
                return EXT2_FT_DIR;
        if (mode & EXT2_IMODE_BLOCK_DEV)
                return EXT2_FT_BLOCK_DEV;
        if (mode & EXT2_IMODE_FILE)
                return EXT2_FT_REGULAR_FILE;
        if (mode & EXT2_IMODE_SYM_LINK)
                return EXT2_FT_SYM_LINK;
        if (mode & EXT2_IMODE_SOCKET)
                return EXT2_FT_SOCKET;

        return EXT2_FT_UNKNOWN;
}

static enum vfs_filetype convert_type(enum ext2_filetype type)
{
        switch (type) {
        case EXT2_FT_DIR:
                return VFS_FT_DIR;
        case EXT2_FT_REGULAR_FILE:
                return VFS_FT_FILE;
        case EXT2_FT_SYM_LINK:
                return VFS_FT_SYM_LINK;
        case EXT2_FT_BLOCK_DEV:
        case EXT2_FT_CHAR_DEV:
        case EXT2_FT_SOCKET:
        case EXT2_FT_FIFO:
        case EXT2_FT_UNKNOWN:
                printf("Unhandled ROMFS type: %u\n", type);
                panic();
        }
        unreachable();
}

static void ext2_mount_info_free(struct ext2_mount_info *mnt_info)
{
        if (!mnt_info)
                return;
        free(mnt_info->bgdts);
        free(mnt_info);
}

static enum vfs_err ext2_free_indirect_block(const struct vfs_mount *mnt,
                                             uint32_t block_id, uint8_t depth)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        uint32_t ptrs_per_block = mnt_info->block_size / sizeof(uint32_t);

        if (depth > 0) {
                uint32_t *entries = malloc(mnt_info->block_size);
                if (!entries)
                        return VFS_ERR_NO_MEMORY;

                defer
                {
                        free(entries);
                };

                size_t n_read = 0;
                auto err      = vfs_iface_read_bytes(mnt->iface,
                                                (uint64_t)block_id *
                                                    mnt_info->block_size,
                                                mnt_info->block_size,
                                                entries,
                                                &n_read);
                if (err)
                        return err;
                if (n_read != mnt_info->block_size)
                        return VFS_ERR_GENERIC;

                for (uint32_t i = 0; i < ptrs_per_block; ++i) {
                        uint32_t child_id = le_to_host_32(entries[i]);
                        if (!child_id)
                                continue;

                        auto err =
                            ext2_free_indirect_block(mnt, child_id, depth - 1);
                        if (err)
                                return err;
                }
        }

        return ext2_free_resource(mnt, block_id, EXT2_RESOURCE_BLOCK);
}

static enum vfs_err ext2_free_inode_blocks(const struct vfs_mount *mnt,
                                           struct ext2_inode *inode)
{
        for (size_t i = 0; i < 12; ++i) {
                uint32_t block = inode->direct_blk_ptr[i];
                if (!block)
                        continue;

                auto err = ext2_free_indirect_block(mnt, block, 0);
                if (err)
                        return err;
                inode->direct_blk_ptr[i] = 0;
        }

        uint32_t s_ind = inode->single_indirect_blk_ptr;
        if (s_ind) {
                auto err = ext2_free_indirect_block(mnt, s_ind, 1);
                if (err)
                        return err;
                inode->single_indirect_blk_ptr = 0;
        }

        uint32_t d_ind = inode->double_indirect_blk_ptr;
        if (d_ind) {
                auto err = ext2_free_indirect_block(mnt, d_ind, 2);
                if (err)
                        return err;
                inode->double_indirect_blk_ptr = 0;
        }

        uint32_t t_ind = inode->triple_indirect_blk_ptr;
        if (t_ind) {
                auto err = ext2_free_indirect_block(mnt, t_ind, 3);
                if (err)
                        return err;
                inode->triple_indirect_blk_ptr = 0;
        }

        inode->blocks = 0;
        inode->size   = 0;
        return VFS_ERR_OK;
}

static void ext2_node_free(struct vfs_node *node)
{
        if (!node)
                return;

        struct ext2_vnode_info *info = node->private.ptr;
        if (info->inode.links_cnt == 0) {
                ext2_free_inode_blocks(node->mnt, &info->inode);
                ext2_free_resource(
                    node->mnt, info->inode_nr, EXT2_RESOURCE_INODE);
                node->private.ptr = nullptr;
        }

        free(info);
}

static uint8_t has_read_perm(const struct ext2_inode *inode)
{
        return !!(inode->mode &
                  (EXT2_IMODE_USR_R | EXT2_IMODE_GRP_R | EXT2_IMODE_OTH_R));
}

static uint8_t has_write_perm(const struct ext2_inode *inode)
{
        return !!(inode->mode &
                  (EXT2_IMODE_USR_W | EXT2_IMODE_GRP_W | EXT2_IMODE_OTH_W));
}

static enum vfs_node_permissions get_vfs_perm(const struct ext2_inode *inode)
{
        return (has_write_perm(inode) * VFS_NODE_PERM_W) |
               (has_read_perm(inode) * VFS_NODE_PERM_R);
}

static enum vfs_err get_inode_offset(const struct ext2_mount_info *mnt_info,
                                     uint32_t ino, uint64_t *ret)
{
        size_t group = (ino - 1) / mnt_info->inodes_per_group;
        size_t index = (ino - 1) % mnt_info->inodes_per_group;
        if (group >= mnt_info->group_cnt)
                return VFS_ERR_NOT_FOUND;

        size_t table_block = mnt_info->bgdts[group].inode_table;
        *ret               = table_block * (size_t)mnt_info->block_size +
               index * (size_t)mnt_info->inode_size;

        return VFS_ERR_OK;
}

static enum vfs_err ext2_read_inode(const struct vfs_mount *mnt, uint32_t ino,
                                    struct ext2_inode *out)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        if (!mnt_info)
                return VFS_ERR_CORRUPT;

        uint64_t offset;
        auto err = get_inode_offset(mnt_info, ino, &offset);
        if (err)
                return err;

        size_t bytes_read = 0;
        err               = vfs_iface_read_bytes(
            mnt->iface, offset, sizeof(*out), out, &bytes_read);
        if (err)
                return err;
        if (bytes_read != sizeof(*out))
                return VFS_ERR_CORRUPT;

        normalise_inode(out);

        return VFS_ERR_OK;
}

static enum vfs_err ext2_write_inode(const struct vfs_mount *mnt,
                                     uint32_t inode_nr,
                                     const struct ext2_inode *inode)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        if (!mnt_info)
                return VFS_ERR_CORRUPT;

        uint64_t offset;
        auto err = get_inode_offset(mnt_info, inode_nr, &offset);
        if (err)
                return err;

        size_t bytes_written = 0;
        struct ext2_inode inode_cpy;
        memcpy(&inode_cpy, inode, sizeof(inode_cpy));
        normalise_inode(&inode_cpy);
        err = vfs_iface_write_bytes(
            mnt->iface, offset, sizeof(inode_cpy), &inode_cpy, &bytes_written);
        if (err)
                return err;
        if (bytes_written != sizeof(inode_cpy))
                return VFS_ERR_CORRUPT;

        return VFS_ERR_OK;
}

static enum vfs_err ext2_read_ptr_block(const struct vfs_mount *mnt,
                                        uint32_t ptr_block, size_t idx,
                                        uint32_t *ret)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        size_t ptrs_per_blk = mnt_info->block_size / sizeof(ptr_block);

        if (!ptr_block) {
                *ret = 0;
                return VFS_ERR_OK;
        }
        if (idx >= ptrs_per_blk)
                return VFS_ERR_CORRUPT;

        unsigned char *buf = malloc(mnt_info->block_size);
        if (!buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(buf);
        };

        uint64_t offset = (uint64_t)ptr_block * mnt_info->block_size;
        size_t n_read   = 0;
        auto err        = vfs_iface_read_bytes(
            mnt->iface, offset, mnt_info->block_size, buf, &n_read);
        if (err)
                return err;
        if (n_read != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        uint32_t raw_entry;
        memcpy(&raw_entry, buf + idx * sizeof(uint32_t), sizeof(raw_entry));
        *ret = le_to_host_32(raw_entry);
        return VFS_ERR_OK;
}

static enum vfs_err ext2_write_ptr_block(const struct vfs_mount *mnt,
                                         uint32_t ptr_block, size_t idx,
                                         uint32_t val)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        size_t ptrs_per_blk = mnt_info->block_size / sizeof(ptr_block);

        if (!ptr_block)
                return VFS_ERR_GENERIC;
        if (idx >= ptrs_per_blk)
                return VFS_ERR_CORRUPT;

        unsigned char *buf = malloc(mnt_info->block_size);
        if (!buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(buf);
        };

        uint64_t offset = (uint64_t)ptr_block * mnt_info->block_size;
        size_t n_io     = 0;
        auto err        = vfs_iface_read_bytes(
            mnt->iface, offset, mnt_info->block_size, buf, &n_io);
        if (err)
                return err;
        if (n_io != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        uint32_t raw_entry = host_to_le_32(val);
        memcpy(buf + idx * sizeof(uint32_t), &raw_entry, sizeof(raw_entry));
        n_io = 0;
        err  = vfs_iface_write_bytes(
            mnt->iface, offset, mnt_info->block_size, buf, &n_io);

        if (err)
                return err;
        if (n_io != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        return VFS_ERR_OK;
}

static void get_resource_values(const struct ext2_mount_info *info, uint32_t g,
                                enum ext2_resource_type type,
                                struct ext2_resource_values *ret)
{
        auto bgdt = info->bgdts + g;
        switch (type) {
        case EXT2_RESOURCE_INODE:
                ret->free_cnt     = bgdt->free_inodes_cnt;
                ret->start        = g * info->inodes_per_group + 1;
                ret->bitmap       = bgdt->inode_bitmap;
                ret->should_break = ret->start > info->inodes_cnt;
                ret->group        = ret->should_break
                                        ? 0
                                        : min(info->inodes_cnt - ret->start + 1,
                                       info->inodes_per_group);
                ret->free_offset_bgdt =
                    offsetof(typeof(*bgdt), free_inodes_cnt);
                ret->free_offset_mnt = offsetof(typeof(*info), free_inodes_cnt);
                ret->free_offset_sb =
                    offsetof(struct ext2_superblock, free_inodes_cnt);
                break;
        case EXT2_RESOURCE_BLOCK:
                ret->free_cnt = bgdt->free_blocks_cnt;
                ret->start =
                    info->first_data_block + g * info->blocks_per_group;
                ret->bitmap       = bgdt->block_bitmap;
                ret->should_break = ret->start >= info->blocks_cnt;
                ret->group        = ret->should_break
                                        ? 0
                                        : min(info->blocks_cnt - ret->start,
                                       info->blocks_per_group);
                ret->free_offset_bgdt =
                    offsetof(typeof(*bgdt), free_blocks_cnt);
                ret->free_offset_mnt = offsetof(typeof(*info), free_blocks_cnt);
                ret->free_offset_sb =
                    offsetof(struct ext2_superblock, free_blocks_cnt);
                break;
        }
}

static enum vfs_err ext2_alloc_resource(const struct vfs_mount *mnt,
                                        enum ext2_resource_type type,
                                        uint32_t *ret)
{
        struct ext2_mount_info *mnt_info = mnt->private.ptr;

        unsigned char *bitmap = malloc(mnt_info->block_size);
        if (!bitmap)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(bitmap);
        };

        for (uint32_t g = 0; g < mnt_info->group_cnt; ++g) {
                auto bgdt = mnt_info->bgdts + g;
                struct ext2_resource_values vals;
                get_resource_values(mnt_info, g, type, &vals);

                if (!vals.free_cnt)
                        continue;
                if (vals.should_break)
                        break;

                uint64_t bitmap_off =
                    (uint64_t)vals.bitmap * mnt_info->block_size;
                size_t n_read = 0;
                auto err      = vfs_iface_read_bytes(mnt->iface,
                                                bitmap_off,
                                                mnt_info->block_size,
                                                bitmap,
                                                &n_read);
                if (err)
                        return err;
                if (n_read != mnt_info->block_size)
                        return VFS_ERR_GENERIC;

                for (uint32_t bit = 0; bit < vals.group; ++bit) {
                        size_t byte  = bit / 8;
                        uint8_t mask = 1U << (bit % 8);
                        if (bitmap[byte] & mask)
                                continue;

                        bitmap[byte] |= mask;
                        size_t n_written = 0;
                        auto err         = vfs_iface_write_bytes(mnt->iface,
                                                         bitmap_off,
                                                         mnt_info->block_size,
                                                         bitmap,
                                                         &n_written);
                        if (err)
                                return err;
                        if (n_written != mnt_info->block_size)
                                return VFS_ERR_GENERIC;

                        uint16_t *free_cnt_bgdt =
                            (uint16_t *)((unsigned char *)bgdt +
                                         vals.free_offset_bgdt);
                        --*free_cnt_bgdt;
                        uint32_t *free_cnt_mnt_info =
                            (uint32_t *)((unsigned char *)mnt_info +
                                         vals.free_offset_mnt);
                        --*free_cnt_mnt_info;

                        uint64_t bgdt_start =
                            (uint64_t)(mnt_info->first_data_block + 1) *
                            mnt_info->block_size;
                        uint64_t bgdt_offset =
                            bgdt_start + ((uint64_t)g * sizeof(*bgdt));
                        n_written = 0;
                        err       = vfs_iface_write_bytes(
                            mnt->iface,
                            bgdt_offset + vals.free_offset_bgdt,
                            sizeof(uint16_t),
                            &(uint16_t){host_to_le_16(*free_cnt_bgdt)},
                            &n_written);
                        if (err)
                                return err;
                        if (n_written != sizeof(uint16_t))
                                return VFS_ERR_GENERIC;

                        n_written = 0;
                        err       = vfs_iface_write_bytes(
                            mnt->iface,
                            EXT2_SUPERBLOCK_OFFSET + vals.free_offset_sb,
                            sizeof(uint32_t),
                            &(uint32_t){host_to_le_32(*free_cnt_mnt_info)},
                            &n_written);
                        if (err)
                                return err;
                        if (n_written != sizeof(uint32_t))
                                return VFS_ERR_GENERIC;

                        *ret = vals.start + bit;
                        return VFS_ERR_OK;
                }
        }
        return VFS_ERR_OUT_OF_SPACE;
}

static enum vfs_err ext2_alloc_zero_resource(const struct vfs_mount *mnt,
                                             enum ext2_resource_type type,
                                             uint32_t *ret)
{
        const struct ext2_mount_info *mnt_info = mnt->private.ptr;
        uint32_t resource                      = 0;
        auto err = ext2_alloc_resource(mnt, type, &resource);
        if (err)
                return err;

        size_t size;
        uint64_t offset;
        switch (type) {
        case EXT2_RESOURCE_INODE:
                size     = mnt_info->inode_size;
                auto err = get_inode_offset(mnt_info, resource, &offset);
                if (err)
                        return err;
                break;
        case EXT2_RESOURCE_BLOCK:
                size   = mnt_info->block_size;
                offset = (uint64_t)resource * mnt_info->block_size;
                break;
        }

        unsigned char *zeros = calloc(1, size);
        if (!zeros)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(zeros);
        };

        size_t n_written = 0;
        err =
            vfs_iface_write_bytes(mnt->iface, offset, size, zeros, &n_written);
        if (err)
                return err;
        if (n_written != size)
                return VFS_ERR_GENERIC;

        *ret = resource;
        return VFS_ERR_OK;
}

static enum vfs_err ext2_free_resource(const struct vfs_mount *mnt,
                                       uint32_t res_id,
                                       enum ext2_resource_type type)
{
        struct ext2_mount_info *mnt_info = mnt->private.ptr;
        if (!res_id)
                return VFS_ERR_INVALID_ARG;

        uint32_t g;
        uint32_t bit;

        switch (type) {
        case EXT2_RESOURCE_INODE:
                if (res_id > mnt_info->inodes_cnt)
                        return VFS_ERR_INVALID_ARG;
                g   = (res_id - 1) / mnt_info->inodes_per_group;
                bit = (res_id - 1) % mnt_info->inodes_per_group;
                break;
        case EXT2_RESOURCE_BLOCK:
                if (res_id < mnt_info->first_data_block ||
                    res_id >= mnt_info->blocks_cnt)
                        return VFS_ERR_INVALID_ARG;
                g = (res_id - mnt_info->first_data_block) /
                    mnt_info->blocks_per_group;
                bit = (res_id - mnt_info->first_data_block) %
                      mnt_info->blocks_per_group;
                break;
        default:
                return VFS_ERR_INVALID_ARG;
        }
        if (g >= mnt_info->group_cnt)
                return VFS_ERR_INVALID_ARG;

        struct ext2_resource_values vals;
        get_resource_values(mnt_info, g, type, &vals);

        if (bit >= vals.group)
                return VFS_ERR_INVALID_ARG;

        unsigned char *bitmap = malloc(mnt_info->block_size);
        if (!bitmap)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(bitmap);
        };

        auto bgdt = mnt_info->bgdts + g;

        uint64_t bitmap_off = (uint64_t)vals.bitmap * mnt_info->block_size;
        size_t n_io         = 0;
        auto err            = vfs_iface_read_bytes(
            mnt->iface, bitmap_off, mnt_info->block_size, bitmap, &n_io);
        if (err)
                return err;
        if (n_io != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        size_t byte  = bit / 8;
        uint8_t mask = 1U << (bit % 8);
        if (!(bitmap[byte] & mask))
                return VFS_ERR_NOT_FOUND;

        bitmap[byte] &= (uint8_t)~mask;
        n_io = 0;
        err  = vfs_iface_write_bytes(
            mnt->iface, bitmap_off, mnt_info->block_size, bitmap, &n_io);
        if (err)
                return err;
        if (n_io != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        uint16_t *free_cnt_bgdt =
            (uint16_t *)((unsigned char *)bgdt + vals.free_offset_bgdt);
        ++*free_cnt_bgdt;
        uint32_t *free_cnt_mnt_info =
            (uint32_t *)((unsigned char *)mnt_info + vals.free_offset_mnt);
        ++*free_cnt_mnt_info;

        uint64_t bgdt_start =
            (uint64_t)(mnt_info->first_data_block + 1) * mnt_info->block_size;
        uint64_t bgdt_offset = bgdt_start + ((uint64_t)g * sizeof(*bgdt));
        n_io                 = 0;
        err                  = vfs_iface_write_bytes(mnt->iface,
                                    bgdt_offset + vals.free_offset_bgdt,
                                    sizeof(uint16_t),
                                    &(uint16_t){host_to_le_16(*free_cnt_bgdt)},
                                    &n_io);
        if (err)
                return err;
        if (n_io != sizeof(uint16_t))
                return VFS_ERR_GENERIC;

        n_io = 0;
        err  = vfs_iface_write_bytes(
            mnt->iface,
            EXT2_SUPERBLOCK_OFFSET + vals.free_offset_sb,
            sizeof(uint32_t),
            &(uint32_t){host_to_le_32(*free_cnt_mnt_info)},
            &n_io);
        if (err)
                return err;
        if (n_io != sizeof(uint32_t))
                return VFS_ERR_GENERIC;
        return VFS_ERR_OK;
}

static enum vfs_err ext2_get_block(const struct vfs_mount *mnt,
                                   struct ext2_inode *inode, uint64_t lb,
                                   uint32_t *ret, uint8_t alloc)
{

        const struct ext2_mount_info *mnt_info = mnt->private.ptr;

        if (lb < 12) {
                if (!inode->direct_blk_ptr[(size_t)lb] && alloc) {
                        uint32_t new_block = 0;
                        auto err           = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &new_block);
                        if (err)
                                return err;
                        inode->direct_blk_ptr[(size_t)lb] = new_block;
                        inode->blocks += mnt_info->block_size / 512;
                }
                *ret = inode->direct_blk_ptr[(size_t)lb];
                return VFS_ERR_OK;
        }

        lb -= 12;

        uint64_t n = mnt_info->block_size / sizeof(*ret);

        if (lb < n) {
                if (!inode->single_indirect_blk_ptr) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        uint32_t s_ind = 0;
                        auto err       = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &s_ind);
                        if (err)
                                return err;
                        inode->single_indirect_blk_ptr = s_ind;
                        inode->blocks += mnt_info->block_size / 512;
                }
                uint32_t block;
                auto err = ext2_read_ptr_block(
                    mnt, inode->single_indirect_blk_ptr, (size_t)lb, &block);
                if (err)
                        return err;

                if (!block && alloc) {
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &block);
                        if (err)
                                return err;
                        err =
                            ext2_write_ptr_block(mnt,
                                                 inode->single_indirect_blk_ptr,
                                                 (size_t)lb,
                                                 block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                *ret = block;
                return VFS_ERR_OK;
        }

        lb -= n;

        if (lb < n * n) {
                if (!inode->double_indirect_blk_ptr) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        uint32_t d_ind = 0;
                        auto err       = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &d_ind);
                        if (err)
                                return err;
                        inode->double_indirect_blk_ptr = d_ind;
                        inode->blocks += mnt_info->block_size / 512;
                }

                uint32_t l1_block = 0;
                auto err          = ext2_read_ptr_block(
                    mnt, inode->double_indirect_blk_ptr, lb / n, &l1_block);
                if (err)
                        return err;

                if (!l1_block) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &l1_block);
                        if (err)
                                return err;
                        err =
                            ext2_write_ptr_block(mnt,
                                                 inode->double_indirect_blk_ptr,
                                                 lb / n,
                                                 l1_block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                uint32_t block = 0;
                err = ext2_read_ptr_block(mnt, l1_block, lb % n, &block);
                if (err)
                        return err;

                if (!block && alloc) {
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &block);
                        if (err)
                                return err;
                        err =
                            ext2_write_ptr_block(mnt, l1_block, lb % n, block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                *ret = block;
                return VFS_ERR_OK;
        }

        lb -= n * n;

        if (lb < n * n * n) {
                if (!inode->triple_indirect_blk_ptr) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        uint32_t t_ind = 0;
                        auto err       = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &t_ind);
                        if (err)
                                return err;
                        inode->triple_indirect_blk_ptr = t_ind;
                        inode->blocks += mnt_info->block_size / 512;
                }

                uint32_t l2_block = 0;
                auto err          = ext2_read_ptr_block(mnt,
                                               inode->triple_indirect_blk_ptr,
                                               lb / (n * n),
                                               &l2_block);
                if (err)
                        return err;

                if (!l2_block) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &l2_block);
                        if (err)
                                return err;
                        err =
                            ext2_write_ptr_block(mnt,
                                                 inode->triple_indirect_blk_ptr,
                                                 lb / (n * n),
                                                 l2_block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                uint32_t l1_block = 0;
                err =
                    ext2_read_ptr_block(mnt, l2_block, (lb / n) % n, &l1_block);
                if (err)
                        return err;

                if (!l1_block) {
                        if (!alloc) {
                                *ret = 0;
                                return VFS_ERR_OK;
                        }
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &l1_block);
                        if (err)
                                return err;
                        err = ext2_write_ptr_block(
                            mnt, l2_block, (lb / n) % n, l1_block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                uint32_t block = 0;
                err = ext2_read_ptr_block(mnt, l1_block, lb % n, &block);
                if (err)
                        return err;

                if (!block && alloc) {
                        auto err = ext2_alloc_zero_resource(
                            mnt, EXT2_RESOURCE_BLOCK, &block);
                        if (err)
                                return err;
                        err =
                            ext2_write_ptr_block(mnt, l1_block, lb % n, block);
                        if (err)
                                return err;
                        inode->blocks += mnt_info->block_size / 512;
                }

                *ret = block;
                return VFS_ERR_OK;
        }

        return VFS_ERR_OUT_OF_RANGE;
}

static uint16_t get_dir_entry_len(uint8_t name_len)
{
        return (sizeof(struct ext2_dir_entry) + name_len + 3) & ~3;
}

static enum vfs_err ext2_dir_add_entry(struct vfs_node *dir, const char *name,
                                       uint32_t inode_nr, enum ext2_filetype ft)
{
        struct ext2_mount_info *mnt_info = dir->mnt->private.ptr;

        size_t len = strlen(name);
        if (!len || len > UINT8_MAX)
                return VFS_ERR_INVALID_ARG;

        uint8_t name_len    = len;
        uint16_t needed_len = get_dir_entry_len(name_len);

        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        uint64_t total_blocks =
            (dir->size + mnt_info->block_size - 1) / mnt_info->block_size;

        struct ext2_vnode_info *dir_info = dir->private.ptr;
        for (uint64_t i = 0; i < total_blocks; ++i) {
                uint32_t block;
                auto err =
                    ext2_get_block(dir->mnt, &dir_info->inode, i, &block, 0);
                if (err)
                        return err;
                if (!block)
                        continue;

                size_t n_read = 0;
                err =
                    vfs_iface_read_bytes(dir->mnt->iface,
                                         (uint64_t)block * mnt_info->block_size,
                                         mnt_info->block_size,
                                         block_buf,
                                         &n_read);
                if (err)
                        return err;
                if (n_read != mnt_info->block_size)
                        return VFS_ERR_GENERIC;

                uint16_t de_len;
                for (size_t offset = 0;
                     offset + sizeof(struct ext2_dir_entry) <=
                     mnt_info->block_size;
                     offset += de_len) {
                        struct ext2_dir_entry de;
                        memcpy(&de, block_buf + offset, sizeof(de));

                        de_len = le_to_host_16(de.len);
                        if (de_len < sizeof(de) ||
                            offset + de_len > mnt_info->block_size)
                                return VFS_ERR_CORRUPT;

                        uint32_t de_ino_num = le_to_host_32(de.ino_num);

                        if (de_len < needed_len)
                                continue;

                        if (!de_ino_num) {
                                de.ino_num  = inode_nr;
                                de.len      = de_len;
                                de.name_len = name_len;
                                if (mnt_info->features &
                                    EXT2_MNT_FEAT_DIR_ENTRY)
                                        de.type = ft;
                                memcpy(block_buf + offset + sizeof(de),
                                       name,
                                       name_len);
                                normalise_dir_entry(&de);
                                memcpy(block_buf + offset, &de, sizeof(de));
                                size_t n_written = 0;
                                auto err         = vfs_iface_write_bytes(
                                    dir->mnt->iface,
                                    (uint64_t)block * mnt_info->block_size,
                                    mnt_info->block_size,
                                    block_buf,
                                    &n_written);
                                if (err)
                                        return err;
                                if (n_written != mnt_info->block_size)
                                        return VFS_ERR_GENERIC;
                                return VFS_ERR_OK;
                        }

                        uint16_t cur_needed_len =
                            get_dir_entry_len(de.name_len);
                        if (de_ino_num &&
                            needed_len + cur_needed_len <= de.len) {
                                struct ext2_dir_entry de_new;
                                de_new.ino_num  = inode_nr;
                                de_new.len      = de.len - cur_needed_len;
                                de_new.name_len = name_len;
                                if (mnt_info->features &
                                    EXT2_MNT_FEAT_DIR_ENTRY)
                                        de_new.type = ft;

                                de.len = host_to_le_16(cur_needed_len);
                                memcpy(block_buf + offset, &de, sizeof(de));

                                normalise_dir_entry(&de_new);
                                memcpy(block_buf + offset + cur_needed_len,
                                       &de_new,
                                       sizeof(de_new));
                                memcpy(block_buf + offset + cur_needed_len +
                                           sizeof(de_new),
                                       name,
                                       name_len);

                                size_t n_written = 0;
                                auto err         = vfs_iface_write_bytes(
                                    dir->mnt->iface,
                                    (uint64_t)block * mnt_info->block_size,
                                    mnt_info->block_size,
                                    block_buf,
                                    &n_written);
                                if (err)
                                        return err;
                                if (n_written != mnt_info->block_size)
                                        return VFS_ERR_GENERIC;
                                return VFS_ERR_OK;
                        }
                }
        }

        uint32_t new_block;
        auto err = ext2_get_block(
            dir->mnt, &dir_info->inode, total_blocks, &new_block, 1);
        if (err)
                return err;
        memset(block_buf, 0, mnt_info->block_size);
        struct ext2_dir_entry new_entry = {
            .ino_num  = inode_nr,
            .len      = mnt_info->block_size,
            .name_len = name_len,
            .type     = mnt_info->features & EXT2_MNT_FEAT_DIR_ENTRY ? ft : 0,
        };
        normalise_dir_entry(&new_entry);
        memcpy(block_buf, &new_entry, sizeof(new_entry));
        memcpy(block_buf + sizeof(new_entry), name, name_len);

        size_t n_written = 0;
        err              = vfs_iface_write_bytes(dir->mnt->iface,
                                    (uint64_t)new_block * mnt_info->block_size,
                                    mnt_info->block_size,
                                    block_buf,
                                    &n_written);
        if (err)
                return err;
        if (n_written != mnt_info->block_size)
                return VFS_ERR_GENERIC;

        dir->size += mnt_info->block_size;
        dir_info->inode.size = (uint32_t)dir->size;
        return ext2_write_inode(dir->mnt, dir_info->inode_nr, &dir_info->inode);
}

static enum vfs_err ext2_dir_remove_entry(struct vfs_node *dir,
                                          const char *name, uint32_t inode_nr)
{
        struct ext2_mount_info *mnt_info = dir->mnt->private.ptr;

        size_t len = strlen(name);
        if (!len || len > UINT8_MAX)
                return VFS_ERR_INVALID_ARG;

        uint8_t name_len = len;

        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        uint64_t total_blocks =
            (dir->size + mnt_info->block_size - 1) / mnt_info->block_size;

        struct ext2_vnode_info *dir_info = dir->private.ptr;
        for (uint64_t i = 0; i < total_blocks; ++i) {
                uint32_t block = 0;
                auto err =
                    ext2_get_block(dir->mnt, &dir_info->inode, i, &block, 0);
                if (err)
                        return err;
                if (!block)
                        continue;

                size_t n_read = 0;
                err =
                    vfs_iface_read_bytes(dir->mnt->iface,
                                         (uint64_t)block * mnt_info->block_size,
                                         mnt_info->block_size,
                                         block_buf,
                                         &n_read);
                if (err)
                        return err;
                if (n_read != mnt_info->block_size)
                        return VFS_ERR_GENERIC;

                uint64_t pos_in_file = i * mnt_info->block_size;
                size_t max_in_block  = mnt_info->block_size;
                if (pos_in_file + mnt_info->block_size > dir->size)
                        max_in_block = dir->size - pos_in_file;

                uint8_t found = 0;

                uint16_t de_len;
                for (size_t prev_offset, offset = 0;
                     offset + sizeof(struct ext2_dir_entry) <= max_in_block;
                     prev_offset = offset, offset += de_len) {
                        struct ext2_dir_entry de;
                        memcpy(&de, block_buf + offset, sizeof(de));

                        de_len = le_to_host_16(de.len);
                        if (de_len < sizeof(struct ext2_dir_entry) ||
                            offset + de_len > max_in_block)
                                return VFS_ERR_CORRUPT;

                        uint32_t de_ino_num = le_to_host_32(de.ino_num);
                        uint8_t de_name_len = de.name_len;

                        const char *de_name =
                            (const char *)(block_buf + offset + sizeof(de));

                        if (de_ino_num == inode_nr && de_name_len == name_len &&
                            offsetof(typeof(de), name) + de_name_len <=
                                de_len &&
                            memcmp(de_name, name, name_len) == 0) {
                                if (offset) {
                                        struct ext2_dir_entry prev_de;
                                        memcpy(&prev_de,
                                               block_buf + prev_offset,
                                               sizeof(prev_de));
                                        uint16_t prev_len =
                                            le_to_host_16(prev_de.len);
                                        uint16_t merged_len =
                                            (uint16_t)(prev_len + de_len);
                                        prev_de.len = host_to_le_16(merged_len);
                                        memcpy(block_buf + prev_offset,
                                               &prev_de,
                                               sizeof(prev_de));
                                } else {
                                        de.ino_num = host_to_le_32(0);
                                        memcpy(block_buf + offset,
                                               &de,
                                               sizeof(de));
                                }
                                found = 1;
                                break;
                        }
                }

                if (found) {
                        size_t n_written = 0;
                        err = vfs_iface_write_bytes(dir->mnt->iface,
                                                    (uint64_t)block *
                                                        mnt_info->block_size,
                                                    mnt_info->block_size,
                                                    block_buf,
                                                    &n_written);
                        if (err)
                                return err;
                        if (n_written != mnt_info->block_size)
                                return VFS_ERR_GENERIC;
                        return VFS_ERR_OK;
                }
        }

        return VFS_ERR_NOT_FOUND;
}

static enum vfs_err ext2_create(struct vfs_node *parent, const char *name,
                                enum vfs_filetype ft,
                                enum vfs_node_permissions perm,
                                struct vfs_node **ret)
{
        if (!parent || !name || !ret)
                return VFS_ERR_INVALID_ARG;
        if (parent->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        struct ext2_mount_info *mnt_info = parent->mnt->private.ptr;
        struct ext2_vnode_info *p_info   = parent->private.ptr;
        if (!(mnt_info->features & EXT2_MNT_FEAT_RW) ||
            !has_write_perm(&p_info->inode))
                return VFS_ERR_OP_NOT_SUPPORTED;

        enum ext2_inode_mode mode = 0;
        switch (ft) {
        case VFS_FT_FILE:
                mode |= EXT2_IMODE_FILE;
                break;
        case VFS_FT_DIR:
                mode |= EXT2_IMODE_DIR;
                break;
        case VFS_FT_HARD_LINK:
        case VFS_FT_SYM_LINK:
                return VFS_ERR_INVALID_FILE_TYPE;
        }

        if (perm & VFS_NODE_PERM_R)
                mode |= EXT2_IMODE_USR_R | EXT2_IMODE_GRP_R | EXT2_IMODE_OTH_R;
        if (perm & VFS_NODE_PERM_W)
                mode |= EXT2_IMODE_USR_W | EXT2_IMODE_GRP_W | EXT2_IMODE_OTH_W;

        uint32_t inode_nr = 0;
        auto err          = ext2_alloc_zero_resource(
            parent->mnt, EXT2_RESOURCE_INODE, &inode_nr);
        if (err)
                return err;

        struct vfs_node *new_node = malloc(sizeof(*new_node));
        if (!new_node) {
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                return VFS_ERR_NO_MEMORY;
        }
        struct ext2_vnode_info *info = malloc(sizeof(*info));
        if (!info) {
                free(new_node);
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                return VFS_ERR_NO_MEMORY;
        }

        info->inode_nr = inode_nr;
        info->inode    = (struct ext2_inode){
               .links_cnt = 1,
               .mode      = mode,
        };

        *new_node = (struct vfs_node){};
        atomic_init(&new_node->ref_cnt, 0);
        new_node->mnt         = parent->mnt;
        new_node->private.ptr = info;
        new_node->vfs_id      = inode_nr;
        new_node->permissions = perm;
        new_node->type        = ft;
        new_node->size        = 0;

        switch (ft) {
        case VFS_FT_FILE:
                new_node->ops = (mnt_info->features & EXT2_MNT_FEAT_RW)
                                    ? &ext2_file_ops
                                    : &ext2_file_ops_ro;
                break;
        case VFS_FT_DIR:
                new_node->ops = (mnt_info->features & EXT2_MNT_FEAT_RW)
                                    ? &ext2_dir_ops
                                    : &ext2_dir_ops_ro;
                break;
        case VFS_FT_HARD_LINK:
        case VFS_FT_SYM_LINK:
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                ext2_node_free(new_node);
                return VFS_ERR_INVALID_FILE_TYPE;
        }

        uint16_t orig_p_links = p_info->inode.links_cnt;

        err = ext2_write_inode(parent->mnt, inode_nr, &info->inode);
        if (err) {
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                ext2_node_free(new_node);
                return err;
        }

        err = ext2_dir_add_entry(
            parent, name, inode_nr, convert_mode_to_ft(info->inode.mode));
        if (err) {
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                ext2_node_free(new_node);
                return err;
        }

        if (ft == VFS_FT_DIR) {
                info->inode.links_cnt = 2;
                auto err =
                    ext2_dir_add_entry(new_node, ".", inode_nr, EXT2_FT_DIR);
                if (err) {
                        ext2_dir_remove_entry(parent, name, inode_nr);
                        ext2_free_resource(
                            parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                        ext2_node_free(new_node);
                        return err;
                }

                err = ext2_dir_add_entry(
                    new_node, "..", p_info->inode_nr, EXT2_FT_DIR);
                if (err) {
                        ext2_dir_remove_entry(parent, name, inode_nr);
                        ext2_free_resource(
                            parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                        ext2_node_free(new_node);
                        return err;
                }
                err = ext2_write_inode(parent->mnt, inode_nr, &info->inode);
                if (err) {
                        ext2_dir_remove_entry(parent, name, inode_nr);
                        ext2_free_resource(
                            parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                        ext2_node_free(new_node);
                        return err;
                }

                ++p_info->inode.links_cnt;
        }

        err = ext2_write_inode(parent->mnt, p_info->inode_nr, &p_info->inode);
        if (err) {
                p_info->inode.links_cnt = orig_p_links;
                ext2_dir_remove_entry(parent, name, inode_nr);
                ext2_free_resource(parent->mnt, inode_nr, EXT2_RESOURCE_INODE);
                ext2_node_free(new_node);
                return err;
        }

        new_node->size = info->inode.size;
        *ret           = new_node;
        return VFS_ERR_OK;
}

static enum vfs_err ext2_dir_count_children(struct vfs_node *node, size_t *ret)
{
        if (node->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        const struct ext2_mount_info *mnt_info = node->mnt->private.ptr;

        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        uint64_t total_blocks =
            (node->size + mnt_info->block_size - 1) / mnt_info->block_size;

        struct ext2_vnode_info *dir_info = node->private.ptr;
        for (uint64_t i = 0; i < total_blocks; ++i) {
                uint32_t block;
                auto err =
                    ext2_get_block(node->mnt, &dir_info->inode, i, &block, 0);
                if (err)
                        return err;
                if (!block)
                        continue;

                size_t n_read = 0;
                err =
                    vfs_iface_read_bytes(node->mnt->iface,
                                         (uint64_t)block * mnt_info->block_size,
                                         mnt_info->block_size,
                                         block_buf,
                                         &n_read);
                if (err)
                        return err;
                if (n_read != mnt_info->block_size)
                        return VFS_ERR_GENERIC;

                uint64_t pos_in_file = i * mnt_info->block_size;
                size_t max_in_block  = mnt_info->block_size;
                if (pos_in_file + mnt_info->block_size > node->size)
                        max_in_block = node->size - pos_in_file;

                uint16_t de_len;

                for (size_t offset = 0;
                     offset + sizeof(struct ext2_dir_entry) <= max_in_block;
                     offset += de_len) {
                        struct ext2_dir_entry de;
                        memcpy(&de, block_buf + offset, sizeof(de));

                        de_len              = le_to_host_16(de.len);
                        uint32_t de_ino_num = le_to_host_32(de.ino_num);

                        if (de_len < sizeof(struct ext2_dir_entry) ||
                            offset + de_len > max_in_block)
                                return VFS_ERR_CORRUPT;

                        if (!de_ino_num)
                                continue;
                        ++*ret;
                }
        }
        return VFS_ERR_OK;
}

static enum vfs_err ext2_remove(struct vfs_node *parent, const char *name,
                                struct vfs_node *child)
{
        if (!parent || !name || !child)
                return VFS_ERR_INVALID_ARG;

        struct ext2_mount_info *mnt_info   = parent->mnt->private.ptr;
        struct ext2_vnode_info *dir_info   = parent->private.ptr;
        struct ext2_vnode_info *child_info = child->private.ptr;

        if (!(mnt_info->features & EXT2_MNT_FEAT_RW))
                return VFS_ERR_OP_NOT_SUPPORTED;
        if (!has_write_perm(&dir_info->inode))
                return VFS_ERR_PERM;

        if (child->type == VFS_FT_DIR) {
                size_t cnt = 0;
                auto err   = ext2_dir_count_children(child, &cnt);
                if (err)
                        return err;
                if (cnt != 2)
                        return VFS_ERR_NOT_EMPTY;
                err = ext2_dir_remove_entry(child, ".", child_info->inode_nr);
                if (err)
                        return err;
                err = ext2_dir_remove_entry(child, "..", dir_info->inode_nr);
                if (err)
                        return err;
                if (dir_info->inode.links_cnt)
                        --dir_info->inode.links_cnt;
                err = ext2_write_inode(
                    parent->mnt, dir_info->inode_nr, &dir_info->inode);
                if (err)
                        return err;
                if (child_info->inode.links_cnt >= 2)
                        child_info->inode.links_cnt -= 2;
                else
                        child_info->inode.links_cnt = 0;
        }
        auto err = ext2_dir_remove_entry(parent, name, child_info->inode_nr);
        if (err)
                return err;
        if (child_info->inode.links_cnt)
                --child_info->inode.links_cnt;
        return ext2_write_inode(
            parent->mnt, child_info->inode_nr, &child_info->inode);
}

static enum vfs_err ext2_file_read(struct vfs_node *node, uint64_t offset,
                                   size_t size, void *buffer,
                                   size_t *bytes_read)
{
        if (!node || !buffer || !bytes_read)
                return VFS_ERR_INVALID_ARG;
        if (offset >= node->size)
                return VFS_ERR_OUT_OF_RANGE;
        if (!size) {
                *bytes_read = 0;
                return VFS_ERR_OK;
        }

        size = min((uint64_t)size, node->size - offset);

        struct ext2_vnode_info *v_info   = node->private.ptr;
        struct ext2_mount_info *mnt_info = node->mnt->private.ptr;

        for (*bytes_read = 0; *bytes_read < size;) {
                uint64_t cur_pos = offset + *bytes_read;
                uint64_t lb      = cur_pos / mnt_info->block_size;
                size_t lb_off    = cur_pos % mnt_info->block_size;
                size_t chunk =
                    min(mnt_info->block_size - lb_off, size - *bytes_read);

                uint32_t phys_block;
                auto err = ext2_get_block(
                    node->mnt, &v_info->inode, lb, &phys_block, 0);

                if (err)
                        return err;

                if (!phys_block) {
                        memset(buffer + *bytes_read, 0, chunk);
                        *bytes_read += chunk;
                        continue;
                }

                uint64_t true_offset =
                    (uint64_t)phys_block * mnt_info->block_size + lb_off;

                size_t n_read;
                err = vfs_iface_read_bytes(node->mnt->iface,
                                           true_offset,
                                           chunk,
                                           buffer + *bytes_read,
                                           &n_read);
                *bytes_read += n_read;

                if (err)
                        return err;

                if (n_read != chunk)
                        return VFS_ERR_GENERIC;
        }

        return VFS_ERR_OK;
}

static enum vfs_err ext2_file_write(struct vfs_node *node, uint64_t offset,
                                    size_t size, const void *buffer,
                                    size_t *bytes_written)
{
        if (!node || !buffer || !bytes_written)
                return VFS_ERR_INVALID_ARG;
        if (node->type != VFS_FT_FILE)
                return VFS_ERR_INVALID_FILE_TYPE;
        if (offset > UINT64_MAX - (uint64_t)size)
                return VFS_ERR_OUT_OF_RANGE;

        if (!size) {
                *bytes_written = 0;
                return VFS_ERR_OK;
        }

        struct ext2_vnode_info *v_info         = node->private.ptr;
        const struct ext2_mount_info *mnt_info = node->mnt->private.ptr;

        const unsigned char *src = buffer;

        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        for (*bytes_written = 0; *bytes_written < size;) {
                uint64_t cur_pos = offset + *bytes_written;
                uint64_t lb      = cur_pos / mnt_info->block_size;
                size_t lb_off    = cur_pos % mnt_info->block_size;
                size_t chunk =
                    min(mnt_info->block_size - lb_off, size - *bytes_written);

                uint32_t phys_block = 0;
                auto err            = ext2_get_block(
                    node->mnt, &v_info->inode, lb, &phys_block, 1);

                if (err)
                        return err;
                if (!phys_block)
                        return VFS_ERR_GENERIC;

                uint64_t block_start =
                    (uint64_t)phys_block * mnt_info->block_size;

                if (chunk == mnt_info->block_size) {
                        size_t n_written = 0;
                        auto err = vfs_iface_write_bytes(node->mnt->iface,
                                                         block_start,
                                                         mnt_info->block_size,
                                                         src + *bytes_written,
                                                         &n_written);
                        *bytes_written += n_written;
                        if (err)
                                return err;
                        if (n_written != chunk)
                                return VFS_ERR_GENERIC;
                } else {
                        size_t n_read = 0;
                        auto err      = vfs_iface_read_bytes(node->mnt->iface,
                                                        block_start,
                                                        mnt_info->block_size,
                                                        block_buf,
                                                        &n_read);
                        if (err)
                                return err;
                        if (n_read != mnt_info->block_size)
                                return VFS_ERR_GENERIC;

                        memcpy(block_buf + lb_off, src + *bytes_written, chunk);
                        size_t n_written = 0;
                        err = vfs_iface_write_bytes(node->mnt->iface,
                                                    block_start,
                                                    mnt_info->block_size,
                                                    block_buf,
                                                    &n_written);
                        if (err)
                                return err;
                        if (n_written != mnt_info->block_size)
                                return VFS_ERR_GENERIC;
                        *bytes_written += chunk;
                }

                if (cur_pos + chunk > node->size) {
                        node->size         = cur_pos + chunk;
                        v_info->inode.size = node->size;
                        auto err           = ext2_write_inode(
                            node->mnt, v_info->inode_nr, &v_info->inode);

                        if (err)
                                return err;
                }
        }

        return VFS_ERR_OK;
}

static enum vfs_err ext2_dir_read(struct vfs_node *node, size_t *idx,
                                  struct vfs_dir_entry **ret)
{
        if (!node || !idx || !ret)
                return VFS_ERR_INVALID_ARG;
        if (node->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        const struct ext2_mount_info *mnt_info = node->mnt->private.ptr;

        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        uint64_t total_blocks =
            (node->size + mnt_info->block_size - 1) / mnt_info->block_size;

        size_t cur_idx                   = 0;
        struct ext2_vnode_info *dir_info = node->private.ptr;
        for (uint64_t i = 0; i < total_blocks; ++i) {
                uint32_t block;
                auto err =
                    ext2_get_block(node->mnt, &dir_info->inode, i, &block, 0);
                if (err)
                        return err;
                if (!block)
                        continue;

                size_t bytes_read = 0;
                err =
                    vfs_iface_read_bytes(node->mnt->iface,
                                         (uint64_t)block * mnt_info->block_size,
                                         mnt_info->block_size,
                                         block_buf,
                                         &bytes_read);
                if (err || bytes_read != mnt_info->block_size)
                        return err ? err : VFS_ERR_GENERIC;

                uint64_t pos_in_file = i * mnt_info->block_size;
                size_t max_in_block  = mnt_info->block_size;
                if (pos_in_file + mnt_info->block_size > node->size)
                        max_in_block = node->size - pos_in_file;

                uint16_t de_len;

                for (size_t offset = 0;
                     offset + sizeof(struct ext2_dir_entry) <= max_in_block;
                     offset += de_len, ++cur_idx) {

                        struct ext2_dir_entry de;
                        memcpy(&de, block_buf + offset, sizeof(de));
                        char *de_name =
                            (char *)(block_buf + offset + sizeof(de));

                        de_len              = le_to_host_16(de.len);
                        uint32_t de_ino_num = le_to_host_32(de.ino_num);

                        if (de_len < sizeof(struct ext2_dir_entry) ||
                            offset + de_len > max_in_block)
                                break;

                        if (de_ino_num == 0) {
                                --cur_idx;
                                continue;
                        }

                        if (cur_idx != *idx)
                                continue;

                        char *entry_name = malloc(((size_t)de.name_len + 1) *
                                                  sizeof(*entry_name));
                        if (!entry_name)
                                return VFS_ERR_NO_MEMORY;

                        memcpy(entry_name, de_name, de.name_len);
                        entry_name[de.name_len] = '\0';

                        struct vfs_dir_entry *entry = malloc(sizeof(*entry));
                        if (!entry) {
                                free(entry_name);
                                return VFS_ERR_NO_MEMORY;
                        }

                        entry->name = entry_name;

                        enum ext2_filetype ft;
                        if (mnt_info->features & EXT2_MNT_FEAT_DIR_ENTRY) {
                                ft = de.type;
                        } else {
                                struct ext2_vnode_info *info =
                                    malloc(sizeof(*info));
                                if (!info) {
                                        free(entry);
                                        free(entry_name);
                                        return VFS_ERR_NO_MEMORY;
                                }

                                defer
                                {
                                        free(info);
                                };

                                err = ext2_read_inode(
                                    node->mnt, de_ino_num, &info->inode);
                                if (err) {
                                        free(entry);
                                        free(entry_name);
                                        return err;
                                }

                                ft = convert_mode_to_ft(info->inode.mode);
                        }

                        entry->type = convert_type(ft);
                        *ret        = entry;
                        ++*idx;
                        return VFS_ERR_OK;
                }
        }

        return VFS_ERR_OUT_OF_RANGE;
}

static enum vfs_err ext2_dir_lookup(struct vfs_node *node, const char *name,
                                    struct vfs_node **ret)
{
        if (!node || !name || !ret)
                return VFS_ERR_INVALID_ARG;
        if (node->type != VFS_FT_DIR)
                return VFS_ERR_INVALID_FILE_TYPE;

        const struct ext2_mount_info *mnt_info = node->mnt->private.ptr;

        size_t name_len          = strlen(name);
        unsigned char *block_buf = malloc(mnt_info->block_size);
        if (!block_buf)
                return VFS_ERR_NO_MEMORY;

        defer
        {
                free(block_buf);
        };

        uint64_t total_blocks =
            (node->size + mnt_info->block_size - 1) / mnt_info->block_size;

        struct ext2_vnode_info *dir_info = node->private.ptr;
        for (uint64_t i = 0; i < total_blocks; ++i) {
                uint32_t block;
                auto err =
                    ext2_get_block(node->mnt, &dir_info->inode, i, &block, 0);
                if (err)
                        return err;
                if (!block)
                        continue;

                size_t n_read = 0;
                err =
                    vfs_iface_read_bytes(node->mnt->iface,
                                         (uint64_t)block * mnt_info->block_size,
                                         mnt_info->block_size,
                                         block_buf,
                                         &n_read);
                if (err || n_read != mnt_info->block_size)
                        return err ? err : VFS_ERR_GENERIC;

                uint64_t pos_in_file = i * mnt_info->block_size;
                size_t max_in_block  = mnt_info->block_size;
                if (pos_in_file + mnt_info->block_size > node->size)
                        max_in_block = node->size - pos_in_file;

                uint16_t de_len;

                for (size_t offset = 0;
                     offset + sizeof(struct ext2_dir_entry) <= max_in_block;
                     offset += de_len) {
                        struct ext2_dir_entry de;
                        memcpy(&de, block_buf + offset, sizeof(de));
                        char *de_name =
                            (char *)(block_buf + offset + sizeof(de));

                        de_len              = le_to_host_16(de.len);
                        uint32_t de_ino_num = le_to_host_32(de.ino_num);
                        uint8_t de_name_len = de.name_len;

                        if (de_len < sizeof(struct ext2_dir_entry) ||
                            offset + de_len > max_in_block)
                                break;

                        if (!de_ino_num)
                                continue;

                        if (de_name_len != name_len ||
                            offsetof(typeof(de), name) + de_name_len > de_len ||
                            memcmp(de_name, name, name_len) != 0)
                                continue;

                        auto cached =
                            vfs_lookup_table_find(node->mnt, de_ino_num);
                        if (cached) {
                                *ret = cached;
                                return VFS_ERR_OK;
                        }

                        struct ext2_vnode_info *info = malloc(sizeof(*info));
                        if (!info)
                                return VFS_ERR_NO_MEMORY;

                        info->inode_nr = de_ino_num;
                        err            = ext2_read_inode(
                            node->mnt, de_ino_num, &info->inode);
                        if (err) {
                                free(info);
                                return err;
                        }

                        struct vfs_node *new_node = malloc(sizeof(*new_node));
                        if (!new_node) {
                                free(info);
                                return VFS_ERR_NO_MEMORY;
                        }

                        atomic_init(&new_node->ref_cnt, 0);
                        new_node->mnt         = node->mnt;
                        new_node->private.ptr = info;
                        new_node->vfs_id      = de_ino_num;
                        new_node->permissions = get_vfs_perm(&info->inode);

                        enum ext2_filetype ft;
                        if (mnt_info->features & EXT2_MNT_FEAT_DIR_ENTRY)
                                ft = de.type;
                        else
                                ft = convert_mode_to_ft(info->inode.mode);

                        switch (ft) {
                        case EXT2_FT_REGULAR_FILE:
                                new_node->type = VFS_FT_FILE;
                                new_node->ops =
                                    (mnt_info->features & EXT2_MNT_FEAT_RW)
                                        ? &ext2_file_ops
                                        : &ext2_file_ops_ro;
                                new_node->size = info->inode.size;
                                break;
                        case EXT2_FT_DIR:
                                new_node->type = VFS_FT_DIR;
                                new_node->ops =
                                    (mnt_info->features & EXT2_MNT_FEAT_RW)
                                        ? &ext2_dir_ops
                                        : &ext2_dir_ops_ro;
                                new_node->size = info->inode.size;
                                break;
                        case EXT2_FT_UNKNOWN:
                        case EXT2_FT_CHAR_DEV:
                        case EXT2_FT_BLOCK_DEV:
                        case EXT2_FT_FIFO:
                        case EXT2_FT_SOCKET:
                        case EXT2_FT_SYM_LINK:
                                free(info);
                                free(new_node);
                                printf("Unhandled EXT2 type: %u\n", de.type);
                                return VFS_ERR_GENERIC;
                        }

                        *ret = new_node;
                        return VFS_ERR_OK;
                }
        }

        return VFS_ERR_NOT_FOUND;
}

static enum vfs_err ext2_unmount(struct vfs_mount *mnt)
{
        if (!mnt || !mnt->private.ptr)
                return VFS_ERR_INVALID_ARG;

        ext2_mount_info_free(mnt->private.ptr);
        mnt->private.ptr = nullptr;
        return VFS_ERR_OK;
}

enum vfs_err ext2_mount(struct vfs_dev_iface *iface, struct vfs_mount **ret)
{
        if (!iface || !iface->read || !ret)
                return VFS_ERR_INVALID_ARG;

        struct ext2_superblock sb_1;
        size_t bytes_read;
        auto err = vfs_iface_read_bytes(
            iface, EXT2_SUPERBLOCK_OFFSET, sizeof(sb_1), &sb_1, &bytes_read);
        if (err)
                return err;
        if (bytes_read != sizeof(sb_1) ||
            le_to_host_16(sb_1.magic) != EXT2_MAGIC)
                return VFS_ERR_CORRUPT;

        struct ext2_superblock_extended sb;

        switch ((enum ext2_rev_lvl)le_to_host_32(sb_1.rev_lvl_major)) {
        case EXT2_REV_OLD:
                puts("Not implemented old ext2 yet");
                panic();
        case EXT2_REV_DYNAMIC:
                auto err = vfs_iface_read_bytes(iface,
                                                EXT2_SUPERBLOCK_OFFSET,
                                                sizeof(sb),
                                                &sb,
                                                &bytes_read);
                if (err)
                        return err;
                if (bytes_read != sizeof(sb))
                        return VFS_ERR_CORRUPT;
        }

        struct vfs_mount *mnt = malloc(sizeof(*mnt));
        if (!mnt)
                return VFS_ERR_NO_MEMORY;

        *mnt = (typeof(*mnt)){
            .fs_type   = VFS_FS_EXT2,
            .iface     = iface,
            .unmount   = ext2_unmount,
            .free_node = ext2_node_free,
        };
        struct ext2_mount_info *mnt_info = malloc(sizeof(*mnt_info));
        if (!mnt_info) {
                free(mnt);
                return VFS_ERR_NO_MEMORY;
        }
        *mnt_info = (typeof(*mnt_info)){
            .block_size       = 1024 << le_to_host_32(sb.log_block_size),
            .inode_size       = le_to_host_16(sb.inode_size),
            .inodes_per_group = le_to_host_32(sb.inodes_per_group),
            .blocks_per_group = le_to_host_32(sb.blocks_per_group),
            .first_data_block = le_to_host_32(sb.first_data_block),
            .first_inode      = le_to_host_32(sb.first_inode),
            .inodes_cnt       = le_to_host_32(sb.inodes_cnt),
            .blocks_cnt       = le_to_host_32(sb.blocks_cnt),
            .free_blocks_cnt  = le_to_host_32(sb.free_blocks_cnt),
            .free_inodes_cnt  = le_to_host_32(sb.free_inodes_cnt),
            .group_cnt        = (le_to_host_32(sb.blocks_cnt) +
                          le_to_host_32(sb.blocks_per_group) - 1) /
                         le_to_host_32(sb.blocks_per_group),
            .rev_lvl = le_to_host_32(sb.rev_lvl_major),
        };
        atomic_init(&mnt->ref_cnt, 0);

        if (!mnt_info->inode_size)
                mnt_info->inode_size = EXT2_REV_OLD_INODE_SIZE;

        uint8_t mnt_rw = 1;

        enum ext2_feat_not_compat no_compat =
            le_to_host_32(sb.feature_no_compat);
        if (no_compat & EXT2_FEAT_NOT_COMPAT_COMPRESSION ||
            no_compat & EXT2_FEAT_NOT_COMPAT_RECOVER ||
            no_compat & EXT2_FEAT_NOT_COMPAT_JOURNAL_DEV ||
            no_compat & EXT2_FEAT_NOT_COMPAT_META_BG) {
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return VFS_ERR_FEAT_NOT_SUPPORTED;
        }

        if (no_compat & EXT2_FEAT_NOT_COMPAT_FILETYPE)
                mnt_info->features |= EXT2_MNT_FEAT_DIR_ENTRY;

        enum ext2_feat_ro_compat ro_compat =
            le_to_host_32(sb.feature_ro_compat);
        if (ro_compat & EXT2_FEAT_RO_COMPAT_LARGE_FILE ||
            ro_compat & EXT2_FEAT_RO_COMPAT_BTREE_DIR) {
                puts("Warning: Mounting ext2 RO due to incompatibility");
                mnt_rw = 0;
        }

        if (ro_compat & EXT2_FEAT_RO_COMPAT_SPARSE_SUPER)
                mnt_info->features |= EXT2_MNT_FEAT_SPARSE_SUPER;

        mnt_info->bgdts =
            malloc(mnt_info->group_cnt * sizeof(*mnt_info->bgdts));
        if (!mnt_info->bgdts) {
                free(mnt);
                free(mnt_info);
                return VFS_ERR_NO_MEMORY;
        }
        err = vfs_iface_read_bytes(
            iface,
            (uint64_t)(mnt_info->first_data_block + 1) * mnt_info->block_size,
            mnt_info->group_cnt * sizeof(*mnt_info->bgdts),
            mnt_info->bgdts,
            &bytes_read);
        if (err) {
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return err;
        }

        if (bytes_read != mnt_info->group_cnt * sizeof(*mnt_info->bgdts)) {
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return VFS_ERR_GENERIC;
        }

        for (size_t i = 0; i < mnt_info->group_cnt; ++i)
                normalise_bgdt(mnt_info->bgdts + i);

        switch ((typeof(sb.state))le_to_host_16(sb.state)) {
        case EXT2_STATE_OK:
                break;
        case EXT2_STATE_ERR:
                switch ((typeof(sb.errors))le_to_host_16(sb.errors)) {
                case EXT2_ERRORS_CONTINUE:
                        break;
                case EXT2_ERRORS_RO:
                        puts("Warning: Mounting ext2 RO due to errors");
                        mnt_rw = 0;
                        break;
                case EXT2_ERRORS_PANIC:
                        puts("Error in ext2 filesystem");
                        panic();
                }
                break;
        }

        struct ext2_vnode_info *root_info = malloc(sizeof(*root_info));
        if (!root_info) {
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return VFS_ERR_NO_MEMORY;
        }

        mnt_info->features |= mnt_rw ? EXT2_MNT_FEAT_RW : 0;

        mnt->private.ptr    = mnt_info;
        root_info->inode_nr = EXT2_ROOT_INO;
        err = ext2_read_inode(mnt, EXT2_ROOT_INO, &root_info->inode);
        if (err) {
                free(root_info);
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return err;
        }

        struct vfs_node *root = malloc(sizeof(*root));
        if (!root) {
                free(root_info);
                ext2_mount_info_free(mnt_info);
                free(mnt);
                return VFS_ERR_NO_MEMORY;
        }

        if (mnt_info->features & EXT2_MNT_FEAT_RW && !iface->write) {
                puts(
                    "Warning: Mounting ext2 RO due to iface not supporting writing");
                mnt_info->features &= ~EXT2_MNT_FEAT_RW;
        }

        root->type        = VFS_FT_DIR;
        root->mnt         = mnt;
        root->permissions = get_vfs_perm(&root_info->inode);
        root->ops = mnt_info->features & EXT2_MNT_FEAT_RW ? &ext2_dir_ops
                                                          : &ext2_dir_ops_ro;
        root->private.ptr = root_info;
        root->vfs_id      = EXT2_ROOT_INO;
        root->size        = root_info->inode.size;
        atomic_init(&root->ref_cnt, 0);

        mnt->root = root;

        *ret = mnt;

        return VFS_ERR_OK;
}
