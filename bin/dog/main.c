#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <los/fs.h>

int main(int argc, char **argv)
{
        const char *prog_name = argv[0];
        if (argc != 3) {
                puts("Need exactly two arguments");
                return 1;
        }

        int ret = 0;

        FILE *fp         = nullptr;
        const char *path = argv[1];
        switch (los_fopen(path, "w", &fp)) {
        case LOS_FS_ERR_OK:
                break;
        case LOS_FS_ERR_TYPE:
                printf("%s: %s: Not a directory\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_RIGHTS:
                printf("%s: %s: Permission denied\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_NOT_FOUND:
                printf("%s: %s: Not a file or directory\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_INVALID_MODE:
        case LOS_FS_ERR_GENERIC:
        case LOS_FS_ERR_NO_MEMORY:
        case LOS_FS_ERR_INVALID_ARG:
        case LOS_FS_ERR_ALREADY_EXISTS:
        case LOS_FS_ERR_NOT_SUPPORTED:
        case LOS_FS_ERR_NOT_EMPTY:
        case LOS_FS_ERR_OUT_OF_RANGE:
                printf("%s: Internal error\n", prog_name);
                return 1;
        }

        switch (los_fwrite(argv[2], strlen(argv[2]), fp, &(size_t){})) {
        case LOS_FS_ERR_OK:
                break;
        case LOS_FS_ERR_TYPE:
                printf("%s: %s: Not a file\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_RIGHTS:
                printf("%s: %s: Permission denied\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_NOT_FOUND:
                printf("%s: %s: Doesn't exist\n", prog_name, path);
                return 1;
        case LOS_FS_ERR_GENERIC:
        case LOS_FS_ERR_NO_MEMORY:
        case LOS_FS_ERR_INVALID_ARG:
        case LOS_FS_ERR_ALREADY_EXISTS:
        case LOS_FS_ERR_NOT_SUPPORTED:
        case LOS_FS_ERR_NOT_EMPTY:
        case LOS_FS_ERR_INVALID_MODE:
        case LOS_FS_ERR_OUT_OF_RANGE:
                printf("%s: Internal error\n", prog_name);
                return 1;
        }

        los_fclose(fp);

        return ret;
}
