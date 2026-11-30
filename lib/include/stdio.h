#ifndef LOS_LIB_STDIO_H
#define LOS_LIB_STDIO_H

#include <stdarg.h>
#include <stddef.h>
#include <types/file.h>

#include <los/file.h>

#define EOF (-1)

enum los_file_err los_fopen(const char *restrict filename,
                            enum los_file_rights rights, FILE **fp);
FILE *fopen(const char *restrict filename, const char *restrict mode);
enum los_file_err los_fclose(struct _FILE *stream);
int fclose(FILE *stream);
enum los_file_err los_fread(void *restrict ptr, size_t size,
                            struct _FILE *restrict stream, size_t *bytes_read);
size_t fread(void *restrict ptr, size_t size, size_t nmemb,
             struct _FILE *restrict stream);
int fgetc(struct _FILE *stream);

int putchar(int c);
int puts(const char *s);
int vprintf(const char *restrict format, va_list arg);
int printf(const char *restrict format, ...);
int getchar(void);

#endif
