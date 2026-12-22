#include "stdio.h"

#include <_helper.h>
#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <los/fs.h>
#include <los/handle.h>

#include "stdio_internal.h"

struct _FILE *stdin = &(struct _FILE){
    .handle = LOS_HANDLE_INVALID,
    .source = vga_source,
};
struct _FILE *stdout = &(struct _FILE){
    .handle = LOS_HANDLE_INVALID,
    .sink   = vga_sink,
};

static size_t vga_source(struct _FILE *stream, void *buff, size_t len,
                         size_t *bytes_read)
{
        if (!stream || !buff || !bytes_read)
                return 0;

        int (*func)();
        if (__is_defined(__is_libk))
                func = k_vga_source;
        if (__is_defined(__is_libc))
                func = c_vga_source;

        unsigned char *s = buff;
        size_t cnt       = 0;
        for (size_t i = 0; i < len; ++i) {
                int c = func();
                if (c == EOF)
                        return LOS_FS_ERR_GENERIC;
                s[i] = c;
                ++cnt;
        }

        *bytes_read = cnt;
        return 0;
}

static size_t vga_sink(struct _FILE *stream, const void *buff, size_t len,
                       size_t *bytes_written)
{
        if (!stream || !buff || !bytes_written)
                return 0;

        int (*func)(int c);
        if (__is_defined(__is_libk))
                func = k_vga_sink;
        if (__is_defined(__is_libc))
                func = c_vga_sink;

        const unsigned char *s = buff;
        size_t cnt             = 0;
        for (size_t i = 0; i < len; ++i) {
                if (func(s[i]) != s[i])
                        return LOS_FS_ERR_GENERIC;
                ++cnt;
        }

        *bytes_written = cnt;
        return 0;
}

static enum los_fs_err file_source(struct _FILE *stream, void *buff, size_t len,
                                   size_t *bytes_read)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;

        if (__is_defined(__is_libk))
                return k_fread(buff, len, stream->handle, bytes_read);
        if (__is_defined(__is_libc))
                return c_fread(buff, len, stream->handle, bytes_read);
}

static enum los_fs_err file_sink(struct _FILE *stream, const void *buff,
                                 size_t len, size_t *bytes_written)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;

        if (__is_defined(__is_libk))
                return k_fwrite(buff, len, stream->handle, bytes_written);
        if (__is_defined(__is_libc))
                return c_fwrite(buff, len, stream->handle, bytes_written);
}

static enum los_fs_err file_fseek(struct _FILE *stream, long offset,
                                  enum stdio_seek_origin origin)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;

        if (__is_defined(__is_libk))
                return k_fseek(stream->handle, offset, origin);
        if (__is_defined(__is_libc))
                return c_fseek(stream->handle, offset, origin);
}

static void parse_format(const char *restrict *restrict format,
                         struct stdio_format_type *fmt_type)
{
        *fmt_type       = (struct stdio_format_type){};
        const char *fmt = *format;
        // Detect flag
        for (;; ++fmt) {
                if (*fmt == '-')
                        fmt_type->flag |= FMT_LEFT_JUSTIFIED;
                else if (*fmt == '+')
                        fmt_type->flag |= FMT_LEADING_SIGN;
                else if (*fmt == ' ')
                        fmt_type->flag |= FMT_SPACE;
                else if (*fmt == '#')
                        fmt_type->flag |= FMT_ALTERNATE_FORM;
                else if (*fmt == '0')
                        fmt_type->flag |= FMT_PAD_0;
                else
                        break;
        }

        // Detect field width
        fmt_type->field_width = 1;
        if (*fmt == '*') {
                fmt_type->field_width = 0;
                ++fmt;
        } else if (isdigit(*fmt)) {
                char buff[4] = {};
                size_t i     = 0;
                for (i = 0; isdigit(*fmt); ++i, ++fmt)
                        buff[i] = *fmt;
                buff[i]               = '\0';
                fmt_type->field_width = atoi(buff);
        }

        // Detect precision
        fmt_type->precision = 0;
        if (*fmt == '.') {
                ++fmt;
                if (*fmt == '*') {
                        // fmt_type->precision = 0;
                        ++fmt;
                } else {
                        char buff[3];
                        for (size_t i = 0; isdigit(*fmt); ++i, ++fmt)
                                buff[i] = *fmt;
                        fmt_type->precision = atoi(buff);
                }
        }

