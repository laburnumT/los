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

                struct los_dir *dir;
                switch (los_dir_open(path,
                                     LOS_FS_RIGHT_READ | LOS_FS_RIGHT_WRITE |
                                         LOS_FS_RIGHT_CREATE,
                                     &dir)) {
                case LOS_FS_ERR_OK:
                        los_dir_close(dir);
                        break;
                case LOS_FS_ERR_RIGHTS:
                        printf("%s: %s: Permission denied\n", prog_name, path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_NOT_FOUND:
                        printf("%s: %s: No such file or directory\n",
                               prog_name,
                               path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_ALREADY_EXISTS:
                        printf("%s: %s: Already exists\n", prog_name, path);
                        ret = 1;
                        continue;
                case LOS_FS_ERR_NOT_SUPPORTED:
                case LOS_FS_ERR_GENERIC:
                case LOS_FS_ERR_TYPE:
                case LOS_FS_ERR_NO_MEMORY:
                case LOS_FS_ERR_INVALID_ARG:
                case LOS_FS_ERR_NOT_EMPTY:
                        printf("%s: Internal error\n", prog_name);
                        ret = 1;
                        continue;
                }
        }

        return ret;
}
