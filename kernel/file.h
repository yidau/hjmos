#ifndef FILE_H
#define FILE_H

#include "types.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"

#define NOFILE 16   // 每进程最大打开文件数
#define NFILE  100  // 系统最大打开文件数
#define NINODE 50   // inode 缓存大小

// 文件描述类型
enum fdtype { FD_NONE, FD_INODE, FD_DEVICE };

// 系统级打开文件表
struct file {
    enum fdtype type;
    int ref;            // 引用计数
    char readable;      // 可读
    char writable;      // 可写
    struct inode *ip;   // 指向 inode（FD_INODE 时有效）
    uint32 off;         // 当前读写偏移
};

// 用户可见的文件状态信息
struct stat {
    int32 dev;     // 设备号
    uint32 ino;    // inode 号
    int16 type;    // 文件类型
    int16 nlink;   // 链接数
    uint32 size;   // 文件大小
};

// 内存中的 inode（缓存自磁盘 dinode）
struct inode {
    uint32 dev;             // 设备号
    uint32 inum;            // inode 号
    int ref;                // 引用计数
    struct sleeplock lock;  // 睡眠锁
    int valid;              // 是否已从磁盘读取

    // 以下字段从 dinode 复制
    int32 type;
    int32 nlink;
    uint32 size;
    uint32 addrs[NDIRECT];
    uint32 indirect;
    uint32 double_indirect;
};

// inode 缓存
struct icache_struct {
    spinlock_t lk;
    struct inode inode[NINODE];
};

// 文件表
struct ftable_struct {
    spinlock_t lk;
    struct file file[NFILE];
};

extern struct icache_struct icache;
extern struct ftable_struct ftable;

// file.c 函数声明
void file_init(void);
struct file *file_alloc(void);
struct file *file_dup(struct file *);
void file_close(struct file *);
int file_stat(struct file *, struct stat *);
int file_read(struct file *, uint64, int);
int file_write(struct file *, uint64, int);
int fd_alloc(struct file *);

// inode 缓存函数声明
void icache_init(void);
struct inode *iget(uint32 dev, uint32 inum);
void iput(struct inode *);
void ilock(struct inode *);
void iunlock(struct inode *);
void iupdate(struct inode *);
struct inode *idup(struct inode *);
void itrunc(struct inode *);
void iunlockput(struct inode *);

// fs.c 函数声明
void fs_init(int dev);
void fs_init_late(void);
uint32 balloc(uint32 dev);
void bfree(uint32 dev, uint32 b);
uint32 bmap(struct inode *ip, uint32 bn);
struct inode *ialloc(uint32 dev, int16 type);
int readi(struct inode *ip, int user_dst, uint64 dst, uint32 off, uint32 n);
int writei(struct inode *ip, int user_src, uint64 src, uint32 off, uint32 n);
struct inode *dirlookup(struct inode *dp, char *name, int *poff);
int dirlink(struct inode *dp, char *name, uint32 inum);
struct inode *namei(char *path);
struct inode *nameiparent(char *path, char *name);

// log.c 函数声明
#include "log.h"

// 进程当前工作目录（在 proc.c 中设置）
extern struct inode *cwd;

#endif
