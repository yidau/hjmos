#include "myprintf.h"

spinlock_t print_lock;

int paniced;
void init_printf(void)
{
    init_lock(&print_lock);
    paniced = 0;
}

static void myput(char c, char **pp, char *end)
{
    if (*pp < end)
    {
        **pp = c;
        (*pp)++;
    }
}

static void print_long_dec(long d, char **pp, char *end)
{
    char buf[32];
    int i = 0;
    unsigned long x;

    if (d < 0)
    {
        myput('-', pp, end);
        x = (unsigned long)(-d);
    }
    else
    {
        x = (unsigned long)d;
    }

    if (x == 0)
    {
        myput('0', pp, end);
        return;
    }

    while (x > 0 && i < (int)sizeof(buf))
    {
        buf[i++] = '0' + (x % 10);
        x /= 10;
    }

    while (i > 0)
    {
        myput(buf[--i], pp, end);
    }
}

static void print_dec(int d, char **pp, char *end)
{
    char buf[32];
    int i = 0;
    unsigned int x;

    if (d < 0)
    {
        myput('-', pp, end);
        // 注意：这里没处理 INT_MIN 极端值，如果需要可以再专门处理
        x = (unsigned int)(-d);
    }
    else
    {
        x = (unsigned int)d;
    }

    if (x == 0)
    {
        myput('0', pp, end);
        return;
    }

    while (x > 0 && i < (int)sizeof(buf))
    {
        buf[i++] = '0' + (x % 10);
        x /= 10;
    }

    while (i > 0)
    {
        myput(buf[--i], pp, end);
    }
}

static void print_udec(unsigned int x, char **pp, char *end)
{
    char buf[32];
    int i = 0;

    if (x == 0)
    {
        myput('0', pp, end);
        return;
    }

    while (x > 0 && i < (int)sizeof(buf))
    {
        buf[i++] = '0' + (x % 10);
        x /= 10;
    }

    while (i > 0)
    {
        myput(buf[--i], pp, end);
    }
}

static void print_hex(unsigned long x, char **pp, char *end)
{
    char buf[32];
    int i = 0;
    const char *digits = "0123456789abcdef";

    if (x == 0)
    {
        myput('0', pp, end);
        return;
    }

    while (x > 0 && i < (int)sizeof(buf))
    {
        buf[i++] = digits[x & 0xf];
        x >>= 4;
    }

    while (i > 0)
    {
        myput(buf[--i], pp, end);
    }
}

// 带前导零填充的十六进制打印，如 %02x
static void print_hex_padded(unsigned long x, int width, char **pp, char *end)
{
    char buf[32];
    const char *digits = "0123456789abcdef";
    int i = 0;

    do {
        buf[i++] = digits[x & 0xf];
        x >>= 4;
    } while (x > 0 && i < (int)sizeof(buf));

    // 用前导零填充到指定宽度
    while (i < width)
        buf[i++] = '0';

    while (i > 0)
    {
        myput(buf[--i], pp, end);
    }
}

static void print_ptr(void *pval, char **pp, char *end)
{
    unsigned long x = (unsigned long)pval;
    const char *digits = "0123456789abcdef";
    int i;
    char buf[2 + sizeof(unsigned long) * 2]; // "0x" + 16 hex chars max (for 64bit)

    myput('0', pp, end);
    myput('x', pp, end);

    // 打印固定宽度：64 位地址 => 16 个十六进制数
    for (i = (int)(sizeof(unsigned long) * 2) - 1; i >= 0; i--)
    {
        buf[i] = digits[x & 0xf];
        x >>= 4;
    }
    for (i = 0; i < (int)(sizeof(unsigned long) * 2); i++)
    {
        myput(buf[i], pp, end);
    }
}

static void print_str(const char *s, char **pp, char *end)
{
    if (s == 0)
        s = "(null)";
    while (*s)
    {
        myput(*s++, pp, end);
    }
}