        // Detect length modifier
        fmt_type->length = 0;
        switch (*fmt++) {
        case 'h':
                if (*fmt == 'h') {
                        fmt_type->length = sizeof(char);
                        ++fmt;
                } else {
                        fmt_type->length = sizeof(short int);
                }
                break;
        case 'l':
                if (*fmt == 'l') {
                        fmt_type->length = sizeof(long long int);
                        ++fmt;
                } else {
                        fmt_type->length = sizeof(long int);
                }
                break;
        case 'j':
                fmt_type->length = sizeof(intmax_t);
                break;
        case 'z':
                fmt_type->length = sizeof(size_t);
                break;
        case 'w': {
                // TODO(laburnumT): Support fast minumum width
                if (*fmt == 'f')
                        ++fmt;

                char buff[3];
                for (size_t i = 0; isdigit(*fmt); ++i, ++fmt)
                        buff[i] = *fmt;
                switch (atoi(buff)) {
                case 8:
                        fmt_type->length = sizeof(int8_t);
                        break;
                case 16:
                        fmt_type->length = sizeof(int16_t);
                        break;
                case 32:
                        fmt_type->length = sizeof(int32_t);
                        break;
                case 64:
                        fmt_type->length = sizeof(int64_t);
                        break;
                default:
                        unreachable();
                }
                break;
        }
        case 'L':
                fmt_type->length = sizeof(long double);
                break;
        default:
                --fmt;
                break;
        }

        switch (*fmt++) {
        case 'd':
        case 'i':
                fmt_type->conversion = CONV_SDEC;
                break;
        case 'u':
                fmt_type->conversion = CONV_UDEC;
                break;
        case 'b':
        case 'B':
                fmt_type->conversion = CONV_UBIN;
                break;
        case 'o':
                fmt_type->conversion = CONV_UOCT;
                break;
        case 'x':
                fmt_type->conversion = CONV_UHEX_LOW;
                break;
        case 'X':
                fmt_type->conversion = CONV_UHEX_UP;
                break;
        case 'c':
                fmt_type->conversion = CONV_CHAR;
                break;
        case 's':
                fmt_type->conversion = CONV_STR;
                break;
        case 'p':
                fmt_type->conversion = CONV_POINT;
                break;
        case '%':
                fmt_type->conversion = CONV_PERCENT;
                break;
        default:
                break;
        }

        if (fmt_type->length == 0) {
                if (fmt_type->conversion < CONV_POINT)
                        fmt_type->length = sizeof(int);
                else if (fmt_type->conversion == CONV_POINT)
                        fmt_type->length = sizeof(uintptr_t);
        }

        *format = fmt;
}

static void rev_string(char *restrict buff, size_t len)
{
        if (len == 0)
                len = strlen(buff);
        for (size_t i = 0; i < len / 2; ++i) {
                char tmp          = buff[i];
                buff[i]           = buff[len - i - 1];
                buff[len - i - 1] = tmp;
        }
}

#define stdio_get_larger_type(t1, t2)                                          \
        typeof(sizeof(t1) > sizeof(t2) ? (typeof(t1)){} /* NOLINT */           \
                                       : (typeof(t2)){})

