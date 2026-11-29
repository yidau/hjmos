#include "uart.h"

struct buf_ring
{
    int8 buf[UART_BUF_SIZE];
    int32 head;
    int32 tail;
};

struct buf_ring read, write;

static inline int ring_empty(struct buf_ring *ring)
{
    return ring->head == ring->tail;
}
static inline int ring_full(struct buf_ring *ring)
{
    return (ring->head + 1) % UART_BUF_SIZE == ring->tail;
}
static inline int8 ring_pop(struct buf_ring *ring)
{
    int8 c = ring->buf[ring->tail];
    ring->tail = (ring->tail + 1) % UART_BUF_SIZE;
    return c;
}
static inline void ring_push(struct buf_ring *ring, int8 c)
{
    ring->buf[ring->head] = c;
    ring->head = (ring->head + 1) % UART_BUF_SIZE;
}
static spinlock_t uart_lock;
void init_uart()
{
    // 关闭中断
    uart_write_reg(IER, 0x00);
    // 设置波特率 38400 baud
    int8 lcr = uart_read_reg(LCR);
    uart_write_reg(LCR, lcr | (1 << 7));
    uart_write_reg(DLL, 0x03);
    uart_write_reg(DLM, 0x00);
    // 8数据位 无校验位 0停止位
    uart_write_reg(LCR, 0x3);

    // 启用 FIFO，清空收发 FIFO，触发阈值 1 字节
    uart_write_reg(FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);

    // 开启接收中断
    uart_write_reg(IER, IER_RX_ENABLE);

    init_lock(&uart_lock);
}
static void uart_write_start(void)
{
    while (!ring_empty(&write))
    {
        if ((uart_read_reg(LSR) & LSR_TX_IDLE) == 0)
            break;
        if (!ring_empty(&write))
        {
            uart_write_reg(THR, ring_pop(&write));
        }
    }
    if (ring_empty(&write))
        uart_write_reg(IER, uart_read_reg(IER) & ~IER_TX_ENABLE);
    else
        uart_write_reg(IER, uart_read_reg(IER) | IER_TX_ENABLE);
}

void uart_putc(int8 c)
{
    acquire_lock(&uart_lock);
    if (ring_full(&write))
    {
        while (!ring_empty(&write))
        {
            while ((uart_read_reg(LSR) & LSR_TX_IDLE) == 0)
            {
            }
            if (!ring_empty(&write))
            {
                uart_write_reg(THR, ring_pop(&write));
            }
        }
        while ((uart_read_reg(LSR) & LSR_TX_IDLE) == 0)
        {
        }
        uart_write_reg(THR, c);
    }
    else
    {
        ring_push(&write, c);
    }
    uart_write_start();
    release_lock(&uart_lock);
}

// 输出字符
void uart_puts(int8 *s)
{
    acquire_lock(&uart_lock);
    while (*s)
    {
        if (ring_full(&write))
        {
            while (!ring_empty(&write))
            {
                while ((uart_read_reg(LSR) & LSR_TX_IDLE) == 0)
                {
                }
                if (!ring_empty(&write))
                {
                    uart_write_reg(THR, ring_pop(&write));
                }
            }
        }
        ring_push(&write, *s++);
    }
    uart_write_start();
    release_lock(&uart_lock);
}

int8 uart_getc(void)
{
    acquire_lock(&uart_lock);
    int8 c;
    if (!ring_empty(&read))
        c = ring_pop(&read);
    else
        c = -1;
    release_lock(&uart_lock);
    return c;
}

// extern int myprintf(const char *fmt, ...);
extern void yield(void);
int8 uart_getc_blocking(void)
{
    while (1)
    {
        acquire_lock(&uart_lock);
        if (!ring_empty(&read))
        {
            int8 c = ring_pop(&read);
            release_lock(&uart_lock);
            // myprintf("\n debug: %c\n", c);
            return c;
        }
        release_lock(&uart_lock);
        yield();
    }
}

int uart_gets_blocking(int8 *s)
{
    int i = 0;
    while (1)
    {
        int8 c = uart_getc_blocking();
        if (c == '\r' || c == '\n')
        {
            uart_putc('\n'); // 回显换行
            break;
        }
        // 处理退格
        if (c == 8 || c == 127)
        {
            if (i > 0)
            {
                i--;
                // 回显
                uart_putc(8);
                uart_putc(' ');
                uart_putc(8);
            }
            continue;
        }
        s[i++] = c;
        uart_putc(c);
        // 回显输入字符
    }
    s[i] = '\0';
    return i;
}

void uart_intr(void)
{
    acquire_lock(&uart_lock);
    while (uart_read_reg(LSR) & LSR_RX_READY)
    {
        int8 c = uart_read_reg(RHR);
        if (!ring_full(&read))
        {
            ring_push(&read, c);
        }
    }
    uart_write_start();
    release_lock(&uart_lock);
}
// 无锁版本，panic用
void sys_uart_putc(int8 c)
{
    while ((uart_read_reg(LSR) & LSR_TX_IDLE) == 0)
    {
    }
    uart_write_reg(THR, c);
}
void sys_uart_puts(int8 *s)
{
    while (*s)
    {
        sys_uart_putc(*s++);
    }
}