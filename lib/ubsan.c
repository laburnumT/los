#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct ubsan_loc {
        const char *file;
        uint32_t line;
        uint32_t column;
};

struct ubsan_type {
        uint16_t kind;
        uint16_t info;
        char name[];
};

struct ubsan_out_of_bounds {
        struct ubsan_loc loc;
        struct ubsan_type *array_type;
        struct ubsan_type *index_type;
};

struct ubsan_shift_out_of_bounds {
        struct ubsan_loc loc;
        struct ubsan_type *lhs_type;
        struct ubsan_type *rhs_type;
};

struct ubsan_type_mismatch {
        struct ubsan_loc loc;
        struct ubsan_type *type;
        unsigned char log_alignment;
        unsigned char type_check_kind;
};

struct ubsan_unreachable {
        struct ubsan_loc loc;
};

struct ubsan_invalid_builtin {
        struct ubsan_loc loc;
        unsigned char kind;
};

static void ubsan_exit(const struct ubsan_loc *loc, const char *msg, ...)
{
        printf("(%s:%u): ", loc->file, loc->line);
        va_list arg;
        va_start(arg, msg);
        vprintf(msg, arg);
        va_end(arg);
        puts("");
        exit(EXIT_FAILURE);
}

void __ubsan_handle_invalid_builtin(struct ubsan_invalid_builtin *data)
{
        ubsan_exit(&data->loc, "UBSan: invalid builtin");
}

void __ubsan_handle_builtin_unreachable(struct ubsan_unreachable *data)
{
        ubsan_exit(&data->loc, "UBSan: unreachable reached");
}

void __ubsan_handle_out_of_bounds(struct ubsan_out_of_bounds *data,
                                  uintptr_t index)
{
        ubsan_exit(&data->loc, "UBSan: array out of bounds.\nIndex %zu", index);
}

void __ubsan_handle_shift_out_of_bounds(struct ubsan_shift_out_of_bounds *data,
                                        uintptr_t lhs, uintptr_t rhs)
{
        ubsan_exit(&data->loc, "UBSan: shift out of bounds");
}

void __ubsan_handle_type_mismatch_v1(struct ubsan_type_mismatch *data,
                                     uintptr_t ptr)
{
        if (!ptr)
                ubsan_exit(&data->loc, "UBSan: null pointer dereference");
        else if (data->log_alignment &&
                 (ptr & ((1UL << data->log_alignment) - 1)))
                ubsan_exit(&data->loc, "UBSan: misaligned pointer");
        else
                ubsan_exit(&data->loc, "UBSan: type mismatch");
}

void __ubsan_handle_negate_overflow(struct ubsan_loc *loc, void *old_value_raw)
{
        ubsan_exit(loc, "UBSan: negate overflow");
}

void __ubsan_handle_add_overflow(void *data, uintptr_t lhs, uintptr_t rhs)
{
        struct ubsan_loc *loc = data;
        ubsan_exit(loc, "UBSan: signed integer add overflow");
}

void __ubsan_handle_sub_overflow(void *data, uintptr_t lhs, uintptr_t rhs)
{
        struct ubsan_loc *loc = data;
        ubsan_exit(loc, "UBSan: signed integer sub overflow");
}

void __ubsan_handle_mul_overflow(void *data, uintptr_t lhs, uintptr_t rhs)
{
        struct ubsan_loc *loc = data;
        ubsan_exit(loc, "UBSan: signed integer mul overflow");
}

void __ubsan_handle_divrem_overflow(void *data, uintptr_t lhs, uintptr_t rhs)
{
        struct ubsan_loc *loc = data;
        ubsan_exit(loc, "UBSan: division by zero or overflow");
}

void __ubsan_handle_pointer_overflow(void *data, uintptr_t base,
                                     uintptr_t result)
{
        struct ubsan_loc *loc = data;
        ubsan_exit(loc, "UBSan: pointer overflow");
}
