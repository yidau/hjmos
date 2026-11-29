#ifndef USERIO_H
#define USERIO_H

#include "userlib.h"

#define UART_PUTC 0
#define UART_PUTS 1
#define UART_GETC 2
#define UART_GETC_BLOCKING 3
#define UART_GETS_BLOCKING 4

#define BUFFER ((1L << (9 + 9 + 9 + 12 - 1)) - 3 * 4096)
#define PRINTF_BUFSZ 1024

typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type) __builtin_va_arg(ap, type)
#define va_end(ap) __builtin_va_end(ap)

/* ========== 基础系统调用封装 ========== */

static inline void uart_putc(char c)
{
    uart(UART_PUTC, (long)c);
}

static inline void uart_puts(const char *s)
{
    uart(UART_PUTS, (long)s);
}

static inline char uart_getc(void)
{
    return (char)uart(UART_GETC, 0);
}

static inline char uart_getc_blocking(void)
{
    return (char)uart(UART_GETC_BLOCKING, 0);
}

static inline int uart_gets_blocking(void)
{
    return uart(UART_GETS_BLOCKING, 0);
}

static inline int putchar(int c)
{
    uart_putc((char)c);
    return c;
}

static inline int getchar(void)
{
    return (int)uart_getc_blocking();
}

/* ========== 网卡系统调用 ========== */

#define NET_INFO 0
#define NET_SEND 1
#define NET_RECV 2

static inline int net_info(void)            { return net(NET_INFO, 0, 0); }
static inline int net_send(void *buf, int len) { return net(NET_SEND, (long)buf, (long)len); }
static inline int net_recv(void *buf)       { return net(NET_RECV, (long)buf, 0); }

/* ========== 字符串工具 ========== */

static inline int _strlen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

static inline int _isspace(int c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static inline int _isdigit(int c)
{
    return c >= '0' && c <= '9';
}

/* ========== atoi ========== */

__attribute__((unused)) static int atoi(const char *s)
{
    int val = 0;
    int neg = 0;

    // 跳过前导空白
    while (_isspace(*s))
        s++;

    // 符号
    if (*s == '-')
    {
        neg = 1;
        s++;
    }
    else if (*s == '+')
    {
        s++;
    }

    // 数字
    while (_isdigit(*s))
    {
        val = val * 10 + (*s - '0');
        s++;
    }

    return neg ? -val : val;
}

/* ========== 数字转字符串 ========== */

static int _utoa(char *buf, int bufsz, unsigned long val, int base, int uppercase)
{
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    int pos = bufsz - 1;
    buf[pos] = '\0';
    if (val == 0)
    {
        buf[--pos] = '0';
        return pos;
    }
    while (val && pos > 0)
    {
        buf[--pos] = digits[val % base];
        val /= base;
    }
    return pos;
}

// 带前导零填充的数字转字符串，如 %02x
static int _utoa_padded(char *buf, int bufsz, unsigned long val, int base, int uppercase, int width)
{
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    int pos = bufsz - 1;
    buf[pos] = '\0';
    int count = 0;
    do {
        buf[--pos] = digits[val % base];
        val /= base;
        count++;
    } while (val && pos > 0);
    // 用前导零填充到指定宽度
    while (count < width && pos > 0)
    {
        buf[--pos] = '0';
        count++;
    }
    return pos;
}

static int _itoa(char *buf, int bufsz, long val)
{
    int neg = 0;
    unsigned long uval;
    if (val < 0)
    {
        neg = 1;
        uval = (unsigned long)(-val);
    }
    else
    {
        uval = (unsigned long)val;
    }
    int pos = _utoa(buf, bufsz, uval, 10, 0);
    if (neg)
        buf[--pos] = '-';
    return pos;
}

/* ========== 内部：往输出缓冲区追加 ========== */

static inline int _buf_putc(char *outbuf, int outpos, int outmax, char c)
{
    if (outpos < outmax - 1)
        outbuf[outpos] = c;
    return outpos + 1;
}

static inline int _buf_puts(char *outbuf, int outpos, int outmax, const char *s)
{
    while (*s)
    {
        if (outpos < outmax - 1)
            outbuf[outpos] = *s;
        outpos++;
        s++;
    }
    return outpos;
}

/* ========== printf：先格式化到缓冲区，一次性输出 ========== */

__attribute__((unused)) static int printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);

    char outbuf[PRINTF_BUFSZ];
    int outpos = 0;
    int outmax = PRINTF_BUFSZ;
    char numbuf[32];

    for (int i = 0; fmt[i]; i++)
    {
        if (fmt[i] != '%')
        {
            outpos = _buf_putc(outbuf, outpos, outmax, fmt[i]);
            continue;
        }

        i++;
        if (!fmt[i])
            break;

        // 处理 0 填充宽度，如 %02x, %04x
        int pad_zero = 0;
        int pad_width = 0;
        if (fmt[i] == '0' && fmt[i + 1] >= '1' && fmt[i + 1] <= '9')
        {
            i++;
            pad_zero = 1;
            while (fmt[i] >= '0' && fmt[i] <= '9')
            {
                pad_width = pad_width * 10 + (fmt[i] - '0');
                i++;
            }
            if (!fmt[i])
                break;
        }

        switch (fmt[i])
        {
        case 'd':
        {
            long val = (long)va_arg(ap, int);
            int pos = _itoa(numbuf, sizeof(numbuf), val);
            outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            break;
        }
        case 'l':
        {
            if (fmt[i + 1] == 'd')
            {
                i++;
                long val = va_arg(ap, long);
                int pos = _itoa(numbuf, sizeof(numbuf), val);
                outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            }
            break;
        }
        case 'u':
        {
            unsigned int val = va_arg(ap, unsigned int);
            int pos = _utoa(numbuf, sizeof(numbuf), val, 10, 0);
            outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            break;
        }
        case 'x':
        {
            unsigned long val = va_arg(ap, unsigned long);
            int pos;
            if (pad_zero)
                pos = _utoa_padded(numbuf, sizeof(numbuf), val, 16, 0, pad_width);
            else
                pos = _utoa(numbuf, sizeof(numbuf), val, 16, 0);
            outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            break;
        }
        case 'X':
        {
            unsigned long val = va_arg(ap, unsigned long);
            int pos;
            if (pad_zero)
                pos = _utoa_padded(numbuf, sizeof(numbuf), val, 16, 1, pad_width);
            else
                pos = _utoa(numbuf, sizeof(numbuf), val, 16, 1);
            outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            break;
        }
        case 'p':
        {
            void *ptr = va_arg(ap, void *);
            outpos = _buf_puts(outbuf, outpos, outmax, "0x");
            int pos = _utoa(numbuf, sizeof(numbuf), (unsigned long)ptr, 16, 0);
            outpos = _buf_puts(outbuf, outpos, outmax, &numbuf[pos]);
            break;
        }
        case 's':
        {
            const char *s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
            outpos = _buf_puts(outbuf, outpos, outmax, s);
            break;
        }
        case 'c':
        {
            char c = (char)va_arg(ap, int);
            outpos = _buf_putc(outbuf, outpos, outmax, c);
            break;
        }
        case '%':
        {
            outpos = _buf_putc(outbuf, outpos, outmax, '%');
            break;
        }
        default:
        {
            outpos = _buf_putc(outbuf, outpos, outmax, '%');
            outpos = _buf_putc(outbuf, outpos, outmax, fmt[i]);
            break;
        }
        }
    }

    va_end(ap);

    // 截断保护
    int len = outpos < outmax - 1 ? outpos : outmax - 1;
    outbuf[len] = '\0';

    // 一次性输出
    uart_puts(outbuf);

    return len;
}

