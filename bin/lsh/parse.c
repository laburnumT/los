#include "parse.h"

#include <stdlib.h>
#include <string.h>

#include "lex.h"

static char **get_args(const struct tokens *tl)
{
        char **args = malloc((tl->len + 1) * sizeof(*args));
        size_t i;
        for (i = 0; i < tl->len; ++i) {
                if (tl->elements[i].token_t != WORD_LT)
                        break;
                args[i] = strdup(tl->elements[i].str);
        }
        for (; i <= tl->len; ++i)
                args[i] = nullptr;

        return args;
}

struct lsh_command *parse(struct tokens *tl)
{
        if (tl->len == 0)
                return nullptr;

        struct lsh_command *c = malloc(sizeof(*c));
        if (!c)
                return nullptr;

        *c = (struct lsh_command){};

        c->command = strdup(tl->elements[0].str);
        c->args    = get_args(tl);
        for (size_t i = 0; i < tl->len; ++i) {
                switch (tl->elements[i].token_t) {
                case WORD_LT:
                case ASSIGNMENT_WORD_LT:
                case NAME_TT:
                case NEWLINE_LT:
                case IO_NUMBER_LT:
                case EQUAL_LT:
                        continue;
                case REDIRECT_IN_LT:
                        ++i;
                        c->red_in = strdup(tl->elements[i].str);
                        break;
                case REDIRECT_OUT_APPEND_LT:
                        c->append = 1;
                        [[fallthrough]];
                case REDIRECT_OUT_LT:
                        ++i;
                        c->red_out = strdup(tl->elements[i].str);
                        break;
                }
        }

        return c;
}
