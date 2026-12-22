#include <stddef.h>
#include <stdio.h>

#include <los/fs.h>

int main(int argc, char **argv)
{
        const char *prog_name = argv[0];
        if (argc < 2) {
                puts("Need at least one argument");
                return 1;
        }

        int ret = 0;

        for (size_t i = 1; argv[i]; ++i) {
                const char *path = argv[i];

                FILE *fp = nullptr;
                switch (los_fopen(path, "r", &fp)) {
                case LOS_FS_ERR_OK:
                        break;
                case LOS_FS_ERR_TYPE:
                        printf("%s: %s: Not a directory\n", prog_name, path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_RIGHTS:
                        printf("%s: %s: Permission denied\n", prog_name, path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_NOT_FOUND:
                        printf("%s: %s: Not a file or directory\n",
                               prog_name,
                               path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_GENERIC:
                case LOS_FS_ERR_NO_MEMORY:
                case LOS_FS_ERR_INVALID_ARG:
                case LOS_FS_ERR_ALREADY_EXISTS:
                case LOS_FS_ERR_NOT_SUPPORTED:
                case LOS_FS_ERR_NOT_EMPTY:
                case LOS_FS_ERR_INVALID_MODE:
                case LOS_FS_ERR_OUT_OF_RANGE:
                        printf("%s: Internal error\n", prog_name);
                        ret = 1;
                        continue;
                }

                char x = 0;
                for (int c = fgetc(fp); c != EOF; c = fgetc(fp)) {
                        putchar(c);
                        x = (char)c;
                }
                if (x != '\n')
                        putchar('\n');

                los_fclose(fp);
        }

        return ret;
}