/* ========== scanf（行缓冲版本）========== */

__attribute__((unused)) static int scanf(const char *fmt, ...)
{
    int sz = uart_gets_blocking();
    if (sz <= 0)
        return 0;

    char line[512];
    for (int i = 0; i < sz && i < 511; i++)
        line[i] = ((char *)BUFFER)[i];
    line[sz < 511 ? sz : 511] = '\0';

    va_list ap;
    va_start(ap, fmt);

    int matched = 0;
    int pos = 0;

    for (int i = 0; fmt[i]; i++)
    {
        if (_isspace(fmt[i]))
        {
            while (pos < sz && _isspace(line[pos]))
                pos++;
            continue;
        }
        if (fmt[i] != '%')
        {
            if (pos >= sz || line[pos] != fmt[i])
                goto end;
            pos++;
            continue;
        }

        i++;
        if (!fmt[i])
            break;

        switch (fmt[i])
        {
        case 'd':
        {
            int *out = va_arg(ap, int *);
            while (pos < sz && _isspace(line[pos]))
                pos++;

            int neg = 0;
            if (pos < sz && line[pos] == '-')
            {
                neg = 1;
                pos++;
            }
            else if (pos < sz && line[pos] == '+')
            {
                pos++;
            }

            if (pos >= sz || !_isdigit(line[pos]))
                goto end;

            int val = 0;
            while (pos < sz && _isdigit(line[pos]))
            {
                val = val * 10 + (line[pos] - '0');
                pos++;
            }
            *out = neg ? -val : val;
            matched++;
            break;
        }
        case 's':
        {
            char *out = va_arg(ap, char *);
            while (pos < sz && _isspace(line[pos]))
                pos++;
            int j = 0;
            while (pos < sz && !_isspace(line[pos]))
            {
                out[j++] = line[pos++];
            }
            out[j] = '\0';
            if (j > 0)
                matched++;
            else
                goto end;
            break;
        }
        case 'c':
        {
            char *out = va_arg(ap, char *);
            if (pos >= sz)
                goto end;
            *out = line[pos++];
            matched++;
            break;
        }
        default:
            goto end;
        }
    }

end:
    va_end(ap);
    return matched;
}

#endif