#define intN_to_string(t)                                                      \
        static int t##_to_str(                                                 \
            struct buff *buff, const struct stdio_format_type *fmt, t val)     \
        {                                                                      \
                static const char set_table[] = {                              \
                    '0',                                                       \
                    '1',                                                       \
                    '2',                                                       \
                    '3',                                                       \
                    '4',                                                       \
                    '5',                                                       \
                    '6',                                                       \
                    '7',                                                       \
                    '8',                                                       \
                    '9',                                                       \
                    'a',                                                       \
                    'b',                                                       \
                    'c',                                                       \
                    'd',                                                       \
                    'e',                                                       \
                    'f',                                                       \
                };                                                             \
                uint8_t mod;                                                   \
                switch (fmt->conversion) {                                     \
                case CONV_SDEC:                                                \
                case CONV_UDEC:                                                \
                        mod = 10;                                              \
                        break;                                                 \
                case CONV_UHEX_LOW:                                            \
                case CONV_UHEX_UP:                                             \
                case CONV_POINT:                                               \
                        mod = 16;                                              \
                        break;                                                 \
                case CONV_UBIN:                                                \
                        mod = 2;                                               \
                        break;                                                 \
                default:                                                       \
                        unreachable();                                         \
                }                                                              \
                size_t cnt = 0;                                                \
                                                                               \
                if (!val) {                                                    \
                        buff->buff[0] = '0';                                   \
                        buff->buff[1] = '\0';                                  \
                        return 1;                                              \
                }                                                              \
                uint8_t is_neg = fmt->conversion == CONV_SDEC && val < 0;      \
                if (is_neg)                                                    \
                        val = -val;                                            \
                for (cnt = 0; val > 0; val /= mod) {                           \
                        if (cnt >= buff->size) {                               \
                                buff->size *= 2;                               \
                                buff->buff =                                   \
                                    realloc(buff->buff,                        \
                                            buff->size * sizeof(*buff->buff)); \
                        }                                                      \
                        buff->buff[cnt++] = set_table[val % mod];              \
                        if (fmt->conversion == CONV_UHEX_UP)                   \
                                buff->buff[cnt - 1] =                          \
                                    toupper(buff->buff[cnt - 1]);              \
                }                                                              \
                if (cnt + 2 >= buff->size) {                                   \
                        buff->size = cnt + 2;                                  \
                        buff->buff = realloc(                                  \
                            buff->buff, buff->size * sizeof(*buff->buff));     \
                }                                                              \
                if (is_neg)                                                    \
                        buff->buff[cnt++] = '-';                               \
                buff->buff[cnt] = '\0';                                        \
                rev_string(buff->buff, cnt);                                   \
                                                                               \
                return (int)cnt;                                               \
        }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wtype-limits"
intN_to_string(uint8_t);
intN_to_string(int8_t);
intN_to_string(uint16_t);
intN_to_string(int16_t);
intN_to_string(uint32_t);
intN_to_string(int32_t);
intN_to_string(uint64_t);
intN_to_string(int64_t);
#pragma GCC diagnostic pop

static int num_fmt_to_str(struct buff *buff,
                          const struct stdio_format_type *fmt, va_list *va)
{
        if (fmt->conversion == CONV_SDEC) {
                switch (fmt->length) {
                case sizeof(int64_t):
                        return int64_t_to_str(
                            buff,
                            fmt,
                            va_arg(*va, stdio_get_larger_type(int64_t, int)));
                case sizeof(int32_t):
                        return int32_t_to_str(
                            buff,
                            fmt,
                            va_arg(*va, stdio_get_larger_type(int32_t, int)));
                case sizeof(int16_t):
                        return int16_t_to_str(
                            buff,
                            fmt,
                            va_arg(*va, stdio_get_larger_type(int16_t, int)));
                case sizeof(int8_t):
                default:
                        return int8_t_to_str(buff, fmt, va_arg(*va, int));
                }
        }

        switch (fmt->length) {
        case sizeof(uint64_t):
                return uint64_t_to_str(
                    buff,
                    fmt,
                    va_arg(*va, stdio_get_larger_type(uint64_t, unsigned int)));
        case sizeof(uint32_t):
                return uint32_t_to_str(
                    buff,
                    fmt,
                    va_arg(*va, stdio_get_larger_type(uint32_t, unsigned int)));
        case sizeof(uint16_t):
                return uint16_t_to_str(
                    buff,
                    fmt,
                    va_arg(*va, stdio_get_larger_type(uint16_t, unsigned int)));
        case sizeof(uint8_t):
        default:
                return uint8_t_to_str(buff, fmt, va_arg(*va, unsigned int));
        }
}

static int fmt_to_str(struct buff *buff, const struct stdio_format_type *fmt,
                      va_list *va)
{
        size_t cnt = 0;

        if (fmt->conversion < CONV_CHAR)
                return num_fmt_to_str(buff, fmt, va);

        switch (fmt->conversion) {
        case CONV_CHAR:
                buff->buff[0] = (char)va_arg(*va, int);
                buff->buff[1] = '\0';
                return 1;
        case CONV_STR: {
                auto str = va_arg(*va, char *);
                auto len = strlen(str);
                if (len + 1 >= buff->size) {
                        buff->size = len + 1;
                        buff->buff = realloc(buff->buff,
                                             buff->size * sizeof(*buff->buff));
                }
                strcpy(buff->buff, str);
                return (int)len;
        }
        default:
                unreachable();
        }

        return (int)cnt;
}

int fputc(int c, struct _FILE *stream)
{
        if (!stream || !stream->sink)
                return EOF;
        unsigned char cpy = c;
        size_t n_written  = 0;
        stream->sink(stream, &cpy, sizeof(cpy), &n_written);
        if (n_written == sizeof(cpy))
                return c;
        return EOF;
}

