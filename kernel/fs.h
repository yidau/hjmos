#ifndef FS_H
#define FS_H

#include "types.h"
#include "block.h"

// 磁盘数据结构定义
// 不包含任何内存中的结构，只定义磁盘上的布局

#define FS_MAGIC 0x484A4D46 // "HJMF"

#define ROOTINO 1  // 根目录的 inode 号

// 三层索引：直接块 + 一次间址 + 二次间址
#define NDIRECT 12
#define NINDIRECT (BSIZE / sizeof(uint32))   // 256
#define NDINDIRECT (NINDIRECT * NINDIRECT)   // 65536
#define MAXFILE (NDIRECT + NINDIRECT + NDINDIRECT)

// 每个 inode 占 68 字节，每块可放 1024/68 = 15 个 inode
#define IPB (BSIZE / sizeof(struct dinode))

// 每个位图块可管理 BSIZE*8 = 8192 个块
#define BPB (BSIZE * 8)

// 目录项
#define DIRSIZ 28

// 文件类型
#define T_DIR  1  // 目录
#define T_FILE 2  // 普通文件
#define T_DEV  3  // 设备

// 超级块 — 占用 block 1
struct superblock {
    uint32 magic;      // 魔数
    uint32 size;       // 文件系统大小（块数）
    uint32 nblocks;    // 数据块数量
    uint32 ninodes;    // inode 数量
    uint32 nlog;       // 日志块数
    uint32 logstart;   // 日志起始块号
    uint32 inodestart; // inode 区起始块号
    uint32 bmapstart;  // 位图区起始块号
};

// 磁盘上的 inode 结构
struct dinode {
    int32 type;                 // 文件类型
    int32 nlink;                // 链接数
    uint32 size;                // 文件大小（字节）
    uint32 addrs[NDIRECT];     // 直接块指针
    uint32 indirect;           // 一次间址块指针
    uint32 double_indirect;    // 二次间址块指针
};

// 目录项
struct dirent {
    uint16 inum;           // inode 号
    char name[DIRSIZ];    // 文件名
};

// inode 号 → 所在块号
static inline uint32
iblock(uint32 inum, struct superblock *sb)
{
    return inum / IPB + sb->inodestart;
}

// inode 号 → 块内偏移
static inline uint32
ioff(uint32 inum)
{
    return inum % IPB;
}

// 块号 → 位图块号
static inline uint32
bblock(uint32 b, struct superblock *sb)
{
    return b / BPB + sb->bmapstart;
}

#endif
