#ifndef LOS_KERNEL_FS_EXT2_INTERNAL_H
#define LOS_KERNEL_FS_EXT2_INTERNAL_H

#include <_helper.h>
#include <stddef.h>
#include <stdint.h>
#include <types/integer.h>

#include <kernel/fs/vfs.h>

enum {
        EXT2_SUPERBLOCK_OFFSET  = 1024,
        EXT2_ROOT_INO           = 2,
        EXT2_REV_OLD_INODE_SIZE = 128,
        EXT2_MODE_TYPE_MASK     = 0xF000,
};

enum ext2_resource_type {
        EXT2_RESOURCE_INODE,
        EXT2_RESOURCE_BLOCK,
};

enum : uint16_t {
        EXT2_MAGIC = 0xEF53,
};

enum ext2_rev_lvl : uint32_t {
        EXT2_REV_OLD     = 0,
        EXT2_REV_DYNAMIC = 1,
};

enum ext2_filetype : uint8_t {
        EXT2_FT_UNKNOWN = 0,
        EXT2_FT_REGULAR_FILE,
        EXT2_FT_DIR,
        EXT2_FT_CHAR_DEV,
        EXT2_FT_BLOCK_DEV,
        EXT2_FT_FIFO,
        EXT2_FT_SOCKET,
        EXT2_FT_SYM_LINK,
};

struct ext2_superblock {
        uint32_t inodes_cnt;
        uint32_t blocks_cnt;
        uint32_t reserved_blocks_cnt;
        uint32_t free_blocks_cnt;
        uint32_t free_inodes_cnt;
        uint32_t first_data_block;
        uint32_t log_block_size;
        uint32_t log_frag_size;
        uint32_t blocks_per_group;
        uint32_t frags_per_group;
        uint32_t inodes_per_group;
        uint32_t mnt_time;
        uint32_t write_time;
        uint16_t mnt_cnt;
        uint16_t max_mnt_cnt;
        uint16_t magic;
        enum : uint16_t {
                EXT2_STATE_OK  = 1,
                EXT2_STATE_ERR = 2,
        } state;
        enum : uint16_t {
                EXT2_ERRORS_CONTINUE = 1,
                EXT2_ERRORS_RO       = 2,
                EXT2_ERRORS_PANIC    = 3,
        } errors;
        uint16_t rev_lvl_minor;
        uint32_t last_check;
        uint32_t check_interval;
        enum : uint32_t {
                EXT2_CREATOR_OS_LINUX   = 0,
                EXT2_CREATOR_OS_HURD    = 1,
                EXT2_CREATOR_OS_MASIX   = 2,
                EXT2_CREATOR_OS_FREEBSD = 3,
                EXT2_CREATOR_OS_LITES   = 4,
                EXT2_CREATOR_OS_LOS     = 0x105,
        } creator_os;
        enum ext2_rev_lvl rev_lvl_major;
        uint16_t def_resuid;
        uint16_t def_resgid;
} __attribute__((packed));

