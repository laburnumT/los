#include "stdlib.h"

#include <mm/mm.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "_helper.h"

#ifdef __is_libk
        #include <kernel/mm.h>
#endif

void *c_mm_alloc_pages(size_t cnt, enum mm_gp attributes);

struct mm_header {
        struct mm_header *next;
#ifdef __is_libk
        enum mm_gp flags;
#endif
        size_t size;
        alignas(max_align_t) char memory[];
};

static struct mm_header free_base = {
    .next = &free_base,
    .size = 0,
};

static constexpr size_t HEADER_SIZE =
    ALIGN_UP(sizeof(struct mm_header), alignof(max_align_t));

static struct mm_header *get_header(void *ptr)
{
        return (struct mm_header *)((char *)ptr - HEADER_SIZE);
}

#ifdef __is_libk
static void set_flags(struct mm_header *h, enum mm_gp flags)
{
        h->flags = flags;
}
static uint8_t flags_match(struct mm_header *h, enum mm_gp flags)
{
        return h->flags == flags;
}
static uint8_t header_flags_match(struct mm_header *h1, struct mm_header *h2)
{
        return h1->flags == h2->flags;
}
#else
static void set_flags(struct mm_header *h, enum mm_gp flags)
{
        (void)h;
        (void)flags;
}
static uint8_t flags_match(struct mm_header *h, enum mm_gp flags)
{
        (void)h;
        (void)flags;
        return 1;
}
static uint8_t header_flags_match(struct mm_header *h1, struct mm_header *h2)
{
        (void)h1;
        (void)h2;
        return 1;
}
static void *mm_alloc_pages(size_t cnt, enum mm_gp attributes)
{
        (void)attributes;
        (void)cnt;
        return nullptr;
}
#endif

static void *alloc_pages(size_t cnt, enum mm_gp attributes)
{
        if (__is_defined(__is_libk))
                return mm_alloc_pages(cnt, attributes);
        if (__is_defined(__is_libc))
                return c_mm_alloc_pages(cnt, attributes);
}

static uint8_t get_mem(size_t size, enum mm_gp flags)
{
        size += HEADER_SIZE;
        size_t pages          = (size - 1) / 0x1000 + 1;
        size                  = pages * 0x1000;
        struct mm_header *ret = alloc_pages(pages, flags);
        if (ret == nullptr)
                return 1;

        set_flags(ret, flags);
        ret->size = size - HEADER_SIZE;
        free(ret->memory);
        return 0;
}

static void *_malloc(size_t size, enum mm_gp flags)
{
        if (!size)
                return nullptr;

        size = ALIGN_UP(size, alignof(max_align_t));
        for (struct mm_header *h = free_base.next, *prev = &free_base;;
             prev = h, h = h->next) {
                if (h->size >= size && flags_match(h, flags)) {
                        if (h->size == size) {
                                prev->next = h->next;
                                return h->memory;
                        }
                        if (h->size >= size + HEADER_SIZE) {
                                h->size -= size + HEADER_SIZE;
                                h       = (typeof(h))(h->memory + h->size);
                                h->size = size;
                                set_flags(h, flags);
                                return h->memory;
                        }
                }
                if (h->next == &free_base) {
                        if (get_mem(size, flags))
                                return nullptr;
                        h = &free_base;
                }
        }
}

void *k_malloc(size_t size, enum mm_gp flags)
{
        return _malloc(size, flags);
}

void *malloc(size_t size)
{
        enum mm_gp flags = MM_GP_RW;
        if (__is_defined(__is_libk))
                return _malloc(size, flags | MM_GP_KERNEL);
        if (__is_defined(__is_libc))
                return _malloc(size, flags | MM_GP_USER);
}

void *calloc(size_t nmemb, size_t size)
{
        if (!nmemb || !size || SIZE_MAX / size < nmemb)
                return nullptr;

        void *ret = malloc(nmemb * size);
        if (ret)
                memset(ret, 0, nmemb * size);
        return ret;
}

// TODO(laburnumT): Don't find new space if current space can be expanded
static void *_realloc(void *ptr, size_t size, enum mm_gp flags)
{
        if (!ptr)
                return malloc(size);

        struct mm_header *h = get_header(ptr);
        if (h->size >= size)
                return nullptr;

        void *new_ptr = _malloc(size, flags);
        if (!new_ptr)
                return nullptr;

        memcpy(new_ptr, h->memory, h->size);
        free(h->memory);
        return new_ptr;
}

void *k_realloc(void *ptr, size_t size, enum mm_gp flags)
{
        return _realloc(ptr, size, flags);
}

void *realloc(void *ptr, size_t size)
{
        enum mm_gp flags = MM_GP_RW;
        if (__is_defined(__is_libk))
                return _realloc(ptr, size, flags | MM_GP_KERNEL);
        if (__is_defined(__is_libc))
                return _realloc(ptr, size, flags | MM_GP_USER);
}

void free(void *ptr)
{
        if (!ptr)
                return;

        struct mm_header *h = get_header(ptr);
        size_t h_size       = h->size + HEADER_SIZE;
        uintptr_t addr      = (uintptr_t)h;
        if (free_base.next == &free_base) {
                free_base.next = h;
                h->next        = &free_base;
                return;
        }
        for (struct mm_header *header = free_base.next, *prev = &free_base;
             header != &free_base;
             prev = header, header = header->next) {
                // Left insert
                if (addr + h_size < (uintptr_t)header ||
                    (addr + h_size == (uintptr_t)header &&
                     !header_flags_match(h, header))) {
                        prev->next = h;
                        h->next    = header;
                        return;
                }

                // Left join
                if (addr + h_size == (uintptr_t)header) {
                        h->next    = header->next;
                        prev->next = h;
                        h->size += header->size + HEADER_SIZE;
                        return;
                }

                // Right join
                if ((uintptr_t)header->memory + header->size == addr &&
                    header_flags_match(h, header)) {
                        header->size += h_size;
                        // Left join
                        auto next = header->next;
                        if (next != &free_base &&
                            (uintptr_t)header->memory + header->size ==
                                (uintptr_t)next &&
                            header_flags_match(header, next)) {
                                header->size += next->size + HEADER_SIZE;
                                header->next = next->next;
                        }
                        return;
                }

                // Right insert
                if (header->next == &free_base) {
                        header->next = h;
                        h->next      = &free_base;
                        return;
                }
        }
        puts("Error freeing memory");
}
