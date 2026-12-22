#ifndef LSH_LEX_H
#define LSH_LEX_H

#include <stddef.h>
#include <stdint.h>

#include "lsh.h"

enum token_type {
        WORD_LT,
        ASSIGNMENT_WORD_LT,
        NAME_TT,
        NEWLINE_LT,
        IO_NUMBER_LT,
        EQUAL_LT,
        REDIRECT_IN_LT,
        REDIRECT_OUT_LT,
        REDIRECT_OUT_APPEND_LT,
};

struct tokens {
        size_t len, size;
        struct lex_element {
                enum token_type token_t;
                char *str;
                union {
                        int64_t i_val;
                };
        } *elements;
};

struct tokens *lex(struct buff *buff);
void tokens_free(struct tokens *tl);

#endif
