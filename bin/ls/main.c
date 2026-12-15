#include <stddef.h>
#include <stdio.h>

#include <los/fs.h>

static int ls(const char *dir_name)
{
        struct los_dir *dir;
        if (los_dir_open(dir_name, LOS_FS_RIGHT_READ, &dir))
                return 1;

        char hidden[101];
        struct los_dir_entry entry = {.name = hidden};
        for (; los_dir_read(dir, &entry, 100) == LOS_FS_ERR_OK;) {
                puts(entry.name);
        }
        los_dir_close(dir);

        return 0;
}

int main(int argc, char **argv)
{
        if (argc == 1) {
                ls(".");
        } else if (argc == 2) {
                return ls(argv[1]);
        } else {
                for (size_t i = 1; argv[i]; ++i) {
                        printf("%s:\n", argv[i]);
                        if (ls(argv[i]))
                                return 1;
                }
        }

        return 0;
}
