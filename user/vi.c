// vi: 简易文本编辑器
// 模式: Normal / Insert / Command
// Normal: h j k l 移动, i 进入插入, x 删字符, dd 删行, o 新行, : 进入命令
// Insert: 输入文字, Backspace 删除, Esc 回 Normal
// Command: w 保存, q 退出, wq 保存退出, q! 强制退出

#include "userlib.h"
#include "userio.h"
#include "ustring.h"

#define MAX_LINES 200
#define MAX_LINE  256
#define SCR_ROWS  24
#define SCR_COLS  80

// 文件缓冲区
static char lines[MAX_LINES][MAX_LINE];
static int nlines;
static int dirty;

// 光标与视口
static int row, col;
static int top; // 视口首行

// 文件名
static char filename[128];

// ANSI 转义
#define ESC "\033"
#define CLRSCR  ESC "[2J"
#define HOME    ESC "[H"
#define CLRLEN  ESC "[K"
#define CURSOR(r,c) printf(ESC "[%d;%dH", (r), (c))

// ====== 缓冲区操作 ======

static void buf_init(void)
{
    nlines = 1;
    lines[0][0] = '\0';
    dirty = 0;
    row = col = top = 0;
}

static int buf_insert_char(int r, int c, char ch)
{
    if (r >= MAX_LINES)
        return -1;
    int len = strlen(lines[r]);
    if (len >= MAX_LINE - 1)
        return -1;
    // 后移
    for (int i = len; i >= c; i--)
        lines[r][i + 1] = lines[r][i];
    lines[r][c] = ch;
    dirty = 1;
    return 0;
}

static void buf_delete_char(int r, int c)
{
    int len = strlen(lines[r]);
    if (c < 0 || c >= len)
        return;
    for (int i = c; i < len; i++)
        lines[r][i] = lines[r][i + 1];
    dirty = 1;
}

static void buf_break_line(int r, int c)
{
    if (nlines >= MAX_LINES)
        return;
    // 行 r 在 col c 处拆分，后半部分移到新行 r+1
    // 先把 r+1 之后的行往后挪
    for (int i = nlines; i > r + 1; i--)
        memmove(lines[i], lines[i - 1], MAX_LINE);
    nlines++;
    // 复制后半部分
    int len = strlen(lines[r]);
    memmove(lines[r + 1], lines[r] + c, len - c + 1);
    lines[r][c] = '\0';
    dirty = 1;
}

static void buf_delete_line(int r)
{
    if (nlines <= 1)
    {
        lines[0][0] = '\0';
        dirty = 1;
        return;
    }
    for (int i = r; i < nlines - 1; i++)
        memmove(lines[i], lines[i + 1], MAX_LINE);
    nlines--;
    lines[nlines][0] = '\0';
    dirty = 1;
}

// ====== 文件 I/O ======

static int load_file(const char *path)
{
    int fd = open(path, 0);
    if (fd < 0)
    {
        // 文件不存在，创建空缓冲
        buf_init();
        return 0;
    }
    buf_init();
    nlines = 0;

    char ch;
    int pos = 0;
    while (read(fd, &ch, 1) == 1)
    {
        if (ch == '\n')
        {
            lines[nlines][pos] = '\0';
            nlines++;
            pos = 0;
            if (nlines >= MAX_LINES)
                break;
        }
        else if (pos < MAX_LINE - 1)
        {
            lines[nlines][pos++] = ch;
        }
    }
    if (pos > 0 || nlines == 0)
    {
        lines[nlines][pos] = '\0';
        nlines++;
    }
    close(fd);
    dirty = 0;
    return 0;
}

static int save_file(const char *path)
{
    int fd = open(path, 0x202); // O_CREATE | O_RDWR
    if (fd < 0)
        return -1;
    for (int i = 0; i < nlines; i++)
    {
        write(fd, lines[i], strlen(lines[i]));
        if (i < nlines - 1)
            write(fd, "\n", 1);
    }
    close(fd);
    dirty = 0;
    return 0;
}

// ====== 显示 ======

static void screen_show(void)
{
    // 清屏
    printf(CLRSCR HOME);
    // 显示标题栏
    printf("=== vi: %s %s===", filename, dirty ? "[modified] " : "");
    for (int i = strlen(filename) + (dirty ? 14 : 1) + 9; i < SCR_COLS - 1; i++)
        putchar(' ');
    // 显示内容区（行号 + 文本）
    int view_lines = SCR_ROWS - 3; // 留出标题栏、空行、状态栏
    for (int i = 0; i < view_lines; i++)
    {
        int lr = top + i;
        printf(ESC "[%d;1H" CLRLEN, i + 2); // 行号从2开始
        if (lr < nlines)
        {
            // 行号
            if (lr == row)
                printf(ESC "[7m"); // 反色高亮当前行号
            printf("%3d ", lr + 1);
            if (lr == row)
                printf(ESC "[0m");
            // 内容
            int len = strlen(lines[lr]);
            int start = 0;
            // 简单水平滚动：如果 col >= SCR_COLS - 5, 偏移
            if (col >= SCR_COLS - 5)
                start = col - (SCR_COLS - 10);
            for (int j = start; j < len && j - start < SCR_COLS - 5; j++)
                putchar(lines[lr][j]);
        }
        else
        {
            printf("    ~"); // 空行标记
        }
    }
}

static void status_bar(const char *msg)
{
    printf(ESC "[%d;1H" CLRLEN, SCR_ROWS);
    printf("%s", msg);
}

static void place_cursor(void)
{
    int screen_row = row - top + 2; // +2: 标题栏 + 1-based
    int screen_col = col + 5;       // +5: 行号宽度
    if (col >= SCR_COLS - 5)
        screen_col = col - (col - SCR_COLS + 10) + 5;
    CURSOR(screen_row, screen_col);
}

