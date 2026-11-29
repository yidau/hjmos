#ifndef _FLASH_H_
#define _FLASH_H_

#include "types.h"
#include "riscv.h"
#include "spinlock.h"
#include "string.h"
#include "myprintf.h"

#define FLASH_BASE 0x22000000UL      // PFlash unit=1 的物理基地址
#define FLASH_SIZE (4 * 1024 * 1024) // 4MB
#define FLASH_MAGIC 0x464C5348

#define MAX_APPS 32
#define APP_NAME_LEN 16

// Flash 目录表中每个程序的条目
struct flash_entry
{
    char name[APP_NAME_LEN];
    uint32 offset;
    uint32 size;
};

// Flash 镜像头部
struct flash_header
{
    uint32 magic;
    uint32 num_apps;
    struct flash_entry entries[MAX_APPS];
};

void flashinit(void);
int flash_find(const char *name, uint64 *addr, uint32 *size);
void flash_read(void *dst, uint32 offset, uint32 n);

#endif