#ifndef LOS_LIB_STDIO_INTERNAL_H
#define LOS_LIB_STDIO_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <los/fs.h>
#include <los/handle.h>

struct _FILE {
        los_handle_t handle;
        size_t pushback_pos;
        unsigned char pushback[4];
        size_t (*source)(struct _FILE *stream, void *buff, size_t len,
                         size_t *bytes_read);
        size_t (*sink)(struct _FILE *stream, const void *buff, size_t len,
                       size_t *bytes_written);
        size_t (*fseek)(struct _FILE *stream, long offset,
                        enum stdio_seek_origin origin);
};

struct los_dir {
        los_handle_t handle;
};

enum los_fs_err k_fseek(los_handle_t handle, long offset,
                        enum stdio_seek_origin origin);
enum los_fs_err k_fopen(const char *restrict filename, enum los_fs_mode mode,
                        los_handle_t *out_handle);
enum los_fs_err k_file_remove(const char *restrict path);
enum los_fs_err k_fread(void *restrict ptr, size_t size, los_handle_t handle,
                        size_t *bytes_read);
enum los_fs_err k_fwrite(const void *restrict ptr, size_t size,
                         los_handle_t handle, size_t *bytes_read);
enum los_fs_err k_dir_create(const char *restrict path,
                             los_handle_t *out_handle);
enum los_fs_err k_dir_open(const char *restrict path, enum los_fs_mode mode,
                           los_handle_t *out_handle);
enum los_fs_err k_dir_remove(const char *restrict path);
enum los_fs_err k_dir_read(los_handle_t handle, struct los_dir_entry *entry);

enum los_fs_err c_fseek(los_handle_t handle, long offset,
                        enum stdio_seek_origin origin);
enum los_fs_err c_fopen(const char *restrict filename, enum los_fs_mode mode,
                        los_handle_t *out_handle);
enum los_fs_err c_file_remove(const char *restrict path);
enum los_fs_err c_fread(void *restrict ptr, size_t size, los_handle_t handle,
                        size_t *bytes_read);
enum los_fs_err c_fwrite(const void *restrict ptr, size_t size,
                         los_handle_t handle, size_t *bytes_read);
enum los_fs_err c_dir_create(const char *restrict path,
                             los_handle_t *out_handle);
enum los_fs_err c_dir_open(const char *restrict path, enum los_fs_mode mode,
                           los_handle_t *out_handle);
enum los_fs_err c_dir_remove(const char *restrict path);
enum los_fs_err c_dir_read(los_handle_t handle, struct los_dir_entry *entry,
                           size_t n);

int k_vga_sink(int c);
int k_vga_source(void);
int c_vga_sink(int c);
int c_vga_source(void);

static size_t vga_source(struct _FILE *stream, void *buff, size_t len,
                         size_t *bytes_read);
static size_t vga_sink(struct _FILE *stream, const void *buff, size_t len,
                       size_t *bytes_written);
static enum los_fs_err file_source(struct _FILE *stream, void *buff, size_t len,
                                   size_t *bytes_read);
static enum los_fs_err file_sink(struct _FILE *stream, const void *buff,
                                 size_t len, size_t *bytes_written);

enum : uint8_t {
        FMT_LEFT_JUSTIFIED = 0x1 << 0,
        FMT_LEADING_SIGN   = 0x1 << 1,
        FMT_SPACE          = 0x1 << 2,
        FMT_ALTERNATE_FORM = 0x1 << 3,
        FMT_PAD_0          = 0x1 << 4,
};

struct stdio_format_type {
        uint8_t flag;
        uint8_t field_width;
        uint8_t precision;
        uint8_t length;
        enum stdio_conv_format : uint8_t {
                CONV_SDEC,
                CONV_UBIN,
                CONV_UOCT,
                CONV_UDEC,
                CONV_UHEX_LOW,
                CONV_UHEX_UP,
                CONV_POINT,
                CONV_CHAR,
                CONV_STR,
                CONV_PERCENT,
                // TODO(laburnumT): Support floats
        } conversion;
};

struct buff {
        size_t size;
        char *buff;
};

#endif
