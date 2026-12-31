#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <los/fs.h>
#include <los/handle.h>
#include <los/sched.h>
#include <los/spawn.h>

#include "lex.h"
#include "lsh.h"
#include "parse.h"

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

static uint32_t spawn_child(const struct lsh_command *command,
                            struct los_spawn_stdio_red_file *red)
{
        los_handle_t h;
        int argc = 0;
        for (argc = 0; command->args[argc]; ++argc)
                ;

        switch (los_spawn(command->command,
                          argc,
                          (const char **)command->args,
                          nullptr,
                          red,
                          &h)) {
        case LOS_SPAWN_ERR_OK:
                break;
        case LOS_SPAWN_ERR_NOT_FOUND:
                printf("%s not found\n", command->command);
                return 1;
        case LOS_SPAWN_ERR_PERM:
                printf("Could not read %s\n", command->command);
                return 1;
        case LOS_SPAWN_ERR_GENERIC:
        case LOS_SPAWN_ERR_NO_MEMORY:
        case LOS_SPAWN_ERR_EXEC_FILE:
        case LOS_SPAWN_ERR_PROCESS:
        case LOS_SPAWN_ERR_INVALID_ARG:
                printf("Failed to spawn child %s\n", command->command);
                return 1;
        }
        struct los_handle_info info;
        for (los_handle_query(h, &info); !info.proc_info.has_exited;
             los_handle_query(h, &info)) {
                los_yield();
        }
        printf("Child (%s) exited with %u\n",
               command->command,
               info.proc_info.exit_status);
        if (los_handle_close(h)) {
                printf("Error closing handle\n");
        }
        los_yield();
        return info.proc_info.exit_status;
}

static int builtin_echo(char **args, struct los_spawn_stdio_red_file *red)
{
        for (++args; *args; ++args)
                (void)fprintf(red->out, "%s ", *args);

        (void)fputs("", red->out);

        return 0;
}

static int builtin_yield(char **ignore, struct los_spawn_stdio_red_file *red)
{
        (void)ignore;
        (void)red;
        return los_yield() != LOS_SCHED_OK;
}

static int builtin_exit(char **ignore, struct los_spawn_stdio_red_file *red)
{
        (void)ignore;
        (void)red;
        stop_running = 1;
        return 0;
}

static void free_args(char **args)
{
        for (size_t i = 0; args[i]; ++i)
                free(args[i]);

        free(args);
}

static void free_command(struct lsh_command *command)
{
        if (!command)
                return;
        free(command->command);
        free(command->red_in);
        free(command->red_out);
        free_args(command->args);
        free(command);
}

static void run_command(const struct lsh_command *command)
{
        if (!command)
                return;
        static const char *builtins[] = {
            [BUILTIN_ECHO]  = "echo",
            [BUILTIN_YIELD] = "yield",
            [BUILTIN_EXIT]  = "exit",
            [BUILTIN_END]   = nullptr,
        };
        static int (*builtin_funcs[])(char **,
                                      struct los_spawn_stdio_red_file *) = {
            [BUILTIN_ECHO]  = builtin_echo,
            [BUILTIN_YIELD] = builtin_yield,
            [BUILTIN_EXIT]  = builtin_exit,
        };

        struct los_spawn_stdio_red_file red = {};
        if (command->red_in) {
                auto err = los_fopen(command->red_in, "r", &red.in);
                if (err)
                        return;
        } else {
                red.in = stdin;
        }

        defer
        {
                if (red.in != stdin)
                        los_fclose(red.in);
        };

        if (command->red_out) {
                const char *mode = command->append ? "a" : "w";
                auto err         = los_fopen(command->red_out, mode, &red.out);
                if (err)
                        return;
        } else {
                red.out = stdout;
        }

        defer
        {
                if (red.out != stdout)
                        los_fclose(red.out);
        };

        for (size_t i = BUILTIN_START + 1; i < BUILTIN_END; ++i) {
                if (!strcmp(command->command, builtins[i])) {
                        builtin_funcs[i](command->args, &red);
                        return;
                }
        }
        spawn_child(command, &red);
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
                auto command    = parse(token_list);
                run_command(command);
                free_command(command);
                tokens_free(token_list);
        }
        free(buff.data);
        puts("Exiting lsh");
        return 0;
}