// ====== 命令模式 ======

// 返回: 0=继续, 1=退出
static int command_mode(void)
{
    char cmd[32];
    status_bar(":");
    // 读取命令
    int i = 0;
    while (i < 31)
    {
        int c = getchar();
        if (c == '\r' || c == '\n')
            break;
        if (c == 27) // Esc 取消
        {
            status_bar("");
            return 0;
        }
        if (c == 8 || c == 127)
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
        cmd[i++] = (char)c;
        putchar(c);
    }
    cmd[i] = '\0';

    if (strncmp(cmd, "wq", 3) == 0)
    {
        if (save_file(filename) < 0)
        {
            status_bar("write error!");
            return 0;
        }
        return 1; // 退出
    }
    else if (strncmp(cmd, "w", 2) == 0)
    {
        if (save_file(filename) < 0)
            status_bar("write error!");
        else
            status_bar("saved.");
    }
    else if (strncmp(cmd, "q!", 3) == 0)
    {
        return 1; // 强制退出
    }
    else if (strncmp(cmd, "q", 2) == 0)
    {
        if (dirty)
            status_bar("no write! use :q! to force quit");
        else
            return 1;
    }
    else
    {
        status_bar("unknown command");
    }
    return 0;
}

// ====== 主循环 ======

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: vi <file.txt>\n");
        exit();
    }

    int len = strlen(argv[1]);
    if (len < 5 || strncmp(argv[1] + len - 4, ".txt", 4) != 0)
    {
        printf("vi: only .txt files are supported\n");
        exit();
    }

    strncpy(filename, argv[1], sizeof(filename) - 1);
    filename[sizeof(filename) - 1] = '\0';

    load_file(filename);

    int mode = 0; // 0=normal, 1=insert

    screen_show();
    status_bar("-- NORMAL --");
    place_cursor();

    while (1)
    {
        int c = getchar();

        if (c == 27)
        {
            // Esc: 回 Normal 模式
            mode = 0;
            status_bar("-- NORMAL --");
            screen_show();
            place_cursor();
            continue;
        }

        if (mode == 0)
        {
            // ===== Normal 模式 =====
            switch (c)
            {
            case 'h': // 左
                if (col > 0) col--;
                break;
            case 'l': // 右
                if (col < (int)strlen(lines[row])) col++;
                break;
            case 'j': // 下
                if (row < nlines - 1)
                {
                    row++;
                    if (col > (int)strlen(lines[row]))
                        col = strlen(lines[row]);
                }
                break;
            case 'k': // 上
                if (row > 0)
                {
                    row--;
                    if (col > (int)strlen(lines[row]))
                        col = strlen(lines[row]);
                }
                break;
            case 'i': // 进入插入
                mode = 1;
                status_bar("-- INSERT --");
                place_cursor();
                continue;
            case 'a': // 在光标后插入
                mode = 1;
                if (col < (int)strlen(lines[row]))
                    col++;
                status_bar("-- INSERT --");
                place_cursor();
                continue;
            case 'A': // 行尾插入
                mode = 1;
                col = strlen(lines[row]);
                status_bar("-- INSERT --");
                place_cursor();
                continue;
            case 'o': // 在下方插入新行
                if (nlines < MAX_LINES)
                {
                    row++;
                    col = 0;
                    // 插入空行
                    for (int i = nlines; i > row; i--)
                        memmove(lines[i], lines[i - 1], MAX_LINE);
                    lines[row][0] = '\0';
                    nlines++;
                    dirty = 1;
                    mode = 1;
                    status_bar("-- INSERT --");
                }
                break;
            case 'x': // 删除光标处字符
                buf_delete_char(row, col);
                if (col > (int)strlen(lines[row]) && col > 0)
                    col--;
                break;
            case '0': // 行首
                col = 0;
                break;
            case '$': // 行尾
                col = strlen(lines[row]);
                break;
            case 'G': // 文件末
                row = nlines - 1;
                col = 0;
                break;
            case 'd': // dd 删行
            {
                int c2 = getchar();
                if (c2 == 'd')
                {
                    buf_delete_line(row);
                    if (row >= nlines)
                        row = nlines - 1;
                    col = 0;
                }
                break;
            }
            case ':': // 命令模式
                if (command_mode())
                    goto quit;
                screen_show();
                break;
            }
            // 调整视口
            if (row < top)
                top = row;
            if (row >= top + SCR_ROWS - 3)
                top = row - SCR_ROWS + 4;
            screen_show();
            place_cursor();
        }
        else
        {
            // ===== Insert 模式 =====
            if (c == 8 || c == 127)
            {
                // Backspace
                if (col > 0)
                {
                    buf_delete_char(row, col - 1);
                    col--;
                }
                else if (row > 0)
                {
                    // 合并到上一行
                    int prev_len = strlen(lines[row - 1]);
                    if (prev_len + strlen(lines[row]) < MAX_LINE)
                    {
                        memmove(lines[row - 1] + prev_len, lines[row], strlen(lines[row]) + 1);
                        buf_delete_line(row);
                        row--;
                        col = prev_len;
                    }
                }
            }
            else if (c == '\r' || c == '\n')
            {
                // 回车换行
                buf_break_line(row, col);
                row++;
                col = 0;
            }
            else if (c >= 32 && c < 127)
            {
                // 普通字符
                if (buf_insert_char(row, col, (char)c) == 0)
                    col++;
            }
            // 调整视口
            if (row < top)
                top = row;
            if (row >= top + SCR_ROWS - 3)
                top = row - SCR_ROWS + 4;
            screen_show();
            status_bar("-- INSERT --");
            place_cursor();
        }
    }

quit:
    printf(CLRSCR HOME);
    exit();
}
