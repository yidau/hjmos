// 文件操作实现
// 管理系统级打开文件表和文件描述符

#include "file.h"
#include "proc.h"
#include "bcache.h"
#include "string.h"

// 文件表
struct ftable_struct ftable;

// 初始化文件表
void file_init(void)
{
    init_lock(&ftable.lk);
    for (int i = 0; i < NFILE; i++)
    {
        ftable.file[i].type = FD_NONE;
        ftable.file[i].ref = 0;
    }
}

// 分配一个文件结构
struct file *file_alloc(void)
{
    acquire_lock(&ftable.lk);
    for (int i = 0; i < NFILE; i++)
    {
        if (ftable.file[i].ref == 0)
        {
            ftable.file[i].ref = 1;
            release_lock(&ftable.lk);
            return &ftable.file[i];
        }
    }
    release_lock(&ftable.lk);
    return 0;
}

// 增加文件引用计数
struct file *file_dup(struct file *f)
{
    acquire_lock(&ftable.lk);
    if (f->ref < 1)
        panic("file_dup");
    f->ref++;
    release_lock(&ftable.lk);
    return f;
}

// 关闭文件，减少引用计数
void file_close(struct file *f)
{
    acquire_lock(&ftable.lk);
    if (f->ref < 1)
        panic("file_close");
    if (--f->ref > 0)
    {
        release_lock(&ftable.lk);
        return;
    }

    // ref == 0，释放文件结构
    struct inode *ip = f->ip;
    f->ref = 0;
    f->type = FD_NONE;
    release_lock(&ftable.lk);

    if (ip)
        iput(ip);
}

// 获取文件状态
int file_stat(struct file *f, struct stat *st)
{
    if (f->type == FD_INODE)
    {
        ilock(f->ip);
        st->dev = f->ip->dev;
        st->ino = f->ip->inum;
        st->type = f->ip->type;
        st->nlink = f->ip->nlink;
        st->size = f->ip->size;
        iunlock(f->ip);
        return 0;
    }
    return -1;
}

// 从文件读取数据到用户空间
int file_read(struct file *f, uint64 addr, int n)
{
    if (f->readable == 0)
        return -1;

    if (f->type == FD_INODE)
    {
        ilock(f->ip);
        int r = readi(f->ip, 1, addr, f->off, n);
        if (r > 0)
            f->off += r;
        iunlock(f->ip);
        return r;
    }
    return -1;
}

// 从用户空间向文件写入数据
int file_write(struct file *f, uint64 addr, int n)
{
    if (f->writable == 0)
        return -1;

    if (f->type == FD_INODE)
    {
        // 写操作需要分块进行，每次最多写 MAXOPBLOCKS 个块
        int max = ((MAXOPBLOCKS - 1 - 1 - 2) / 2) * BSIZE;
        int r = 0;
        while (r < n)
        {
            int n1 = n - r;
            if (n1 > max)
                n1 = max;

            ilock(f->ip);
            int n2 = writei(f->ip, 1, addr + r, f->off, n1);
            if (n2 > 0)
                f->off += n2;
            iunlock(f->ip);

            if (n2 != n1)
                break;
            r += n2;
        }
        return r == 0 ? -1 : r;
    }
    return -1;
}

// 为当前进程分配一个文件描述符
int fd_alloc(struct file *f)
{
    struct proc *p = myproc();
    for (int fd = 0; fd < NOFILE; fd++)
    {
        if (p->ofile[fd] == 0)
        {
            p->ofile[fd] = f;
            return fd;
        }
    }
    return -1;
}