int putc(int c, struct _FILE *stream)
{
        return fputc(c, stream);
}

int putchar(int c)
{
        return fputc(c, stdout);
}

int fgetc(struct _FILE *stream)
{
        if (!stream)
                return EOF;
        int c = 0;
        if (los_fread(&c, 1, stream, &(size_t){}))
                return EOF;
        return c;
}

int getc(struct _FILE *stream)
{
        return fgetc(stream);
}

int getchar(void)
{
        return fgetc(stdin);
}

int ungetc(int c, struct _FILE *stream)
{
        if (!stream || c == EOF)
                return EOF;
        if (stream->pushback_pos >=
            sizeof(stream->pushback) / sizeof(*stream->pushback))
                return EOF;

        stream->pushback[stream->pushback_pos++] = (unsigned char)c;
        return (int)(unsigned char)c;
}

enum los_fs_err los_fread(void *restrict ptr, size_t size,
                          struct _FILE *restrict stream, size_t *bytes_read)
{
        if (!stream || !ptr || !bytes_read)
                return LOS_FS_ERR_INVALID_ARG;
        if (size > stream->pushback_pos && !stream->source)
                return LOS_FS_ERR_NOT_SUPPORTED;

        *bytes_read = 0;
        for (size_t i = 0; stream->pushback_pos; ++i) {
                if (!size)
                        return LOS_FS_ERR_OK;
                unsigned char *buff = ptr;
                buff[i]             = stream->pushback[--stream->pushback_pos];
                --size;
                ++*bytes_read;
        }

        size_t n_read = 0;
        auto err      = stream->source(
            stream, (unsigned char *)ptr + *bytes_read, size, &n_read);
        if (err)
                return err;

        *bytes_read += n_read;
        return LOS_FS_ERR_OK;
}

enum los_fs_err los_fwrite(const void *restrict ptr, size_t size,
                           struct _FILE *restrict stream, size_t *bytes_written)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;
        if (!stream->sink)
                return LOS_FS_ERR_NOT_SUPPORTED;

        return stream->sink(stream, ptr, size, bytes_written);
}

size_t fread(void *restrict ptr, size_t size, size_t nmemb,
             struct _FILE *restrict stream)
{
        size_t ret;
        if (los_fread(ptr, size * nmemb, stream, &ret))
                return 0;
        return ret / size;
}

int fputs(const char *restrict s, struct _FILE *restrict stream)
{
        if (!stream || !stream->sink)
                return EOF;
        for (; *s; ++s) {
                if (fputc(*s, stream) != *s)
                        return EOF;
        }
        if (fputc('\n', stream) != '\n')
                return EOF;
        return 0;
}

int puts(const char *s)
{
        return fputs(s, stdout);
}

int vfprintf(struct _FILE *restrict stream, const char *restrict format,
             va_list arg)
{
        static struct buff buff = {};
        if (!buff.buff) {
                buff.size = 100;
                buff.buff = malloc(buff.size * sizeof(*buff.buff));
        }
        size_t cnt = 0;
        for (cnt = 0; *format; ++format) {
                if (*format != '%') {
                        size_t bytes_written = 0;
                        size_t err =
                            stream->sink(stream, format, 1, &bytes_written);
                        if (err)
                                return (int)cnt;
                        cnt += bytes_written;
                        continue;
                }
                ++format;
                struct stdio_format_type fmt_type = {};
                parse_format(&format, &fmt_type);
                --format;
                if (fmt_type.conversion == CONV_PERCENT) {
                        size_t bytes_written = 0;
                        size_t err           = stream->sink(
                            stream, &(char){'%'}, 1, &bytes_written);
                        if (err)
                                return (int)cnt;
                        cnt += bytes_written;
                        continue;
                }
                size_t len           = fmt_to_str(&buff, &fmt_type, &arg);
                size_t bytes_written = 0;
                enum los_fs_err err =
                    stream->sink(stream, buff.buff, len, &bytes_written);
                if (err)
                        return (int)cnt;
                cnt += bytes_written;
        }

        return (int)cnt;
}

int vprintf(const char *restrict format, va_list arg)
{
        return vfprintf(stdout, format, arg);
}

int fprintf(struct _FILE *stream, const char *restrict format, ...)
{
        va_list arg;
        va_start(arg, format);

        int cnt = vfprintf(stream, format, arg);

        va_end(arg);

        return cnt;
}

