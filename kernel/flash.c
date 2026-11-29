// kernel/flash.c

#include "flash.h"

static struct flash_header *hdr;
spinlock_t flash_lock;
void flashinit(void)
{
    init_lock(&flash_lock);
    hdr = (struct flash_header *)FLASH_BASE;

    if (hdr->magic != FLASH_MAGIC)
        panic("flashinit: bad flash magic");

    myprintf("flash: found %d apps\n", hdr->num_apps);
    for (uint32 i = 0; i < hdr->num_apps; i++)
    {
        myprintf("  [%d] %s\toffset=0x%x size=%d\n",
                 i, hdr->entries[i].name,
                 hdr->entries[i].offset,
                 hdr->entries[i].size);
    }
}

// 根据名字查找程序，返回其在 Flash 中的绝对物理地址和大小
int flash_find(const char *name, uint64 *addr, uint32 *size)
{
    acquire_lock(&flash_lock);
    for (uint32 i = 0; i < hdr->num_apps; i++)
    {
        if (strncmp(hdr->entries[i].name, name, APP_NAME_LEN) == 0)
        {
            *addr = FLASH_BASE + hdr->entries[i].offset;
            *size = hdr->entries[i].size;
            release_lock(&flash_lock);
            return 0;
        }
    }
    release_lock(&flash_lock);
    return -1; // not found
}

// 从 Flash 中读取任意偏移的数据到 dst
void flash_read(void *dst, uint32 offset, uint32 n)
{
    acquire_lock(&flash_lock);
    uint8 *src = (uint8 *)(FLASH_BASE + offset);
    memmove(dst, src, n);
    release_lock(&flash_lock);
}