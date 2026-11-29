// 文件系统系统调用实现

#include "types.h"
#include "file.h"
#include "fcntl.h"
#include "fs.h"
#include "proc.h"
#include "vmem.h"
#include "syscall.h"
#include "string.h"

// 分配一个文件描述符并将 f 放入进程的 ofile
static int fdalloc(struct file *f)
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

// sys_open: 打开文件，返回文件描述符
uint64 sys_open(void)
{
    char path[MAXPATH];
    int omode;
    argstr(0, path, MAXPATH);
    argint(1, &omode);

    int fd;
    struct file *f;
    struct inode *ip;

    if (omode & O_CREATE)
    {
        // 创建新文件
        char name[DIRSIZ];
        struct inode *dp = nameiparent(path, name);
        if (dp == 0)
            return -1;
        ilock(dp);
        ip = dirlookup(dp, name, 0);
        if (ip == 0)
        {
            // 文件不存在，创建
            ip = ialloc(dp->dev, T_FILE);
            if (ip == 0)
            {
                iunlockput(dp);
                return -1;
            }
            ilock(ip);
            ip->nlink = 1;
            iupdate(ip);
            dirlink(dp, name, ip->inum);
        }
        else
        {
            ilock(ip);
        }
        iunlockput(dp);
    }
    else
    {
        // 打开已有文件
        ip = namei(path);
        if (ip == 0)
            return -1;
        ilock(ip);
        if (ip->type == T_DIR && omode != O_RDONLY)
        {
            iunlockput(ip);
            return -1;
        }
    }

    if ((f = file_alloc()) == 0 || (fd = fdalloc(f)) < 0)
    {
        if (f)
            file_close(f);
        iunlockput(ip);
        return -1;
    }

    f->type = FD_INODE;
    f->off = 0;
    f->ip = ip;
    f->readable = !(omode & O_WRONLY);
    f->writable = (omode & O_WRONLY) || (omode & O_RDWR);

    iunlock(ip);
    return fd;
}

// sys_read: 从文件描述符读取数据
uint64 sys_read(void)
{
    struct file *f;
    int fd, n;
    uint64 p;

    argint(0, &fd);
    argaddr(1, &p);
    argint(2, &n);

    if (fd < 0 || fd >= NOFILE)
        return -1;
    f = myproc()->ofile[fd];
    if (f == 0)
        return -1;

    return file_read(f, p, n);
}

// sys_write: 向文件描述符写入数据
uint64 sys_write(void)
{
    struct file *f;
    int fd, n;
    uint64 p;

    argint(0, &fd);
    argaddr(1, &p);
    argint(2, &n);

    if (fd < 0 || fd >= NOFILE)
        return -1;
    f = myproc()->ofile[fd];
    if (f == 0)
        return -1;

    return file_write(f, p, n);
}

// sys_close: 关闭文件描述符
uint64 sys_close(void)
{
    int fd;
    struct file *f;

    argint(0, &fd);
    if (fd < 0 || fd >= NOFILE)
        return -1;
    f = myproc()->ofile[fd];
    if (f == 0)
        return -1;
    myproc()->ofile[fd] = 0;
    file_close(f);
    return 0;
}

// sys_fstat: 获取文件状态
uint64 sys_fstat(void)
{
    struct file *f;
    int fd;
    uint64 st_addr;

    argint(0, &fd);
    argaddr(1, &st_addr);
    if (fd < 0 || fd >= NOFILE)
        return -1;
    f = myproc()->ofile[fd];
    if (f == 0)
        return -1;

    struct stat st;
    if (file_stat(f, &st) < 0)
        return -1;
    if (copyout(myproc()->user_pgtbl, st_addr, (char *)&st, sizeof(st)) < 0)
        return -1;
    return 0;
}

// sys_mkdir: 创建目录
uint64 sys_mkdir(void)
{
    char path[MAXPATH];
    argstr(0, path, MAXPATH);

    char name[DIRSIZ];
    struct inode *dp = nameiparent(path, name);
    if (dp == 0)
        return -1;

    ilock(dp);
    struct inode *ip = dirlookup(dp, name, 0);
    if (ip == 0)
    {
        ip = ialloc(dp->dev, T_DIR);
        if (ip == 0)
        {
            iunlockput(dp);
            return -1;
        }
        ilock(ip);
        ip->nlink = 2; // . 和 ..
        iupdate(ip);

        // 创建 . 目录项
        dirlink(ip, ".", ip->inum);
        // 创建 .. 目录项
        dirlink(ip, "..", dp->inum);

        // 在父目录中添加
        dirlink(dp, name, ip->inum);
    }
    else
    {
        iput(ip);
    }
    iunlockput(dp);
    if (ip)
        iunlockput(ip);
    return 0;
}

// sys_unlink: 删除文件
uint64 sys_unlink(void)
{
    char path[MAXPATH];
    argstr(0, path, MAXPATH);

    char name[DIRSIZ];
    struct inode *dp = nameiparent(path, name);
    if (dp == 0)
        return -1;

    ilock(dp);
    int off;
    struct inode *ip = dirlookup(dp, name, &off);
    if (ip == 0)
    {
        iunlockput(dp);
        return -1;
    }

    ilock(ip);
    if (ip->nlink < 1)
        panic("sys_unlink: nlink < 1");

    // 不能删除非空目录
    if (ip->type == T_DIR)
    {
        // 检查目录是否为空（只有 . 和 ..）
        struct dirent de;
        uint32 sz = ip->size;
        int empty = 1;
        for (uint32 o = 0; o < sz; o += sizeof(de))
        {
            if (readi(ip, 0, (uint64)&de, o, sizeof(de)) != sizeof(de))
            {
                empty = 0;
                break;
            }
            if (de.inum != 0 && strncmp(de.name, ".", DIRSIZ) != 0 &&
                strncmp(de.name, "..", DIRSIZ) != 0)
            {
                empty = 0;
                break;
            }
        }
        if (!empty)
        {
            iunlockput(ip);
            iunlockput(dp);
            return -1;
        }
    }

    // 从父目录中删除目录项
    struct dirent de;
    memset(&de, 0, sizeof(de));
    writei(dp, 0, (uint64)&de, off, sizeof(de));

    if (ip->type == T_DIR)
    {
        dp->nlink--;
        iupdate(dp);
    }
    iunlockput(dp);

    ip->nlink--;
    iupdate(ip);
    iunlockput(ip);
    return 0;
}

// sys_chdir: 改变当前工作目录
uint64 sys_chdir(void)
{
    char path[MAXPATH];
    argstr(0, path, MAXPATH);

    struct inode *ip = namei(path);
    if (ip == 0)
        return -1;
    ilock(ip);
    if (ip->type != T_DIR)
    {
        iunlockput(ip);
        return -1;
    }
    iunlock(ip);
    iput(cwd);
    cwd = ip;
    return 0;
}

// sys_dup: 复制文件描述符
uint64 sys_dup(void)
{
    struct file *f;
    int fd;

    argint(0, &fd);
    if (fd < 0 || fd >= NOFILE)
        return -1;
    f = myproc()->ofile[fd];
    if (f == 0)
        return -1;

    int newfd = fdalloc(f);
    if (newfd < 0)
        return -1;
    file_dup(f);
    return newfd;
}
