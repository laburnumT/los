#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <los/handle.h>
#include <los/sched.h>
#include <los/spawn.h>

#include "lex.h"
#include "lsh.h"

static uint8_t stop_running;

static void buff_append(struct buff *buff, char c)
{
        if (buff->len == buff->size) {
                buff->size *= 2;
                void *tmp =
                    realloc(buff->data, buff->size * sizeof(*buff->data));
                if (!tmp) {
                        exit(1);
                }
                buff->data = tmp;
        }
        buff->data[buff->len++] = c;
}

static void get_line(struct buff *buff)
{
        buff->len = 0;
        for (int c; (c = getchar()) != '\n';) {
                if (c == EOF)
                        continue;
                if (c == '\b') {
                        if (buff->len) {
                                --buff->len;
                                putchar(c);
                        }
                        continue;
                }
                putchar(c);
                buff_append(buff, (char)c);
        }
        putchar('\n');
        buff_append(buff, '\0');
}

enum builtin {
        BUILTIN_START,
        BUILTIN_ECHO,
        BUILTIN_YIELD,
        BUILTIN_EXIT,
        BUILTIN_END,
};

static void spawn_child(const char **args)
{
        los_handle_t h;
        int argc = 0;
        for (argc = 0; args[argc]; ++argc)
                ;

        switch (los_spawn(args[0], argc, args, 0, nullptr, &h)) {
        case LOS_SPAWN_ERR_OK:
                break;
        case LOS_SPAWN_ERR_NOT_FOUND:
                printf("%s not found\n", args[0]);
                return;
        case LOS_SPAWN_ERR_PERM:
                printf("Could not read %s\n", args[0]);
                return;
        case LOS_SPAWN_ERR_GENERIC:
        case LOS_SPAWN_ERR_NO_MEMORY:
        case LOS_SPAWN_ERR_EXEC_FILE:
        case LOS_SPAWN_ERR_PROCESS:
        case LOS_SPAWN_ERR_INVALID_ARG:
                printf("Failed to spawn child %s\n", args[0]);
                return;
        }
        struct los_handle_info info;
        for (los_handle_query(h, &info); !info.proc_info.has_exited;
             los_handle_query(h, &info)) {
                los_yield();
        }
        printf(
            "Child (%s) exited with %u\n", args[0], info.proc_info.exit_status);
        if (los_handle_close(h)) {
                printf("Error closing handle\n");
        }
        los_yield();
}

static int builtin_echo(char **args)
{
        for (++args; *args; ++args)
                printf("%s ", *args);

        puts("");

        return 0;
}

static int builtin_yield(char **ignore)
{
        (void)ignore;
        return los_yield() != LOS_SCHED_OK;
}

static int builtin_exit(char **ignore)
{
        (void)ignore;
        stop_running = 1;
        return 0;
}

static char **get_args(const struct tokens *tl)
{
        char **args   = malloc((tl->len + 1) * sizeof(*args));
        args[tl->len] = nullptr;
        for (size_t i = 0; i < tl->len; ++i)
                args[i] = strdup(tl->elements[i].str);

        return args;
}

static void free_args(char **args)
{
        for (size_t i = 0; args[i]; ++i)
                free(args[i]);

        free(args);
}

static void run_command(const struct tokens *tl)
{
        static const char *builtins[] = {
            [BUILTIN_ECHO]  = "echo",
            [BUILTIN_YIELD] = "yield",
            [BUILTIN_EXIT]  = "exit",
            [BUILTIN_END]   = nullptr,
        };
        static int (*builtin_funcs[])(char **) = {
            [BUILTIN_ECHO]  = builtin_echo,
            [BUILTIN_YIELD] = builtin_yield,
            [BUILTIN_EXIT]  = builtin_exit,
        };

        for (size_t i = BUILTIN_START + 1; i < BUILTIN_END; ++i) {
                if (!strcmp(tl->elements[0].str, builtins[i])) {
                        auto args = get_args(tl);
                        builtin_funcs[i](args);
                        free_args(args);
                        return;
                }
        }
        auto args = get_args(tl);
        spawn_child((const char **)args);
        free_args(args);
}

int main(int argc, char **argv)
{
        (void)argc;
        (void)argv;
        puts(
            "Hello from userspace. This is the dumbest shell you'll ever see.");

        struct buff buff = {};
        buff.size        = 10;
        buff.data        = malloc(buff.size * sizeof(*buff.data));
        for (; !stop_running;) {
                printf("> ");
                get_line(&buff);
                auto token_list = lex(&buff);
                if (token_list->elements[0].token_t == WORD_LT) {
                        run_command(token_list);
                } else {
                        puts("Unknown command");
                }
                tokens_free(token_list);
        }
        free(buff.data);
        puts("Exiting lsh");
        return 0;
}
