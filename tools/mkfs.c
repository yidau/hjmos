// mkfs.c — 构建 HJMOS 文件系统镜像
// 主机程序，使用 host gcc 编译
// 用法: mkfs <image_file> <source_directory>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

// ====== 与 kernel/fs.h 保持一致的磁盘数据结构 ======

#define BSIZE 1024
#define NDIRECT 12
#define NINDIRECT (BSIZE / sizeof(unsigned int))  // 256
#define NDINDIRECT (NINDIRECT * NINDIRECT)
#define MAXFILE (NDIRECT + NINDIRECT + NDINTIRECT)

#define DIRSIZ 28

#define T_DIR  1
#define T_FILE 2

#define FS_MAGIC 0x484A4D46  // "HJMF"
#define ROOTINO 1

#define NINODES 200

#define FSSIZE 1000

struct superblock {
    unsigned int magic;
    unsigned int size;
    unsigned int nblocks;
    unsigned int ninodes;
    unsigned int nlog;
    unsigned int logstart;
    unsigned int inodestart;
    unsigned int bmapstart;
};

struct dinode {
    int type;
    int nlink;
    unsigned int size;
    unsigned int addrs[NDIRECT];
    unsigned int indirect;
    unsigned int double_indirect;
};

struct dirent_fs {
    unsigned short inum;
    char name[DIRSIZ];
};

// 每块 inode 数
#define IPB (BSIZE / sizeof(struct dinode))

// 每位图块管理的块数
#define BPB (BSIZE * 8)

// ====== 全局变量 ======

unsigned char img[FSSIZE * BSIZE];  // 整个文件系统镜像
struct superblock sb;               // 超级块
unsigned int next_inode = 1;        // 下一个可用 inode 号
unsigned int next_data_block;       // 下一个可用数据块号

// ====== 辅助函数 ======

// 获取镜像中某块的指针
void *blk(unsigned int b)
{
    return img + b * BSIZE;
}

// 读取 inode
struct dinode *dinode_get(unsigned int inum)
{
    unsigned int bn = inum / IPB + sb.inodestart;
    unsigned int off = inum % IPB;
    return (struct dinode *)blk(bn) + off;
}

// 写入 inode
void winode(unsigned int inum, struct dinode *ip)
{
    struct dinode *dst = dinode_get(inum);
    *dst = *ip;
}

// 分配一个 inode
unsigned int ialloc(int type)
{
    unsigned int inum = next_inode++;
    if (inum >= NINODES)
    {
        fprintf(stderr, "mkfs: too many inodes\n");
        exit(1);
    }
    struct dinode di;
    memset(&di, 0, sizeof(di));
    di.type = type;
    di.nlink = (type == T_DIR) ? 2 : 1;
    winode(inum, &di);
    return inum;
}

// 分配一个数据块
unsigned int balloc_data(void)
{
    unsigned int b = next_data_block++;
    if (b >= sb.size)
    {
        fprintf(stderr, "mkfs: out of data blocks\n");
        exit(1);
    }
    // 在位图中标记
    unsigned char *bm = blk(sb.bmapstart);
    bm[b / 8] |= (1 << (b % 8));
    // 零化该块
    memset(blk(b), 0, BSIZE);
    return b;
}

// 向 inode 追加数据，返回追加的字节数
void iappend(unsigned int inum, void *pdata, int n)
{
    struct dinode *ip = dinode_get(inum);
    unsigned int off = ip->size;
    char *p = (char *)pdata;

    while (n > 0)
    {
        unsigned int bn = off / BSIZE;
        unsigned int m = BSIZE - off % BSIZE;
        if (m > (unsigned int)n)
            m = n;

        // 获取或分配该逻辑块对应的物理块
        unsigned int addr;
        if (bn < NDIRECT)
        {
            if (ip->addrs[bn] == 0)
                ip->addrs[bn] = balloc_data();
            addr = ip->addrs[bn];
        }
        else if (bn < NDIRECT + NINDIRECT)
        {
            if (ip->indirect == 0)
                ip->indirect = balloc_data();
            unsigned int *a = (unsigned int *)blk(ip->indirect);
            unsigned int idx = bn - NDIRECT;
            if (a[idx] == 0)
            {
                a[idx] = balloc_data();
            }
            addr = a[idx];
        }
        else
        {
            // 二次间址
            if (ip->double_indirect == 0)
                ip->double_indirect = balloc_data();
            unsigned int *a = (unsigned int *)blk(ip->double_indirect);
            unsigned int bn2 = bn - NDIRECT - NINDIRECT;
            unsigned int idx1 = bn2 / NINDIRECT;
            unsigned int idx2 = bn2 % NINDIRECT;
            if (a[idx1] == 0)
                a[idx1] = balloc_data();
            unsigned int *b = (unsigned int *)blk(a[idx1]);
            if (b[idx2] == 0)
                b[idx2] = balloc_data();
            addr = b[idx2];
        }

        // 写入数据
        memmove((char *)blk(addr) + off % BSIZE, p, m);
        off += m;
        p += m;
        n -= m;
    }

    ip->size = off;
    winode(inum, ip);
}

