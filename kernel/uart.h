#ifndef UART_H
#define UART_H

#include "types.h"
#include "spinlock.h"

#define UART0 0x10000000L // QEMU virt中负责字符串输出的uart基地址

#define UART_REG(reg) ((volatile int8 *)(UART0 + reg))

#define RHR 0 // 接收保持寄存器（读模式）
#define THR 0 // 发送保持寄存器（写模式）
#define DLL 0 // 波特率分频锁存器低字节（写模式）
#define IER 1 // 中断使能寄存器（写模式）
#define DLM 1 // 波特率分频锁存器高字节（写模式）
#define FCR 2 // FIFO 控制寄存器（写模式）
#define ISR 2 // 中断状态寄存器（读模式）
#define LCR 3 // 线路控制寄存器
#define MCR 4 // 调制解调器控制寄存器
#define LSR 5 // 线路状态寄存器
#define MSR 6 // 调制解调器状态寄存器
#define SPR 7 // 暂存寄存器（ScratchPad）

#define LSR_RX_READY (1 << 0)
#define LSR_TX_IDLE (1 << 5)

#define FCR_FIFO_ENABLE (1 << 0)
#define FCR_FIFO_CLEAR (3 << 1)

#define IER_RX_ENABLE (1 << 0)
#define IER_TX_ENABLE (1 << 1)

#define uart_read_reg(reg) (*(UART_REG(reg)))
#define uart_write_reg(reg, v) (*(UART_REG(reg)) = (v))

#define UART_BUF_SIZE 128 // uart缓冲区大小

void init_uart();

void sys_uart_putc(int8 c);  // 系统级uart输出字符
void sys_uart_puts(int8 *s); // 系统级uart输出字符串
void uart_putc(int8 c);
void uart_puts(int8 *s);
int8 uart_getc(void);
int8 uart_getc_blocking(void);
int uart_gets_blocking(int8 *s);
void uart_intr(void);
#endif