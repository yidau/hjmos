// 文件系统核心实现
// 三层索引 inode：直接块 + 一次间址 + 二次间址

#include "fs.h"
#include "file.h"
#include "bcache.h"
#include "proc.h"
#include "vmem.h"
#include "string.h"
#include <stdarg.h>
#include "myprintf.h"

// 内存中的超级块副本
struct superblock sb;

// inode 缓存
struct icache_struct icache;

// 进程当前工作目录
struct inode *cwd;

// ==================== 超级块 ====================

// 读取超级块
static void readsb(int dev, struct superblock *s)
{
    struct buf *bp = bread(dev, 1);
    memmove(s, bp->data, sizeof(*s));
    brelse(bp);
}

// 文件系统初始化：仅标记设备号（实际的磁盘 I/O 在 fs_init_late 中完成）
static int fs_dev = -1;

void fs_init(int dev)
{
    fs_dev = dev;
}

// 文件系统延迟初始化：读超级块、初始化日志、设置根目录
// 必须在进程上下文中调用（因为 bread 需要 sleep）
void fs_init_late(void)
{
    if (fs_dev < 0)
        return;
    int dev = fs_dev;

    myprintf("fs_init_late: reading superblock...\n");
    readsb(dev, &sb);
    if (sb.magic != FS_MAGIC)
    {
        myprintf("fs_init_late: no filesystem (magic=%x)\n", sb.magic);
        return;
    }
    cwd = iget(dev, ROOTINO);
    myprintf("fs: init done\n");
}

// ==================== 位图操作 ====================

// 分配一个零化的数据块，返回块号
uint32 balloc(uint32 dev)
{
    for (uint32 b = 0; b < sb.size; b += BPB)
    {
        struct buf *bp = bread(dev, bblock(b, &sb));
        for (uint32 bi = 0; bi < BPB && b + bi < sb.size; bi++)
        {
            int m = 1 << (bi % 8);
            if ((bp->data[bi / 8] & m) == 0)
            {
                // 找到空闲块
                bp->data[bi / 8] |= m;
                bwrite(bp);
                brelse(bp);
                // 零化新块
                struct buf *bp2 = bread(dev, b + bi);
                memset(bp2->data, 0, BSIZE);
                bwrite(bp2);
                brelse(bp2);
                return b + bi;
            }
        }
        brelse(bp);
    }
    panic("balloc: out of blocks");
    return 0;
}

// 释放数据块
void bfree(uint32 dev, uint32 b)
{
    struct buf *bp = bread(dev, bblock(b, &sb));
    int bi = b % BPB;
    int m = 1 << (bi % 8);
    if ((bp->data[bi / 8] & m) == 0)
        panic("bfree: block not allocated");
    bp->data[bi / 8] &= ~m;
    bwrite(bp);
    brelse(bp);
}

// ==================== inode 缓存 ====================

void icache_init(void)
{
    init_lock(&icache.lk);
    for (int i = 0; i < NINODE; i++)
    {
        init_sleeplock(&icache.inode[i].lock);
        icache.inode[i].valid = 0;
        icache.inode[i].ref = 0;
    }
}

// 查找或分配内存 inode，增加引用计数
// 注意：不读取磁盘，调用者需 ilock 才能访问数据
struct inode *iget(uint32 dev, uint32 inum)
{
    acquire_lock(&icache.lk);

    // 查找已有的缓存
    struct inode *empty = 0;
    for (int i = 0; i < NINODE; i++)
    {
        if (icache.inode[i].ref > 0 &&
            icache.inode[i].dev == dev &&
            icache.inode[i].inum == inum)
        {
            icache.inode[i].ref++;
            release_lock(&icache.lk);
            return &icache.inode[i];
        }
        if (icache.inode[i].ref == 0 && empty == 0)
            empty = &icache.inode[i];
    }

    if (empty == 0)
        panic("iget: no inodes");

    empty->dev = dev;
    empty->inum = inum;
    empty->ref = 1;
    empty->valid = 0;
    release_lock(&icache.lk);
    return empty;
}