struct ext2_superblock_extended {
        struct ext2_superblock;
        uint32_t first_inode;
        uint16_t inode_size;
        uint16_t block_group_nr;
        enum FLAG_ENUM ext2_feat_compat : uint32_t {
                EXT2_FEAT_COMPAT_DIR_PREALLOC  = 1 << 0,
                EXT2_FEAT_COMPAT_IMAGIC_INODES = 1 << 1,
                EXT2_FEAT_COMPAT_HAS_JOURNAL   = 1 << 2,
                EXT2_FEAT_COMPAT_EXT_ATTR      = 1 << 3,
                EXT2_FEAT_COMPAT_RESIZE_INO    = 1 << 4,
                EXT2_FEAT_COMPAT_DIR_INDEX     = 1 << 5,
        } feature_compat;
        enum FLAG_ENUM ext2_feat_not_compat : uint32_t {
                EXT2_FEAT_NOT_COMPAT_COMPRESSION = 1 << 0,
                EXT2_FEAT_NOT_COMPAT_FILETYPE    = 1 << 1,
                EXT2_FEAT_NOT_COMPAT_RECOVER     = 1 << 2,
                EXT2_FEAT_NOT_COMPAT_JOURNAL_DEV = 1 << 3,
                EXT2_FEAT_NOT_COMPAT_META_BG     = 1 << 4,
        } feature_no_compat;
        enum FLAG_ENUM ext2_feat_ro_compat : uint32_t {
                EXT2_FEAT_RO_COMPAT_SPARSE_SUPER = 1 << 0,
                EXT2_FEAT_RO_COMPAT_LARGE_FILE   = 1 << 1,
                EXT2_FEAT_RO_COMPAT_BTREE_DIR    = 1 << 2,
        } feature_ro_compat;
        uint128_t uuid;
        char volume_name[16];
        unsigned char last_mounted_loc[64];
        enum FLAG_ENUM : uint32_t {
                EXT2_ALGO_LZV1   = 1 << 0,
                EXT2_ALGO_LZRW3A = 1 << 1,
                EXT2_ALGO_GZIP   = 1 << 2,
                EXT2_ALGO_BZIP2  = 1 << 3,
                EXT2_ALGO_LZO    = 1 << 4,
        } algo;
        uint8_t prealloc_file_blocks;
        uint8_t prealloc_dir_blocks;
        uint8_t padding1[2];
        uint128_t journal_uuid;
        uint32_t journal_inum;
        uint32_t journal_dev;
        uint32_t last_orphan;
        uint32_t hash_seeds[4];
        uint8_t hash_version;
        uint8_t padding2[3];
        uint32_t default_mnt_options;
        uint32_t first_meta_bg;
        uint8_t padding3[760];
} __attribute__((packed));

struct ext2_bg_descriptor_table {
        uint32_t block_bitmap;
        uint32_t inode_bitmap;
        uint32_t inode_table;
        uint16_t free_blocks_cnt;
        uint16_t free_inodes_cnt;
        uint16_t used_dirs_cnt;
        uint8_t padding[14];
} __attribute__((packed));

struct ext2_inode {
        enum FLAG_ENUM ext2_inode_mode : uint16_t {
                EXT2_IMODE_OTH_X      = 1 << 0,
                EXT2_IMODE_OTH_W      = 1 << 1,
                EXT2_IMODE_OTH_R      = 1 << 2,
                EXT2_IMODE_GRP_X      = 1 << 3,
                EXT2_IMODE_GRP_W      = 1 << 4,
                EXT2_IMODE_GRP_R      = 1 << 5,
                EXT2_IMODE_USR_X      = 1 << 6,
                EXT2_IMODE_USR_W      = 1 << 7,
                EXT2_IMODE_USR_R      = 1 << 8,
                EXT2_IMODE_STICKY_BIT = 1 << 9,
                EXT2_IMODE_SET_GID    = 1 << 10,
                EXT2_IMODE_SET_UID    = 1 << 11,
                EXT2_IMODE_FIFO       = 1 << 12,
                EXT2_IMODE_CHAR_DEV   = 1 << 13,
                EXT2_IMODE_DIR        = 1 << 14,
                EXT2_IMODE_BLOCK_DEV  = (1 << 13) + (1 << 14),
                EXT2_IMODE_FILE       = 1 << 15,
                EXT2_IMODE_SYM_LINK   = (1 << 13) + (1 << 15),
                EXT2_IMODE_SOCKET     = (1 << 14) + (1 << 15),
        } mode;
        uint16_t uid;
        union {
                uint32_t size;
                uint32_t size_file_lower_rev_dynamic;
        } __attribute__((packed));
        uint32_t atime;
        uint32_t ctime;
        uint32_t mtime;
        uint32_t dtime;
        uint16_t gid;
        uint16_t links_cnt;
        uint32_t blocks;
        enum FLAG_ENUM : uint32_t {
                EXT2_IFLAGS_SECURE_RM        = 1 << 0,
                EXT2_IFLAGS_COPY_RM          = 1 << 1,
                EXT2_IFLAGS_COMPRESSION      = 1 << 2,
                EXT2_IFLAGS_SYNC_UPDATE      = 1 << 3,
                EXT2_IFLAGS_IMMUTABLE        = 1 << 4,
                EXT2_IFLAGS_APPEND_ONLY      = 1 << 5,
                EXT2_IFLAGS_NO_DUMP          = 1 << 6,
                EXT2_IFLAGS_NO_ATIME         = 1 << 7,
                EXT2_IFLAGS_HASH_INDEXED_DIR = 1 << 12,
                EXT2_IFLAGS_AFS_DIR          = 1 << 13,
                EXT2_IFLAGS_JOURNAL_DATA     = 1 << 14,
        } flags;
        uint32_t os_specific_1;
        uint32_t direct_blk_ptr[12];
        uint32_t single_indirect_blk_ptr;
        uint32_t double_indirect_blk_ptr;
        uint32_t triple_indirect_blk_ptr;
        uint32_t generation;
        uint32_t file_acl;
        union {
                uint32_t dir_acl;
                uint32_t size_file_higher_rev_dynamic;
        };
        uint32_t fragment_addr;
        uint8_t os_specific_2[12];
} __attribute__((packed));