int printf(const char *restrict format, ...)
{
        va_list arg;
        va_start(arg, format);

        int cnt = vprintf(format, arg);

        va_end(arg);

        return cnt;
}

static enum los_fs_err los_fopen_internal(const char *restrict filename,
                                          enum los_fs_mode mode,
                                          struct _FILE **ret)
{
        if (!filename || !ret)
                return LOS_FS_ERR_INVALID_ARG;

        los_handle_t h;
        if (__is_defined(__is_libc)) {
                auto err = c_fopen(filename, mode, &h);
                if (err)
                        return err;
        }
        if (__is_defined(__is_libk)) {
                auto err = k_fopen(filename, mode, &h);
                if (err)
                        return err;
        }

        if (h == LOS_HANDLE_INVALID)
                return LOS_FS_ERR_GENERIC;

        struct _FILE *fp = malloc(sizeof(*fp));
        if (!fp) {
                los_handle_close(h);
                return LOS_FS_ERR_NO_MEMORY;
        }
        *fp = (struct _FILE){
            .handle = h,
            .source = file_source,
            .sink   = file_sink,
            .fseek  = file_fseek,
        };

        *ret = fp;

        return LOS_FS_ERR_OK;
}

enum los_fs_err los_fopen(const char *restrict filename,
                          const char *restrict mode, struct _FILE **ret)
{
        enum los_fs_mode los_mode = 0;
        if (!strcmp(mode, "r") || !strcmp(mode, "rb"))
                los_mode = LOS_FS_MODE_READ;
        else if (!strcmp(mode, "w") || !strcmp(mode, "wb"))
                los_mode = LOS_FS_MODE_WRITE | LOS_FS_MODE_TRUNC_OR_CREATE;
        else if (!strcmp(mode, "wx") || !strcmp(mode, "wbx"))
                los_mode = LOS_FS_MODE_WRITE | LOS_FS_MODE_MUST_CREATE;
        else if (!strcmp(mode, "a") || !strcmp(mode, "ab"))
                los_mode = LOS_FS_MODE_APPEND | LOS_FS_MODE_CAN_CREATE;
        else if (!strcmp(mode, "r+") || !strcmp(mode, "r+b") ||
                 !strcmp(mode, "rb+"))
                los_mode = LOS_FS_MODE_READ | LOS_FS_MODE_WRITE;
        else if (!strcmp(mode, "w+") || !strcmp(mode, "w+b") ||
                 !strcmp(mode, "wb+"))
                los_mode = LOS_FS_MODE_READ | LOS_FS_MODE_WRITE |
                           LOS_FS_MODE_TRUNC_OR_CREATE;
        else if (!strcmp(mode, "w+x") || !strcmp(mode, "w+bx") ||
                 !strcmp(mode, "wb+x"))
                los_mode = LOS_FS_MODE_READ | LOS_FS_MODE_WRITE |
                           LOS_FS_MODE_MUST_CREATE;
        else if (!strcmp(mode, "a+") || !strcmp(mode, "a+b") ||
                 !strcmp(mode, "ab+"))
                los_mode = LOS_FS_MODE_READ | LOS_FS_MODE_APPEND |
                           LOS_FS_MODE_MUST_CREATE;

        return los_fopen_internal(filename, los_mode, ret);
}

struct _FILE *fopen(const char *restrict filename, const char *restrict mode)
{
        if (!mode)
                return nullptr;

        struct _FILE *fp;
        if (los_fopen(filename, mode, &fp))
                return nullptr;

        return fp;
}

enum los_fs_err los_fseek(struct _FILE *stream, long offset,
                          enum stdio_seek_origin origin)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;
        if (!stream->fseek)
                return LOS_FS_ERR_NOT_SUPPORTED;

        auto err = stream->fseek(stream, offset, origin);
        if (err)
                return err;
        stream->pushback_pos = 0;
        return LOS_FS_ERR_OK;
}

int fseek(struct _FILE *stream, long int offset, int origin)
{
        return los_fseek(stream, offset, origin);
}

void rewind(struct _FILE *stream)
{
        los_fseek(stream, 0, SEEK_SET);
}

enum los_fs_err los_fclose(struct _FILE *stream)
{
        if (!stream)
                return LOS_FS_ERR_INVALID_ARG;