// 增加 inode 引用计数
struct inode *idup(struct inode *ip)
{
    acquire_lock(&icache.lk);
    ip->ref++;
    release_lock(&icache.lk);
    return ip;
}

// 锁定 inode，如果无效则从磁盘读取
void ilock(struct inode *ip)
{
    acquire_sleeplock(&ip->lock);

    if (ip->ref < 1)
        panic("ilock");

    if (!ip->valid)
    {
        // 从磁盘读取 dinode
        struct buf *bp = bread(ip->dev, iblock(ip->inum, &sb));
        struct dinode *dip = (struct dinode *)bp->data + ioff(ip->inum);
        ip->type = dip->type;
        ip->nlink = dip->nlink;
        ip->size = dip->size;
        memmove(ip->addrs, dip->addrs, sizeof(ip->addrs));
        ip->indirect = dip->indirect;
        ip->double_indirect = dip->double_indirect;
        brelse(bp);
        ip->valid = 1;

        if (ip->type == 0)
            panic("ilock: no type");
    }
}

// 解锁 inode
void iunlock(struct inode *ip)
{
    if (ip == 0 || !holding_sleeplock(&ip->lock))
        panic("iunlock");
    release_sleeplock(&ip->lock);
}

// 解锁并释放 inode 引用
void iunlockput(struct inode *ip)
{
    iunlock(ip);
    iput(ip);
}

// 将内存 inode 写回磁盘
void iupdate(struct inode *ip)
{
    struct buf *bp = bread(ip->dev, iblock(ip->inum, &sb));
    struct dinode *dip = (struct dinode *)bp->data + ioff(ip->inum);
    dip->type = ip->type;
    dip->nlink = ip->nlink;
    dip->size = ip->size;
    memmove(dip->addrs, ip->addrs, sizeof(ip->addrs));
    dip->indirect = ip->indirect;
    dip->double_indirect = ip->double_indirect;
    bwrite(bp);
    brelse(bp);
}

// 释放 inode 引用
void iput(struct inode *ip)
{
    acquire_lock(&icache.lk);

    if (ip->ref == 1 && ip->valid && ip->nlink == 0)
    {
        // 引用计数为1且无链接，应回收
        // 需要先获取睡眠锁来截断数据
        acquire_sleeplock(&ip->lock);
        release_lock(&icache.lk);

        itrunc(ip);
        ip->type = 0;
        iupdate(ip);
        ip->valid = 0;

        release_sleeplock(&ip->lock);

        acquire_lock(&icache.lk);
        ip->ref--;
        release_lock(&icache.lk);
    }
    else
    {
        ip->ref--;
        release_lock(&icache.lk);
    }
}

// 截断：释放 inode 的所有数据块
void itrunc(struct inode *ip)
{
    // 释放直接块
    for (int i = 0; i < NDIRECT; i++)
    {
        if (ip->addrs[i])
        {
            bfree(ip->dev, ip->addrs[i]);
            ip->addrs[i] = 0;
        }
    }

    // 释放一次间址块
    if (ip->indirect)
    {
        struct buf *bp = bread(ip->dev, ip->indirect);
        uint32 *a = (uint32 *)bp->data;
        for (int i = 0; i < NINDIRECT; i++)
        {
            if (a[i])
                bfree(ip->dev, a[i]);
        }
        brelse(bp);
        bfree(ip->dev, ip->indirect);
        ip->indirect = 0;
    }

    // 释放二次间址块
    if (ip->double_indirect)
    {
        struct buf *bp = bread(ip->dev, ip->double_indirect);
        uint32 *a = (uint32 *)bp->data;
        for (int i = 0; i < NINDIRECT; i++)
        {
            if (a[i])
            {
                struct buf *bp2 = bread(ip->dev, a[i]);
                uint32 *b = (uint32 *)bp2->data;
                for (int j = 0; j < NINDIRECT; j++)
                {
                    if (b[j])
                        bfree(ip->dev, b[j]);
                }
                brelse(bp2);
                bfree(ip->dev, a[i]);
            }
        }
        brelse(bp);
        bfree(ip->dev, ip->double_indirect);
        ip->double_indirect = 0;
    }

    ip->size = 0;
    iupdate(ip);
}

// ==================== 块映射 ====================

