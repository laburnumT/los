#include <_dynarray.h>
#include <libelf.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/fs/vfs.h>
#include <kernel/init.h>
#include <kernel/panic.h>
#include <kernel/sched.h>
#include <kernel/tty.h>

#include <los/handle.h>

struct ram_ctx {
        unsigned char *start;
        uint64_t len;
};

static enum vfs_err read(const struct vfs_dev_iface *iface, uint64_t lba,
                         size_t count, void *buffer, size_t *bytes_read)
{
        auto ctx = (struct ram_ctx *)iface->private.ptr;

        uint64_t offset = lba * iface->block_size;
        size_t size     = count * iface->block_size;

        if (offset + size > ctx->len)
                return VFS_ERR_OUT_OF_RANGE;

        memcpy(buffer, ctx->start + offset, size);
        *bytes_read = size;
        return VFS_ERR_OK;
}

static enum vfs_err write(const struct vfs_dev_iface *iface, uint64_t lba,
                          size_t count, const void *buffer,
                          size_t *bytes_written)
{
        auto ctx = (struct ram_ctx *)iface->private.ptr;

        uint64_t offset = lba * iface->block_size;
        size_t size     = count * iface->block_size;

        if (offset + size > ctx->len)
                return VFS_ERR_OUT_OF_RANGE;

        memcpy(ctx->start + offset, buffer, size);
        *bytes_written = size;
        return VFS_ERR_OK;
}

static unsigned char *read_file(struct vfs_mount *mnt, const char *path)
{
        struct vfs_file *fp = nullptr;
        if (vfs_file_open(mnt->root, path, 0, &fp)) {
                printf("Failed to open %s\n", path);
                panic();
        }
        unsigned char *ret = malloc(fp->node->size);
        if (!ret) {
                printf("Failed to allocate %zu bytes\n", fp->node->size);
                panic();
        }
        if (vfs_file_read(fp, ret, fp->node->size, &(size_t){})) {
                printf("Failed to read %s\n", path);
                panic();
        }
        if (vfs_file_close(fp)) {
                printf("Failed to close %s\n", path);
                panic();
        }

        return ret;
}

void kernel_main(void *boot_info, unsigned int magic)
{
        tty_initialise();
        auto su_info = init_arch(boot_info, magic);
        sched_init();
        unsigned char *init_proc = nullptr;

        struct ram_ctx ctx;

        for (size_t i = 0; i < los_arr_len(su_info->mods); ++i) {
                if (!!strcmp(su_info->mods[i].name, su_info->disk))
                        continue;

                enum vfs_filesystem fs;
                switch (su_info->mods[i].type) {
                case MOD_ROMFS:
                        fs = VFS_FS_ROMFS;
                        break;
                case MOD_EXT2:
                        fs = VFS_FS_EXT2;
                        break;
                case MOD_BYTES:
                default:
                        continue;
                }

                ctx.start                  = su_info->mods[i].addr;
                ctx.len                    = su_info->mods[i].len;
                struct vfs_dev_iface iface = {
                    .block_size  = 1,
                    .private.ptr = &ctx,
                    .read        = read,
                    .write       = write,
                };
                struct vfs_mount *mnt = nullptr;
                if (vfs_mount(fs, &iface, &mnt)) {
                        puts("Failed to mount romfs filesystem");
                        panic();
                }

                init_proc = read_file(mnt, su_info->cmdline);
                struct libelf_state state1;
                if (libelf_load_elf(init_proc, &state1) != LIBELF_OK) {
                        puts(
                            "Failed to make the jump to userspace. Error loading elf");
                        panic();
                }
                auto lsh =
                    sched_create_process("lsh1",
                                         2,
                                         (const char *[]){"lsh", "first"},
                                         &state1,
                                         16384,
                                         1,
                                         mnt->root,
                                         0,
                                         nullptr,
                                         LOS_HANDLE_INVALID,
                                         LOS_HANDLE_INVALID);

                sched_add_process(lsh);
                if (vfs_unmount(mnt))
                        printf("Failed to unmount filesystem\n");
        }

        schedule();
}