        switch (los_handle_close(stream->handle)) {
        case LOS_HANDLE_ERR_OK:
                break;
        case LOS_HANDLE_ERR_RIGHTS:
                return LOS_FS_ERR_RIGHTS;
        case LOS_HANDLE_ERR_GENERIC:
        case LOS_HANDLE_ERR_INVALID_HANDLE:
        case LOS_HANDLE_ERR_TYPE:
        case LOS_HANDLE_ERR_INVALID_ARG:
                return LOS_FS_ERR_GENERIC;
        }
        stream->handle = LOS_HANDLE_INVALID;
        free(stream);
        return LOS_FS_ERR_OK;
}

int fclose(struct _FILE *stream)
{
        if (los_fclose(stream))
                return EOF;

        return 0;
}

enum los_fs_err los_file_remove(const char *restrict path)
{
        if (!path)
                return LOS_FS_ERR_INVALID_ARG;
        if (__is_defined(__is_libc))
                return c_file_remove(path);
        if (__is_defined(__is_libk))
                return k_file_remove(path);
}

enum los_fs_err los_dir_create(const char *restrict path, struct los_dir **dir)
{
        if (!path || !dir)
                return LOS_FS_ERR_INVALID_ARG;

        los_handle_t h;
        enum los_fs_err err;
        if (__is_defined(__is_libc))
                err = c_dir_create(path, &h);
        if (__is_defined(__is_libk))
                err = k_dir_create(path, &h);

        if (err)
                return err;

        if (h == LOS_HANDLE_INVALID)
                return LOS_FS_ERR_GENERIC;

        *dir = malloc(sizeof(**dir));
        if (!*dir) {
                los_dir_remove(path);
                los_handle_close(h);
                return LOS_FS_ERR_NO_MEMORY;
        }
        (*dir)->handle = h;
        return LOS_FS_ERR_OK;
}

enum los_fs_err los_dir_remove(const char *restrict path)
{
        if (!path)
                return LOS_FS_ERR_INVALID_ARG;
        if (__is_defined(__is_libc))
                return c_dir_remove(path);
        if (__is_defined(__is_libk))
                return k_dir_remove(path);
}

enum los_fs_err los_dir_open(const char *restrict path, enum los_fs_mode mode,
                             struct los_dir **dir)
{
        if (!path || !dir)
                return LOS_FS_ERR_INVALID_ARG;

        los_handle_t h;
        if (__is_defined(__is_libc)) {
                auto err = c_dir_open(path, mode, &h);
                if (err)
                        return err;
        }
        if (__is_defined(__is_libk)) {
                auto err = k_dir_open(path, mode, &h);
                if (err)
                        return err;
        }

        if (h == LOS_HANDLE_INVALID)
                return LOS_FS_ERR_GENERIC;

        *dir = malloc(sizeof(**dir));
        if (!*dir) {
                los_handle_close(h);
                return LOS_FS_ERR_NO_MEMORY;
        }
        (*dir)->handle = h;
        return LOS_FS_ERR_OK;
}

enum los_fs_err los_dir_close(struct los_dir *dir)
{
        if (!dir)
                return LOS_FS_ERR_INVALID_ARG;

        switch (los_handle_close(dir->handle)) {
        case LOS_HANDLE_ERR_OK:
                break;
        case LOS_HANDLE_ERR_RIGHTS:
                return LOS_FS_ERR_RIGHTS;
        case LOS_HANDLE_ERR_GENERIC:
        case LOS_HANDLE_ERR_INVALID_HANDLE:
        case LOS_HANDLE_ERR_TYPE:
        case LOS_HANDLE_ERR_INVALID_ARG:
                return LOS_FS_ERR_GENERIC;
        }
        dir->handle = LOS_HANDLE_INVALID;
        free(dir);
        return LOS_FS_ERR_OK;
}

enum los_fs_err los_dir_read(struct los_dir *dir, struct los_dir_entry *entry,
                             size_t n)
{
        if (!dir)
                return LOS_FS_ERR_INVALID_ARG;

        if (__is_defined(__is_libk))
                return k_dir_read(dir->handle, entry);
        if (__is_defined(__is_libc))
                return c_dir_read(dir->handle, entry, n);
}

los_handle_t los_file_get_handle(struct _FILE *fp)
{
        if (!fp)
                return LOS_HANDLE_INVALID;
        return fp->handle;
}

void stdio_init(los_handle_t in, los_handle_t out)
{
        if (in != LOS_HANDLE_INVALID) {
                stdin->handle = in;
                stdin->source = file_source;
        }

        if (out != LOS_HANDLE_INVALID) {
                stdout->handle = out;
                stdout->sink   = file_sink;
        }
}
