// touch: 创建新的 txt 文件，可从终端输入内容
#include "userlib.h"
#include "userio.h"
#include "ustring.h"

#define BUF_SIZE 512

// 检查文件名是否以 .txt 结尾
static int is_txt(const char *name)
{
    int len = strlen(name);
    if (len < 5)
        return 0;
    return strncmp(name + len - 4, ".txt", 4) == 0;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: touch <name.txt>\n");
        exit();
    }

    char *filename = argv[1];

    if (!is_txt(filename))
    {
        printf("touch: only .txt files are supported\n");
        exit();
    }

    int fd = open(filename, 0x202); // O_CREATE | O_RDWR
    if (fd < 0)
    {
        printf("touch: cannot create '%s'\n", filename);
        exit();
    }

    // 从终端逐行读取内容，空行结束
    char buf[BUF_SIZE];
    printf("Enter content (empty line to finish):\n");
    while (1)
    {
        int len = 0;
        while (len < BUF_SIZE - 1)
        {
            int c = getchar();
            if (c == '\r' || c == '\n')
            {
                putchar('\n');
                break;
            }
            if (c == 8 || c == 127)
            {
                if (len > 0)
                {
                    len--;
                    putchar(8);
                    putchar(' ');
                    putchar(8);
                }
                continue;
            }
            putchar(c);
            buf[len++] = (char)c;
        }
        buf[len] = '\0';

        // 空行表示输入结束
        if (len == 0)
            break;

        write(fd, buf, len);
        write(fd, "\n", 1);
    }

    close(fd);
    exit();
}