// 将 inode 的逻辑块号映射为磁盘物理块号
// 如果需要，分配新的块
uint32 bmap(struct inode *ip, uint32 bn)
{
    // 直接块
    if (bn < NDIRECT)
    {
        uint32 addr = ip->addrs[bn];
        if (addr == 0)
        {
            addr = balloc(ip->dev);
            ip->addrs[bn] = addr;
        }
        return addr;
    }
    bn -= NDIRECT;

    // 一次间址
    if (bn < NINDIRECT)
    {
        uint32 addr = ip->indirect;
        if (addr == 0)
        {
            addr = balloc(ip->dev);
            ip->indirect = addr;
        }
        struct buf *bp = bread(ip->dev, addr);
        uint32 *a = (uint32 *)bp->data;
        if (a[bn] == 0)
        {
            a[bn] = balloc(ip->dev);
            bwrite(bp);
        }
        uint32 ret = a[bn];
        brelse(bp);
        return ret;
    }
    bn -= NINDIRECT;

    // 二次间址
    if (bn < NDINDIRECT)
    {
        uint32 idx1 = bn / NINDIRECT;
        uint32 idx2 = bn % NINDIRECT;

        // 第一级间址块
        uint32 addr = ip->double_indirect;
        if (addr == 0)
        {
            addr = balloc(ip->dev);
            ip->double_indirect = addr;
        }
        struct buf *bp = bread(ip->dev, addr);
        uint32 *a = (uint32 *)bp->data;
        if (a[idx1] == 0)
        {
            a[idx1] = balloc(ip->dev);
            bwrite(bp);
        }
        uint32 lvl2 = a[idx1];
        brelse(bp);

        // 第二级间址块
        struct buf *bp2 = bread(ip->dev, lvl2);
        uint32 *b = (uint32 *)bp2->data;
        if (b[idx2] == 0)
        {
            b[idx2] = balloc(ip->dev);
            bwrite(bp2);
        }
        uint32 ret = b[idx2];
        brelse(bp2);
        return ret;
    }

    panic("bmap: out of range");
    return 0;
}

// ==================== inode 分配 ====================

// 分配一个新的 inode
struct inode *ialloc(uint32 dev, int16 type)
{
    for (uint32 inum = 1; inum < sb.ninodes; inum++)
    {
        struct buf *bp = bread(dev, iblock(inum, &sb));
        struct dinode *dip = (struct dinode *)bp->data + ioff(inum);
        if (dip->type == 0)
        {
            // 找到空闲 inode
            memset(dip, 0, sizeof(*dip));
            dip->type = type;
            bwrite(bp);
            brelse(bp);
            return iget(dev, inum);
        }
        brelse(bp);
    }
    panic("ialloc: no inodes");
    return 0;
}

// ==================== 读写 inode 数据 ====================

// 从 inode 读取数据
// user_dst=1: dst 是用户空间地址，使用 copyout
// user_dst=0: dst 是内核空间地址，使用 memmove
int readi(struct inode *ip, int user_dst, uint64 dst, uint32 off, uint32 n)
{
    if (off > ip->size || off + n < off)
        return 0;
    if (off + n > ip->size)
        n = ip->size - off;

    uint32 tot = 0;
    while (tot < n)
    {
        uint32 bn = (off + tot) / BSIZE;
        uint32 addr = bmap(ip, bn);
        struct buf *bp = bread(ip->dev, addr);
        uint32 m = BSIZE - (off + tot) % BSIZE;
        if (m > n - tot)
            m = n - tot;
        if (user_dst)
        {
            if (copyout(myproc()->user_pgtbl, dst + tot,
                        (char *)bp->data + (off + tot) % BSIZE, m) < 0)
            {
                brelse(bp);
                break;
            }
        }
        else
        {
            memmove((char *)dst + tot, bp->data + (off + tot) % BSIZE, m);
        }
        brelse(bp);
        tot += m;
    }
    return tot;
}