// 在目录中添加目录项
void add_dirent(unsigned int dir_inum, unsigned int child_inum, char *name)
{
    struct dirent_fs de;
    memset(&de, 0, sizeof(de));
    de.inum = child_inum;
    strncpy(de.name, name, DIRSIZ - 1);
    de.name[DIRSIZ - 1] = '\0';
    iappend(dir_inum, &de, sizeof(de));
}

// ====== 主函数 ======

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Usage: mkfs <image> <directory>\n");
        exit(1);
    }

    char *imgfile = argv[1];
    char *srcdir = argv[2];

    // 1. 初始化镜像（全零）
    memset(img, 0, sizeof(img));

    // 2. 计算布局
    int nlog = 30;  // LOGSIZE
    int ninodeblocks = (NINODES + IPB - 1) / IPB;
    int nbitmap = (FSSIZE + BPB - 1) / BPB;

    sb.magic = FS_MAGIC;
    sb.size = FSSIZE;
    sb.ninodes = NINODES;
    sb.nlog = nlog;
    sb.logstart = 2;
    sb.inodestart = sb.logstart + nlog;
    sb.bmapstart = sb.inodestart + ninodeblocks;
    sb.nblocks = FSSIZE - sb.bmapstart - nbitmap;

    // 数据区从位图之后开始
    next_data_block = sb.bmapstart + nbitmap;

    // 3. 在位图中标记所有元数据块为已使用（0 ~ bmapstart+nbitmap-1）
    // 这样内核的 balloc 不会分配这些块
    unsigned char *bm = blk(sb.bmapstart);
    for (int b = 0; b < sb.bmapstart + nbitmap; b++)
    {
        bm[b / 8] |= (1 << (b % 8));
    }

    // 4. 写入超级块（block 1）
    memmove(blk(1), &sb, sizeof(sb));

    // 4. 创建根目录
    unsigned int root_inum = ialloc(T_DIR);
    if (root_inum != ROOTINO)
    {
        fprintf(stderr, "mkfs: root inode not 1\n");
        exit(1);
    }
    // 添加 . 和 .. 到根目录
    add_dirent(root_inum, root_inum, ".");
    add_dirent(root_inum, root_inum, "..");

    // 5. 遍历源目录，添加文件
    DIR *dir = opendir(srcdir);
    if (dir == 0)
    {
        fprintf(stderr, "mkfs: cannot open directory %s\n", srcdir);
        exit(1);
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != 0)
    {
        // 跳过 . 和 ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        // 只处理 .txt 文件
        int len = strlen(entry->d_name);
        if (len < 5 || strcmp(entry->d_name + len - 4, ".txt") != 0)
            continue;

        // 构造完整路径
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s/%s", srcdir, entry->d_name);

        // 读取文件内容
        FILE *f = fopen(filepath, "rb");
        if (f == 0)
        {
            fprintf(stderr, "mkfs: cannot open %s\n", filepath);
            continue;
        }

        // 获取文件大小
        fseek(f, 0, SEEK_END);
        long fsize = ftell(f);
        fseek(f, 0, SEEK_SET);

        // 读取文件内容
        char *data = (char *)malloc(fsize);
        if (data == 0)
        {
            fprintf(stderr, "mkfs: malloc failed\n");
            fclose(f);
            continue;
        }
        fread(data, 1, fsize, f);
        fclose(f);

        // 创建文件 inode
        unsigned int file_inum = ialloc(T_FILE);

        // 写入文件数据
        if (fsize > 0)
            iappend(file_inum, data, fsize);

        // 在根目录添加目录项
        add_dirent(root_inum, file_inum, entry->d_name);

        printf("mkfs: added %s (%ld bytes, inode %d)\n",
               entry->d_name, fsize, file_inum);

        free(data);
    }

    closedir(dir);

    // 6. 写入镜像文件
    FILE *out = fopen(imgfile, "wb");
    if (out == 0)
    {
        fprintf(stderr, "mkfs: cannot create %s\n", imgfile);
        exit(1);
    }
    fwrite(img, 1, FSSIZE * BSIZE, out);
    fclose(out);

    printf("mkfs: created %s (%d blocks, %d inodes, %d data blocks)\n",
           imgfile, FSSIZE, NINODES, sb.nblocks);

    return 0;
}
