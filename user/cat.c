#include "userlib.h"
#include "userio.h"

int main(int argc, char *argv[])
{
    char buf[512];

    if (argc <= 1)
    {
        // 从 stdin 读取（暂不支持，直接退出）
        exit();
    }

    for (int i = 1; i < argc; i++)
    {
        int fd = open(argv[i], 0);
        if (fd < 0)
        {
            printf("cat: cannot open %s\n", argv[i]);
            continue;
        }
        int n;
        while ((n = read(fd, buf, sizeof(buf))) > 0)
        {
            for (int j = 0; j < n; j++)
                putchar(buf[j]);
        }
        close(fd);
    }

    exit();
}
