#ifndef LOS_LIB_FS_H
#define LOS_LIB_FS_H

#include <_helper.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <los/handle.h>

struct los_dir;

enum los_fs_err : size_t {
        LOS_FS_ERR_OK = 0,
        LOS_FS_ERR_GENERIC,
        LOS_FS_ERR_INVALID_ARG,
        LOS_FS_ERR_NO_MEMORY,
        LOS_FS_ERR_RIGHTS,
        LOS_FS_ERR_TYPE,
        LOS_FS_ERR_NOT_FOUND,
        LOS_FS_ERR_ALREADY_EXISTS,
        LOS_FS_ERR_NOT_SUPPORTED,
        LOS_FS_ERR_NOT_EMPTY,
        LOS_FS_ERR_INVALID_MODE,
        LOS_FS_ERR_OUT_OF_RANGE,
};

enum los_fs_filetype : uint8_t {
        LOS_FS_FT_FILE,
        LOS_FS_FT_DIR,
        LOS_FS_FT_HARD_LINK,
        LOS_FS_FT_SYM_LINK,
};

enum FLAG_ENUM los_fs_mode : uint32_t {
        LOS_FS_MODE_READ            = 0x1 << 0,
        LOS_FS_MODE_WRITE           = 0x1 << 1,
        LOS_FS_MODE_TRUNC           = 0x1 << 2,
        LOS_FS_MODE_MUST_CREATE     = 0x1 << 3,
        LOS_FS_MODE_APPEND          = 0x1 << 4,
        LOS_FS_MODE_TRUNC_OR_CREATE = 0x1 << 5,
        LOS_FS_MODE_CAN_CREATE      = 0x1 << 6,
};

struct los_dir_entry {
        enum los_fs_filetype type;
        char *name;
};

enum los_fs_err los_fopen(const char *restrict filename,
                          const char *restrict mode, FILE **fp);
enum los_fs_err los_file_remove(const char *restrict path);
enum los_fs_err los_fclose(FILE *stream);
enum los_fs_err los_fread(void *restrict ptr, size_t size,
                          FILE *restrict stream, size_t *bytes_read);
enum los_fs_err los_fwrite(const void *restrict ptr, size_t size,
                           FILE *restrict stream, size_t *bytes_written);

enum los_fs_err los_dir_open(const char *path, enum los_fs_mode mode,
                             struct los_dir **dir);
enum los_fs_err los_dir_create(const char *restrict path, struct los_dir **dir);
enum los_fs_err los_dir_remove(const char *restrict path);
enum los_fs_err los_dir_close(struct los_dir *dir);
enum los_fs_err los_dir_read(struct los_dir *dir, struct los_dir_entry *entry,
                             size_t n);

los_handle_t los_file_get_handle(FILE *fp);

#endif
