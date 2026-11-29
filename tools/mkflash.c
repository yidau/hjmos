#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define FLASH_SIZE (32 * 1024 * 1024) // 32MB，匹配 QEMU virt pflash 槽位
#define HEADER_MAGIC 0x464C5348       // "FLSH"
#define MAX_APPS 32
#define APP_NAME_LEN 16
#define DATA_START 0x1000 // 程序数据从 4KB 偏移开始

struct flash_entry
{
    char name[APP_NAME_LEN];
    uint32_t offset; // 在 flash 镜像中的偏移
    uint32_t size;   // ELF 二进制大小
};

struct flash_header
{
    uint32_t magic;
    uint32_t num_apps;
    struct flash_entry entries[MAX_APPS];
};

int main(int argc, char *argv[])
{
    if (argc < 4 || (argc - 2) % 2 != 0)
    {
        fprintf(stderr, "Usage: mkflash <output.img> <name1> <file1> [name2 file2 ...]\n");
        fprintf(stderr, "Example: mkflash flash.img test user/_test init user/_init\n");
        exit(1);
    }

    char *outfile = argv[1];
    int num_apps = (argc - 2) / 2;

    if (num_apps > MAX_APPS)
    {
        fprintf(stderr, "Too many apps (max %d)\n", MAX_APPS);
        exit(1);
    }

    // 分配整个 Flash 镜像，初始化为 0xFF
    uint8_t *flash = malloc(FLASH_SIZE);
    if (!flash)
    {
        perror("malloc");
        exit(1);
    }
    memset(flash, 0xFF, FLASH_SIZE);

    // 初始化头部
    struct flash_header *hdr = (struct flash_header *)flash;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = HEADER_MAGIC;
    hdr->num_apps = num_apps;

    uint32_t current_offset = DATA_START;

    for (int i = 0; i < num_apps; i++)
    {
        char *name = argv[2 + i * 2];
        char *elfpath = argv[3 + i * 2];

        // 打开 ELF 文件
        FILE *f = fopen(elfpath, "rb");
        if (!f)
        {
            perror(elfpath);
            exit(1);
        }

        // 获取文件大小
        fseek(f, 0, SEEK_END);
        uint32_t sz = (uint32_t)ftell(f);
        fseek(f, 0, SEEK_SET);

        // 对齐到 4KB 边界
        if (current_offset % 0x1000 != 0)
        {
            current_offset = ((current_offset / 0x1000) + 1) * 0x1000;
        }

        // 检查是否溢出
        if (current_offset + sz > FLASH_SIZE)
        {
            fprintf(stderr, "Error: Flash overflow! offset=0x%x + size=%u > %u\n",
                    current_offset, sz, FLASH_SIZE);
            fclose(f);
            exit(1);
        }

        // 填写目录条目
        memset(hdr->entries[i].name, 0, APP_NAME_LEN);
        strncpy(hdr->entries[i].name, name, APP_NAME_LEN - 1);
        hdr->entries[i].offset = current_offset;
        hdr->entries[i].size = sz;

        // 读取 ELF 数据到 Flash 镜像中
        size_t nread = fread(flash + current_offset, 1, sz, f);
        if (nread != sz)
        {
            fprintf(stderr, "Error: short read on '%s': expected %u, got %zu\n",
                    elfpath, sz, nread);
            fclose(f);
            exit(1);
        }
        fclose(f);

        printf("Packed: %-16s offset=0x%08x size=%u\n", name, current_offset, sz);
        current_offset += sz;
    }

    // 写出 Flash 镜像文件
    FILE *out = fopen(outfile, "wb");
    if (!out)
    {
        perror(outfile);
        exit(1);
    }

    size_t nwritten = fwrite(flash, 1, FLASH_SIZE, out);
    if (nwritten != FLASH_SIZE)
    {
        fprintf(stderr, "Error: short write: expected %u, wrote %zu\n",
                FLASH_SIZE, nwritten);
        fclose(out);
        exit(1);
    }
    fclose(out);
    free(flash);

    printf("\nFlash image '%s' created successfully.\n", outfile);
    printf("  Total size: %u MB\n", FLASH_SIZE / (1024 * 1024));
    printf("  Apps packed: %d\n", num_apps);
    printf("  Space used: 0x%x / 0x%x bytes\n", current_offset, FLASH_SIZE);

    return 0;
}