// 向 inode 写入数据
// user_src=1: src 是用户空间地址，使用 copyin
// user_src=0: src 是内核空间地址，使用 memmove
int writei(struct inode *ip, int user_src, uint64 src, uint32 off, uint32 n)
{
    if (off > ip->size || off + n < off)
        return -1;
    if (off + n > MAXFILE * BSIZE)
        return -1;

    uint32 tot = 0;
    while (tot < n)
    {
        uint32 bn = (off + tot) / BSIZE;
        uint32 addr = bmap(ip, bn);
        struct buf *bp = bread(ip->dev, addr);
        uint32 m = BSIZE - (off + tot) % BSIZE;
        if (m > n - tot)
            m = n - tot;
        if (user_src)
        {
            if (copyin(myproc()->user_pgtbl, (char *)bp->data + (off + tot) % BSIZE,
                       src + tot, m) < 0)
            {
                brelse(bp);
                break;
            }
        }
        else
        {
            memmove(bp->data + (off + tot) % BSIZE, (char *)src + tot, m);
        }
        bwrite(bp);
        brelse(bp);
        tot += m;
    }

    if (off + tot > ip->size)
        ip->size = off + tot;

    iupdate(ip);
    return tot;
}

// ==================== 目录操作 ====================

// 在目录中查找文件名
struct inode *dirlookup(struct inode *dp, char *name, int *poff)
{
    if (dp->type != T_DIR)
        panic("dirlookup: not a directory");

    for (uint32 off = 0; off < dp->size; off += sizeof(struct dirent))
    {
        struct dirent de;
        if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
            panic("dirlookup: readi");
        if (de.inum == 0)
            continue;
        if (strncmp(name, de.name, DIRSIZ) == 0)
        {
            if (poff)
                *poff = off;
            return iget(dp->dev, de.inum);
        }
    }
    return 0;
}

// 在目录中添加一个目录项
int dirlink(struct inode *dp, char *name, uint32 inum)
{
    // 检查是否已存在
    struct inode *ip = dirlookup(dp, name, 0);
    if (ip)
    {
        iput(ip);
        return -1;
    }

    // 查找空闲目录项
    struct dirent de;
    uint32 off;
    for (off = 0; off < dp->size; off += sizeof(de))
    {
        if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
            panic("dirlink: readi");
        if (de.inum == 0)
            break;
    }

    // 填写目录项
    de.inum = inum;
    strncpy(de.name, name, DIRSIZ);
    de.name[DIRSIZ - 1] = '\0';

    if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
        panic("dirlink: writei");

    return 0;
}

// ==================== 路径解析 ====================

// 进程当前工作目录
struct inode *cwd;

// 跳过路径中的 '/'，返回下一个路径分量
static char *skipelem(char *path, char *name)
{
    while (*path == '/')
        path++;
    if (*path == 0)
        return 0;

    int i;
    for (i = 0; i < DIRSIZ - 1 && *path && *path != '/'; i++)
        name[i] = *path++;
    name[i] = 0;

    while (*path == '/')
        path++;
    return path;
}

// 根据路径名查找 inode（返回已锁定的 inode）
static struct inode *namex(char *path, int nameiparent, char *name)
{
    struct inode *ip;

    if (*path == '/')
        ip = iget(1, ROOTINO);
    else {
        if (cwd == 0) {
            myprintf("namex: cwd is NULL!\n");
            return 0;
        }
        ip = idup(cwd);
    }

    while ((path = skipelem(path, name)) != 0)
    {
        ilock(ip);
        if (ip->type != T_DIR)
        {
            iunlockput(ip);
            return 0;
        }

        if (nameiparent && *path == '\0')
        {
            // 停在父目录，返回父目录（已锁定）
            iunlock(ip);
            return ip;
        }

        struct inode *next = dirlookup(ip, name, 0);
        iunlockput(ip);
        if (next == 0)
            return 0;
        ip = next;
    }

    if (nameiparent)
    {
        iput(ip);
        return 0;
    }

    return ip;
}

// 根据路径名查找 inode（返回已锁定的 inode）
struct inode *namei(char *path)
{
    char name[DIRSIZ];
    return namex(path, 0, name);
}

// 根据路径名查找父目录 inode，并将最后一分量存入 name
struct inode *nameiparent(char *path, char *name)
{
    return namex(path, 1, name);
}
