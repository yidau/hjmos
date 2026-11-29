#include "userlib.h"
#include "userio.h"
#include "ustring.h"

#define DIRSIZ 28

struct dirent {
    unsigned short inum;
    char name[DIRSIZ];
};

struct stat {
    int dev;
    unsigned int ino;
    short type;
    short nlink;
    unsigned int size;
};

#define T_DIR  1
#define T_FILE 2

int main(int argc, char *argv[])
{
    char path[128];
    if (argc == 1)
    {
        path[0] = '.';
        path[1] = '\0';
    }
    else
    {
        strncpy(path, argv[1], 127);
        path[127] = '\0';
    }

    int fd = open(path, 0);
    if (fd < 0)
    {
        printf("ls: cannot access '%s'\n", path);
        exit();
    }

    struct stat st;
    if (fstat(fd, &st) < 0)
    {
        printf("ls: cannot stat '%s'\n", path);
        close(fd);
        exit();
    }

    if (st.type != T_DIR)
    {
        printf("%s\n", path);
        close(fd);
        exit();
    }

    // 读取目录项
    struct dirent de;
    while (read(fd, &de, sizeof(de)) == sizeof(de))
    {
        if (de.inum == 0)
            continue;
        // 跳过 . 和 ..
        if (de.name[0] == '.' && (de.name[1] == '\0' ||
            (de.name[1] == '.' && de.name[2] == '\0')))
            continue;
        printf("%s\n", de.name);
    }

    close(fd);
    exit();
}
