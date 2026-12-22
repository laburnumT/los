#include "lex.h"

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lsh.h"

static void tl_append(struct tokens *tl, struct lex_element elem)
{
        if (tl->len == tl->size) {
                tl->size *= 2;
                tl->elements =
                    realloc(tl->elements, tl->size * sizeof(*tl->elements));
        }
        tl->elements[tl->len++] = elem;
}

static struct lex_element lex_digit(struct buff *buff, size_t *idx)
{
        struct lex_element ret = {.token_t = WORD_LT, .i_val = 0};
        size_t i;
        for (i = *idx; isdigit(buff->data[i]); ++i) {
                ret.i_val *= 10;
                ret.i_val += buff->data[i] - '0';
        }
        size_t size = i - *idx;
        ret.str     = malloc(size * sizeof(*ret.str));
        memcpy(ret.str, buff->data + *idx, size * sizeof(*ret.str));
        ret.str[size - 1] = '\0';

        *idx = i;

        return ret;
}

static struct lex_element lex_word(struct buff *buff, size_t *idx)
{
        struct lex_element ret = {.token_t = WORD_LT};
        size_t i;
        for (i = 0;
             isalnum(buff->data[*idx + i]) || buff->data[*idx + i] == '_' ||
             buff->data[*idx + i] == '/' || buff->data[*idx + i] == '.';
             ++i)
                ;

        ret.str = malloc((i + 1) * sizeof(*ret.str));
        memcpy(ret.str, buff->data + *idx, i * sizeof(*ret.str));
        ret.str[i] = '\0';

        *idx += i;

        return ret;
}

static void lex_element(struct buff *buff, struct tokens *tl, size_t *idx)
{
        switch (buff->data[*idx]) {
        case '=':
                tl_append(tl,
                          (struct lex_element){.token_t = EQUAL_LT,
                                               .str     = strdup("=")});
                return;
        case '<':
                tl_append(tl,
                          (struct lex_element){.token_t = REDIRECT_IN_LT,
                                               .str     = strdup("<")});
                break;
        case '>':
                if (buff->data[*idx + 1] == '>') {
                        tl_append(tl,
                                  (struct lex_element){
                                      .token_t = REDIRECT_OUT_APPEND_LT,
                                      .str     = strdup(">>")});
                        ++*idx;
                } else {
                        tl_append(
                            tl,
                            (struct lex_element){.token_t = REDIRECT_OUT_LT,
                                                 .str     = strdup(">")});
                }
                break;
        default:
                break;
        }
        if (isdigit(buff->data[*idx])) {
                tl_append(tl, lex_digit(buff, idx));
                return;
        }
        if (isalpha(buff->data[*idx]) || buff->data[*idx] == '/') {
                tl_append(tl, lex_word(buff, idx));
                return;
        }
}

struct tokens *lex(struct buff *buff)
{
        struct tokens *tl = malloc(sizeof(*tl));
        tl->size          = 16;
        tl->len           = 0;
        tl->elements      = malloc(tl->size * sizeof(*tl->elements));

        for (size_t i = 0; i < buff->len; ++i) {
                if (isspace(buff->data[i]))
                        continue;
                lex_element(buff, tl, &i);
        }

        return tl;
}

void tokens_free(struct tokens *tl)
{
        if (!tl)
                return;
        for (size_t i = 0; i < tl->len; ++i)
                free(tl->elements[i].str);

        free(tl->elements);
        free(tl);
}
