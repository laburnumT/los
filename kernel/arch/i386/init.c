#include "init.h"

#include <_dynarray.h>
#include <_helper.h>
#include <mm/mm.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <kernel/init.h>
#include <kernel/interrupt.h>
#include <kernel/mm.h>
#include <kernel/panic.h>
#include <kernel/syscall.h>
#include <kernel/timer.h>

#include <drivers/ps2.h>

#include "gdt.h"
#include "idt.h"
#include "mm.h"

struct boot_info {
        char *cmdline;
        size_t mod_cnt;
        uintptr_t mod_addr;
        struct reserved {
                uintptr_t addr;
                size_t len;
        } *reserved;
};

struct mb_module {
        uintptr_t mod_start;
        uintptr_t mod_end;
        uintptr_t string;
        unsigned char reserved[4];
} __attribute__((packed));

static void get_reserved_addresses(struct boot_info *bi)
{
        if (!bi->mod_cnt)
                return;

        struct mb_module *modules =
            mm_alloc_addr((void *)bi->mod_addr, MM_GP_READ | MM_GP_KERNEL);

        for (size_t i = 0; i < bi->mod_cnt; ++i) {
                auto mod                 = modules[i];
                struct reserved reserved = {.addr = mod.mod_start,
                                            .len = mod.mod_end - mod.mod_start};
                los_arr_append(bi->reserved, reserved);
        }

        mm_free_page_active(modules, 1);
}

static uint8_t has_overlap(uint64_t a_start, uint64_t a_end, uint64_t b_start,
                           uint64_t b_end)
{
        return (a_start >= b_start && a_start <= b_end) ||
               (b_start >= a_start && b_start <= a_end);
}

static void add_memory_check_reserved(uint64_t addr, uint64_t size,
                                      struct reserved *reserved)
{
        uint64_t pages = size / (uint64_t)MM_PAGE_SIZE;
        for (uint64_t i = 0; i < pages; ++i) {
                uint8_t overlaps = 0;
                for (size_t res_idx = 0; res_idx < los_arr_len(reserved);
                     ++res_idx) {
                        if (has_overlap(
                                reserved[res_idx].addr,
                                reserved[res_idx].addr + reserved[res_idx].len,
                                addr + i * (uint64_t)MM_PAGE_SIZE,
                                addr + (i + 1) * (uint64_t)MM_PAGE_SIZE)) {
                                overlaps = 1;
                                break;
                        }
                }
                if (!overlaps)
                        mm_add_memory(addr + i * (uint64_t)MM_PAGE_SIZE,
                                      MM_PAGE_SIZE);
        }
}

static void get_boot_info_1(uintptr_t mb_info_loc, struct boot_info *bi)
{
        struct multiboot_info_1 *mb_info =
            mm_alloc_addr((void *)mb_info_loc, MM_GP_READ);
        if (mb_info->flags & INIT_MB_MEM) {
                printf(
                    "Mem: %zu-%zu\n", mb_info->mem_lower, mb_info->mem_upper);
        }
        if (mb_info->flags & INIT_MB_BOOT_DISK) {
        }
        if (mb_info->flags & INIT_MB_CMDLINE) {
                char *tmp = mm_alloc_addr(mb_info->cmdline, MM_GP_READ);
                if (*tmp > ' ') {
                        bi->cmdline = strdup(tmp);
                        printf("Cmdline: %s\n", tmp);
                }
                mm_free_page_active(tmp, 1);
        }
        if (mb_info->flags & INIT_MB_MODS) {
                printf("Found %zu modules\n", mb_info->mods_count);
                bi->mod_cnt  = mb_info->mods_count;
                bi->mod_addr = mb_info->mods_count ? mb_info->mods_addr
                                                   : (uintptr_t)(void *)nullptr;
                get_reserved_addresses(bi);
        }
        if (mb_info->flags & INIT_MB_MMAP) {
                for (uintptr_t offset = 0; offset < mb_info->mmap_length;) {
                        struct multiboot_mmap_entry *mme = mm_alloc_addr(
                            (void *)(mb_info->mmap_addr + offset), MM_GP_READ);
                        if (mme->type == INIT_MB_MEM_AVAILABLE)
                                add_memory_check_reserved(
                                    mme->addr, mme->len, bi->reserved);

                        offset += mme->size + sizeof(mme->size);
                        mm_free_page_active(mme, 1);
                }
        }
        mm_free_page_active(mb_info, 1);
}

