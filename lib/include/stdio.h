#ifndef LOS_LIB_STDIO_H
#define LOS_LIB_STDIO_H

#include <stdarg.h>
#include <stddef.h>
#include <types/file.h>

#define EOF (-1)

enum stdio_seek_origin : int {
        SEEK_SET,
        SEEK_CUR,
        SEEK_END,
};

extern FILE *stdin;
extern FILE *stdout;

int fseek(FILE *stream, long int offset, int origin);
void rewind(FILE *stream);

int ungetc(int c, struct _FILE *stream);

FILE *fopen(const char *restrict filename, const char *restrict mode);
int fclose(FILE *stream);
size_t fread(void *restrict ptr, size_t size, size_t nmemb,
             FILE *restrict stream);

int fgetc(FILE *stream);
int getc(FILE *stream);
int getchar(void);

int fputc(int c, FILE *stream);
int putc(int c, FILE *stream);
int putchar(int c);

int fputs(const char *restrict s, FILE *restrict stream);
int puts(const char *s);

int vfprintf(FILE *stream, const char *restrict format, va_list arg);
int vprintf(const char *restrict format, va_list arg);
int fprintf(FILE *stream, const char *restrict format, ...);
int printf(const char *restrict format, ...);

#endif
