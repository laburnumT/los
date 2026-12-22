#ifndef LSH_PARSE_H
#define LSH_PARSE_H

#include <stdint.h>

#include "lex.h"

enum {
        _PT,
};

struct lsh_command {
        char *command;
        char **args;
        char *red_in;
        char *red_out;
        uint8_t append;
};

struct lsh_command *parse(struct tokens *tl);

#endif