static void get_boot_info(uintptr_t mb_info_loc, uint32_t magic,
                          struct boot_info *bi)
{
        switch (magic) {
        case INIT_MB_1:
                get_boot_info_1(mb_info_loc, bi);
                break;
        case INIT_MB_2:
                printf("Multiboot 2 is not supported\n");
                panic();
                break;
        default:
                printf("0x%X not a valid grub magic number\n", magic);
                panic();
        }
}

static struct module *parse_modules(struct boot_info *bi)
{
        if (!bi->mod_cnt)
                return nullptr;

        struct module *ret = nullptr;

        struct mb_module *modules =
            mm_alloc_addr((void *)bi->mod_addr, MM_GP_READ | MM_GP_KERNEL);

        for (size_t i = 0; i < bi->mod_cnt; ++i) {
                auto mod               = modules[i];
                struct module mod_info = {.type = MOD_BYTES, .addr = nullptr};
                if (mod.string) {
                        char *str = mm_alloc_addr((void *)mod.string,
                                                  MM_GP_READ | MM_GP_KERNEL);
                        defer
                        {
                                mm_free_page_active(str, 1);
                        };
                        if (!*str)
                                continue;
                        size_t dot_pos = 0;
                        for (size_t j = 0; str[j]; ++j) {
                                if (str[j] == '.') {
                                        dot_pos = j;
                                        break;
                                }
                        }
                        char *str_new = strdup(str);
                        if (dot_pos) {
                                char *type = str_new + dot_pos + 1;
                                if (!strcmp(type, "romfs")) {
                                        mod_info.type = MOD_ROMFS;
                                } else if (!strcmp(type, "ext2")) {
                                        mod_info.type = MOD_EXT2;
                                }
                        }
                        mod_info.name = str_new;
                        mod_info.addr = malloc((mod.mod_end - mod.mod_start) *
                                               sizeof(*mod_info.addr));
                        mod_info.len  = mod.mod_end - mod.mod_start;
                        for (uintptr_t pos = 0;
                             mod.mod_start + pos <= mod.mod_end;
                             pos += MM_PAGE_SIZE) {
                                unsigned char *tmp =
                                    mm_alloc_addr((void *)(mod.mod_start + pos),
                                                  MM_GP_RW | MM_GP_KERNEL);
                                memcpy(
                                    mod_info.addr + pos,
                                    tmp,
                                    min(MM_PAGE_SIZE - ((mod.mod_start + pos) %
                                                        MM_PAGE_SIZE),
                                        mod.mod_end - (mod.mod_start + pos)));
                                mm_free_page_active(tmp, 1);
                        }
                }
                los_arr_append(ret, mod_info);
        }

        mm_free_page_active(modules, 1);

        return ret;
}

static struct startup_info *create_startup_info(struct boot_info *bi)
{
        struct startup_info *ret = malloc(sizeof(*ret));
        if (!ret)
                return nullptr;

        size_t space_pos = 0;
        for (size_t i = 0; bi->cmdline[i]; ++i) {
                if (bi->cmdline[i] == ' ') {
                        space_pos      = i;
                        bi->cmdline[i] = '\0';
                        break;
                }
        }

        ret->disk    = bi->cmdline;
        ret->cmdline = bi->cmdline + space_pos + 1;
        ret->mods    = parse_modules(bi);

        return ret;
}

struct startup_info *init_arch(void *mb_info_loc, uint32_t magic)
{
        puts("Setting up i386 arch");

        mm_init();

        struct boot_info bi = {};
        get_boot_info((uintptr_t)mb_info_loc, magic, &bi);

        interrupt_disable();
        gdt_init();
        puts("Set up GDT");
        idt_init();
        puts("Set up IDT");
        syscall_init();
        puts("Set up syscall");
        interrupt_enable();

        if (ps2_init() == 0)
                puts("Set up PS/2");

        timer_init(LOS_TIMER_FREQUENCY);
        puts("Set up timer");

        auto su_info = create_startup_info(&bi);

        puts("Finished setting up arch");

        return su_info;
}
