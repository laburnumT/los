#ifndef LOS_LIB_STDIO_H
#define LOS_LIB_STDIO_H

#include <stdarg.h>
#include <stddef.h>
#include <types/file.h>

#define EOF (-1)

FILE *fopen(const char *restrict filename, const char *restrict mode);
int fclose(FILE *stream);
size_t fread(void *restrict ptr, size_t size, size_t nmemb,
             struct _FILE *restrict stream);
int fgetc(struct _FILE *stream);

int putchar(int c);
int puts(const char *s);
int vprintf(const char *restrict format, va_list arg);
int printf(const char *restrict format, ...);
int getchar(void);

#endif