// printf 早期版
int myprintf(const char *fmt, ...)
{
    if (paniced)
    {
        while (1)
        {
        }
    }
    va_list args;
    va_start(args, fmt);

    char buf[1024];
    char *p = buf;
    char *end = buf + sizeof(buf) - 1;
    acquire_lock(&print_lock);
    for (int i = 0; fmt[i] != '\0'; i++)
    {
        if (fmt[i] != '%')
        {
            myput(fmt[i], &p, end);
            continue;
        }

        i++;
        char c = fmt[i];
        if (c == '\0')
        {
            myput('%', &p, end);
            break;
        }

        // 处理 0 填充宽度，如 %02x, %04x
        int pad_zero = 0;
        int pad_width = 0;
        if (c == '0' && fmt[i + 1] >= '1' && fmt[i + 1] <= '9')
        {
            i++;
            pad_zero = 1;
            while (fmt[i] >= '0' && fmt[i] <= '9')
            {
                pad_width = pad_width * 10 + (fmt[i] - '0');
                i++;
            }
            c = fmt[i];
            if (c == '\0')
            {
                myput('%', &p, end);
                break;
            }
        }

        // 处理长度修饰符 'l'
        if (c == 'l')
        {
            char next = fmt[i + 1];
            if (next == 'd')
            {
                i++; // 吃掉 'd'
                long ld = va_arg(args, long);
                print_long_dec(ld, &p, end);
                continue;
            }
            else if (next == 'x')
            {
                i++; // 已经写过的 %lx
                unsigned long xl = va_arg(args, unsigned long);
                print_hex(xl, &p, end);
                continue;
            }
            else
            {
                // 不支持的 "%l?"，就原样输出
                myput('%', &p, end);
                myput('l', &p, end);
                myput(next, &p, end);
                i++;
                continue;
            }
        }

        switch (c)
        {
        case 'd':
        {
            int d = va_arg(args, int);
            print_dec(d, &p, end);
            break;
        }
        case 'u':
        {
            unsigned int u = va_arg(args, unsigned int);
            print_udec(u, &p, end);
            break;
        }
        case 'x':
        {
            unsigned int x = va_arg(args, unsigned int);
            if (pad_zero)
                print_hex_padded((unsigned long)x, pad_width, &p, end);
            else
                print_hex((unsigned long)x, &p, end);
            break;
        }
        case 'p':
        {
            void *ptr = va_arg(args, void *);
            print_ptr(ptr, &p, end);
            break;
        }
        case 's':
        {
            const char *s = va_arg(args, const char *);
            print_str(s, &p, end);
            break;
        }
        case 'c':
        {
            int ch = va_arg(args, int);
            myput((char)ch, &p, end);
            break;
        }
        case '%':
        {
            myput('%', &p, end);
            break;
        }
        default:
            myput('%', &p, end);
            myput(c, &p, end);
            break;
        }
    }
    *p = '\0';
    uart_puts(buf);
    va_end(args);
    release_lock(&print_lock);
    return 0;
}

void printlogo(void)
{
    myprintf(
        "+=============================================+\n"
        "|                                             |\n"
        "|    _       _                                |\n"
        "|   | |     (_)                               |\n"
        "|   | |__    _  _ __ ___    ___   ___         |\n"
        "|   | '_ \\  | || '_ ` _ \\  / _ \\ / __|        |\n"
        "|   | | | | | || | | | | || (_) |\\__ \\        |\n"
        "|   |_| |_| | ||_| |_| |_| \\___/ |___/        |\n"
        "|          _/ |                               |\n"
        "|         |__/                                |\n"
        "|                                             |\n"
        "+---------------------------------------------+\n"
        "|          Welcome to HJMOS System            |\n"
        "+=============================================+\n");
}

void panic(char *s)
{
    paniced = 1;
    acquire_lock(&print_lock);
    sys_uart_puts(s);
    while (1)
    {
    }
}