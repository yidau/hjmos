#include "userio.h"
#include "userlib.h"
#include "ustring.h"

#define MAX_ARGS 16
#define MAX_INPUT 256
#define DIRSIZ 28

// 用户态维护的当前工作目录（绝对路径）
static char cwd_path[MAX_INPUT] = "/";

// 更新 cwd_path：处理 cd 的目标路径
static void update_cwd(const char *path)
{
    char tmp[MAX_INPUT];

    if (path[0] == '/')
    {
        // 绝对路径
        strncpy(tmp, path, MAX_INPUT - 1);
        tmp[MAX_INPUT - 1] = '\0';
    }
    else
    {
        // 相对路径：拼接 cwd + / + path
        int clen = strlen(cwd_path);
        int plen = strlen(path);
        if (clen + 1 + plen >= MAX_INPUT)
            return;
        memmove(tmp, cwd_path, clen);
        tmp[clen] = '/';
        memmove(tmp + clen + 1, path, plen + 1);
    }

    // 规范化：去除多余的 / 和处理 ..
    char resolved[MAX_INPUT];
    memset(resolved, 0, sizeof(resolved));
    resolved[0] = '/';

    int ri = 0; // resolved 的写入位置（最后一个 / 的位置）
    char *p = tmp;
    if (*p == '/')
        p++;

    while (*p)
    {
        // 跳过连续的 /
        while (*p == '/')
            p++;
        if (*p == '\0')
            break;

        // 提取一个分量
        char comp[DIRSIZ];
        int ci = 0;
        while (*p && *p != '/')
        {
            if (ci < DIRSIZ - 1)
                comp[ci++] = *p;
            p++;
        }
        comp[ci] = '\0';

        if (strncmp(comp, "..", 3) == 0)
        {
            // 回退到上一级
            if (ri > 0)
            {
                ri--;
                while (ri > 0 && resolved[ri] != '/')
                    ri--;
            }
            resolved[ri + 1] = '\0';
        }
        else if (strncmp(comp, ".", 2) == 0)
        {
            // 忽略 .
        }
        else
        {
            // 追加分量
            if (ri > 0) // 不是根目录
            {
                resolved[++ri] = '/';
            }
            for (int k = 0; comp[k]; k++)
            {
                resolved[++ri] = comp[k];
            }
            resolved[ri + 1] = '\0';
        }
    }

    // 空路径视为 /
    if (resolved[0] == '\0')
    {
        resolved[0] = '/';
        resolved[1] = '\0';
    }

    strncpy(cwd_path, resolved, MAX_INPUT - 1);
    cwd_path[MAX_INPUT - 1] = '\0';
}

static int readline(char *buf, int max)
{
    int i = 0;
    while (i < max - 1)
    {
        int c = getchar();
        if (c == '\r' || c == '\n')
        {
            putchar('\n');
            break;
        }
        if (c == 8 || c == 127) /* backspace / delete */
        {
            if (i > 0)
            {
                i--;
                putchar(8);
                putchar(' ');
                putchar(8);
            }
            continue;
        }
        putchar(c);
        buf[i++] = (char)c;
    }
    buf[i] = '\0';
    return i;
}

static char *skip_spaces(char *s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    return s;
}
/* 把输入行按空格拆分成 argv 数组，返回 argc */
static int parse(char *line, char **argv, int max_args)
{
    int argc = 0;
    char *p = line;

    while (*p && argc < max_args - 1)
    {
        p = skip_spaces(p);
        if (*p == '\0')
            break;

        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p)
        {
            *p = '\0';
            p++;
        }
    }
    argv[argc] = 0;
    return argc;
}
void printlog()
{

    printf("+=============================================+\n");
    printf("|                                             |\n");
    printf("|    _       _                                |\n");
    printf("|   | |     (_)                               |\n");
    printf("|   | |__    _  _ __ ___    ___   ___         |\n");
    printf("|   | '_ \\  | || '_ ` _ \\  / _ \\ / __|        |\n");
    printf("|   | | | | | || | | | | || (_) |\\__ \\        |\n");
    printf("|   |_| |_| | ||_| |_| |_| \\___/ |___/        |\n");
    printf("|          _/ |                               |\n");
    printf("|         |__/                                |\n");
    printf("|                                             |\n");
    printf("+---------------------------------------------+\n");
    printf("|          Welcome to HJMOS System            |\n");
    printf("+=============================================+\n");
}

// 需要用 cwd 替换默认路径的命令列表
static int needs_cwd(const char *cmd)
{
    return strncmp(cmd, "ls", 3) == 0 ||
           strncmp(cmd, "cat", 4) == 0 ||
           strncmp(cmd, "rm", 3) == 0 ||
           strncmp(cmd, "mkdir", 6) == 0 ||
           strncmp(cmd, "touch", 6) == 0;
}

int main()
{
    // printf("\033[2J\033[H");
    printlog();
    char line[MAX_INPUT];
    char *argv[MAX_ARGS];
    while (1)
    {
        printf("hjm%s$ ", cwd_path);
        int len = readline(line, MAX_INPUT);
        if (len == 0)
            continue;
        int argc = parse(line, argv, MAX_ARGS);
        if (argc == 0)
            continue;
        if (strncmp(argv[0], "exit", sizeof("exit")) == 0)
        {
            printf("thanks for using\n");
            exit();
        }
        if (strncmp(argv[0], "help", 5) == 0)
        {
            printf("Available commands:\n");
            printf("  ls        List directory contents\n");
            printf("  cat       Display file contents\n");
            printf("  cd        Change directory\n");
            printf("  mkdir     Create directory\n");
            printf("  rm        Remove file\n");
            printf("  touch     Create new .txt file\n");
            printf("  vi        Edit .txt file\n");
            printf("  help      Show this help\n");
            printf("  exit      Exit shell\n");
            continue;
        }
        if (strncmp(argv[0], "cd", 2) == 0)
        {
            if (argc < 2)
            {
                printf("cd: missing argument\n");
            }
            else if (chdir(argv[1]) < 0)
            {
                printf("cd: %s: No such file or directory\n", argv[1]);
            }
            else
            {
                update_cwd(argv[1]);
            }
            continue;
        }
        // 对于 ls/cat/rm/mkdir，如果没有路径参数，自动补上 cwd_path
        if (needs_cwd(argv[0]) && argc == 1)
        {
            argv[1] = cwd_path;
            argv[2] = 0;
            argc = 2;
        }
        int pid = fork();
        if (pid < 0)
        {
            printf("shell: fork failed\n");
            continue;
        }
        if (pid == 0)
        {
            int ret = exec(argv[0], argv);
            if (ret < 0)
            {
                printf("shell: exec '%s' failed\n", argv[0]);
                continue;
            }
            exit();
        }
        else
        {
            wait();
        }
    }

    exit();
}
