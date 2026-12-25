#ifndef LOS_LIB_STDLIB_H
#define LOS_LIB_STDLIB_H

#include <stddef.h>

enum los_exit_code : int {
        LOS_EXIT_OK = 0,
        LOS_EXIT_ERR,
        LOS_EXIT_SEGFAULT,
};

#define EXIT_SUCCESS LOS_EXIT_OK
#define EXIT_FAILURE LOS_EXIT_ERR

int atoi(const char *nptr);
long int strtol(const char *restrict nptr, char **restrict endptr, int base);
unsigned long int strtoul(const char *restrict nptr, char **restrict endptr,
                          int base);
long long strtoll(const char *restrict nptr, char **restrict endptr, int base);
unsigned long long strtoull(const char *restrict nptr, char **restrict endptr,
                            int base);

#if defined(__is_libk) || defined(__is_kernel)
        #include <mm/mm.h>

void *k_malloc(size_t size, enum mm_gp flags);
void *k_realloc(void *ptr, size_t size, enum mm_gp flags);
#endif

void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void free(void *ptr);

[[noreturn]] void exit(int status);

#endif