struct ext2_dir_entry {
        uint32_t ino_num;
        uint16_t len;
        uint8_t name_len;
        enum ext2_filetype type;
        char name[];
} __attribute__((packed));

struct ext2_mount_info {
        uint32_t block_size;
        uint32_t inode_size;
        uint32_t blocks_per_group;
        uint32_t inodes_per_group;
        uint32_t first_data_block;
        uint32_t first_inode;
        uint32_t inodes_cnt;
        uint32_t blocks_cnt;
        uint32_t free_blocks_cnt;
        uint32_t free_inodes_cnt;
        uint32_t group_cnt;
        enum ext2_rev_lvl rev_lvl;
        struct ext2_bg_descriptor_table *bgdts;
        enum FLAG_ENUM {
                EXT2_MNT_FEAT_DIR_ENTRY    = 1 << 0,
                EXT2_MNT_FEAT_SPARSE_SUPER = 1 << 1,
                EXT2_MNT_FEAT_RW           = 1 << 2,
        } features;
};

struct ext2_vnode_info {
        struct ext2_inode inode;
        uint32_t inode_nr;
};

struct ext2_resource_values {
        uint16_t free_cnt;
        uint32_t start;
        uint32_t bitmap;
        uint32_t group;
        size_t free_offset_bgdt;
        size_t free_offset_mnt;
        size_t free_offset_sb;
        uint8_t should_break;
};

static enum vfs_err ext2_dir_lookup(struct vfs_node *node, const char *name,
                                    struct vfs_node **ret);
static enum vfs_err ext2_dir_read(struct vfs_node *node, size_t *idx,
                                  struct vfs_dir_entry **ret);
static enum vfs_err ext2_create(struct vfs_node *parent, const char *name,
                                enum vfs_filetype ft,
                                enum vfs_node_permissions perm,
                                struct vfs_node **ret);
static enum vfs_err ext2_remove(struct vfs_node *parent, const char *name,
                                struct vfs_node *child);
static enum vfs_err ext2_file_read(struct vfs_node *node, uint64_t offset,
                                   size_t size, void *buffer,
                                   size_t *bytes_read);
static enum vfs_err ext2_file_write(struct vfs_node *node, uint64_t offset,
                                    size_t size, const void *buffer,
                                    size_t *bytes_written);

static enum vfs_err ext2_free_resource(const struct vfs_mount *mnt,
                                       uint32_t res_id,
                                       enum ext2_resource_type type);

#endif
