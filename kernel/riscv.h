#ifndef RISCV_H
#define RISCV_H

// timer地址
#define CLINT 0x2000000L
#define CLINT_MTIMECMP(hartid) (CLINT + 0x4000 + 8 * (hartid))
#define CLINT_MTIME (CLINT + 0xBFF8) // cycles since boot.

#define PGSIZE 4096 // page的大小
#define PGSHIFT 12  // page的偏移位
#define PDSIZE 512  // page directory的大小

#define PGROUNDUP(sz) (((sz) + PGSIZE - 1) & ~(PGSIZE - 1)) // 按PGSIZE向下取整
#define PGROUNDDOWN(a) ((a) & ~(PGSIZE - 1))                // 按PGSIZE向下取整

#define MAXVA (1L << (9 + 9 + 9 + 12 - 1))

#define KERNBASE 0x80000000L
#define PHYSTOP (KERNBASE + 128 * 1024 * 1024)

#define TRAMPOLINE (MAXVA - PGSIZE)

// 进程物理地址，间隔一个PGSIZE应对内存泄漏
#define KSTACK(p) (TRAMPOLINE - ((p) + 1) * 2 * PGSIZE - PGSIZE)

#define TRAPFRAME (TRAMPOLINE - PGSIZE)

#define BUFFER (TRAMPOLINE - 2 * PGSIZE)

#define NPROC 64

#define PTE_V (1L << 0) // Valid，有效页表项
#define PTE_R (1L << 1) // Read，可读
#define PTE_W (1L << 2) // Write，可写
#define PTE_X (1L << 3) // Execute，可执行
#define PTE_U (1L << 4) // User，用户态可访问
#define PTE_G (1L << 5) // Global，全局页，不随 ASID 变化失效
#define PTE_A (1L << 6) // Accessed，被访问过
#define PTE_D (1L << 7) // Dirty，被写过（脏页）

#define PA2PTE(pa) ((((uint64)pa) >> 12) << 10)                     // PA转PTE
#define PTE2PA(pte) (((pte) >> 10) << 12)                           // PTE转PA
#define PTE_FLAGS(pte) ((pte) & 0x3FF)                              // 获取pte的标志位
#define PXMASK 0x1FF                                                // PTE索引掩码
#define PXSHIFT(level) (PGSHIFT + (9 * (level)))                    // PTE需要左移的位数
#define PX(level, va) ((((uint64)(va)) >> PXSHIFT(level)) & PXMASK) // 虚拟地址该层的索引

#define PATTERN 0

#define SATP_SV39 (8L << 60)
#define MAKE_SATP(pagetable) (SATP_SV39 | (((uint64)pagetable) >> 12))

#include "types.h"

static inline uint64
r_mhartid()
{
  uint64 x;
  asm volatile("csrr %0, mhartid" : "=r"(x));
  return x;
}

#define SIP_SSIP (1L << 1)
// Machine Status Register, mstatus

#define MSTATUS_MPP_MASK (3L << 11) // previous mode.
#define MSTATUS_MPP_M (3L << 11)
#define MSTATUS_MPP_S (1L << 11)
#define MSTATUS_MPP_U (0L << 11)
#define MSTATUS_MIE (1L << 3) // machine-mode interrupt enable.

// 读状态寄存器
static inline uint64 r_mstatus()
{
  uint64 x;
  asm volatile("csrr %0, mstatus" : "=r"(x));
  return x;
}
// 写状态寄存器
static inline void w_mstatus(uint64 x)
{
  asm volatile("csrw mstatus, %0" : : "r"(x));
}

// 写mret吓一跳PC 寄存器
static inline void w_mepc(uint64 x)
{
  asm volatile("csrw mepc, %0" : : "r"(x));
}

// Supervisor Status Register, sstatus

#define SSTATUS_SPP (1L << 8)  // Previous mode, 1=Supervisor, 0=User
#define SSTATUS_SPIE (1L << 5) // Supervisor Previous Interrupt Enable
#define SSTATUS_UPIE (1L << 4) // User Previous Interrupt Enable
#define SSTATUS_SIE (1L << 1)  // Supervisor Interrupt Enable
#define SSTATUS_UIE (1L << 0)  // User Interrupt Enable

static inline uint64
r_sstatus()
{
  uint64 x;
  asm volatile("csrr %0, sstatus" : "=r"(x));
  return x;
}

static inline void
w_sstatus(uint64 x)
{
  asm volatile("csrw sstatus, %0" : : "r"(x));
}

// Supervisor Interrupt Pending
static inline uint64
r_sip()
{
  uint64 x;
  asm volatile("csrr %0, sip" : "=r"(x));
  return x;
}

static inline void
w_sip(uint64 x)
{
  asm volatile("csrw sip, %0" : : "r"(x));
}

// Supervisor Interrupt Enable
#define SIE_SEIE (1L << 9) // external
#define SIE_STIE (1L << 5) // timer
#define SIE_SSIE (1L << 1) // software
static inline uint64
r_sie()
{
  uint64 x;
  asm volatile("csrr %0, sie" : "=r"(x));
  return x;
}

static inline void
w_sie(uint64 x)
{
  asm volatile("csrw sie, %0" : : "r"(x));
}

// Machine-mode Interrupt Enable
#define MIE_MEIE (1L << 11) // external
#define MIE_MTIE (1L << 7)  // timer
#define MIE_MSIE (1L << 3)  // software
static inline uint64
r_mie()
{
  uint64 x;
  asm volatile("csrr %0, mie" : "=r"(x));
  return x;
}

// 开启时钟中断计时器
static inline void w_mie(uint64 x)
{
  asm volatile("csrw mie, %0" : : "r"(x));
}

// 写 异常处理后返回的地址 寄存器
static inline void
w_sepc(uint64 x)
{
  asm volatile("csrw sepc, %0" : : "r"(x));
}
// 读 产生中断指令的PC 寄存器
static inline uint64
r_sepc()
{
  uint64 x;
  asm volatile("csrr %0, sepc" : "=r"(x));
  return x;
}

// Machine Exception Delegation
static inline uint64
r_medeleg()
{
  uint64 x;
  asm volatile("csrr %0, medeleg" : "=r"(x));
  return x;
}

static inline void
w_medeleg(uint64 x)
{
  asm volatile("csrw medeleg, %0" : : "r"(x));
}

// Machine Interrupt Delegation
static inline uint64
r_mideleg()
{
  uint64 x;
  asm volatile("csrr %0, mideleg" : "=r"(x));
  return x;
}

static inline void
w_mideleg(uint64 x)
{
  asm volatile("csrw mideleg, %0" : : "r"(x));
}

// S模式写中断向量寄存器
static inline void w_stvec(uint64 x)
{
  asm volatile("csrw stvec, %0" : : "r"(x));
}
// S模式读中断向量寄存器
static inline uint64 r_stvec()
{
  uint64 x;
  asm volatile("csrr %0, stvec" : "=r"(x));
  return x;
}

// M模式写中断向量寄存器
static inline void w_mtvec(uint64 x)
{
  asm volatile("csrw mtvec, %0" : : "r"(x));
}

static inline void
w_pmpcfg0(uint64 x)
{
  asm volatile("csrw pmpcfg0, %0" : : "r"(x));
}

static inline void
w_pmpaddr0(uint64 x)
{
  asm volatile("csrw pmpaddr0, %0" : : "r"(x));
}

// use riscv's sv39 page table scheme.
#define SATP_SV39 (8L << 60)

#define MAKE_SATP(pagetable) (SATP_SV39 | (((uint64)pagetable) >> 12))

// 设置页表起始地址
static inline void w_satp(uint64 x)
{
  asm volatile("csrw satp, %0" : : "r"(x));
}

// 读取页表
static inline uint64 r_satp()
{
  uint64 x;
  asm volatile("csrr %0, satp" : "=r"(x));
  return x;
}

// Supervisor Scratch register, for early trap handler in trampoline.S.
static inline void
w_sscratch(uint64 x)
{
  asm volatile("csrw sscratch, %0" : : "r"(x));
}

static inline void
w_mscratch(uint64 x)
{
  asm volatile("csrw mscratch, %0" : : "r"(x));
}

// 读取中断scause 寄存器
static inline uint64 r_scause()
{
  uint64 x;
  asm volatile("csrr %0, scause" : "=r"(x));
  return x;
}

// 读取访存错误的地址 寄存器
static inline uint64
r_stval()
{
  uint64 x;
  asm volatile("csrr %0, stval" : "=r"(x));
  return x;
}

// Machine-mode Counter-Enable
static inline void
w_mcounteren(uint64 x)
{
  asm volatile("csrw mcounteren, %0" : : "r"(x));
}

static inline uint64
r_mcounteren()
{
  uint64 x;
  asm volatile("csrr %0, mcounteren" : "=r"(x));
  return x;
}

static inline uint64 r_time()
{
  uint64 x;
  asm volatile("csrr %0, time" : "=r"(x));
  return x;
}

// 开中断
static inline void intr_on()
{
  w_sstatus(r_sstatus() | SSTATUS_SIE);
}

// 关中断
static inline void intr_off()
{
  w_sstatus(r_sstatus() & ~SSTATUS_SIE);
}

// 设备是否处于中断状态
static inline int intr_get()
{
  uint64 x = r_sstatus();
  return (x & SSTATUS_SIE) != 0;
}
// 读sp寄存器
static inline uint64 r_sp()
{
  uint64 x;
  asm volatile("mv %0, sp" : "=r"(x));
  return x;
}

// 读取tp寄存器，保存hartid
static inline uint64 r_tp()
{
  uint64 x;
  asm volatile("mv %0, tp" : "=r"(x));
  return x;
}
// 写tp寄存器
static inline void w_tp(uint64 x)
{
  asm volatile("mv tp, %0" : : "r"(x));
}
// 读ra寄存器
static inline uint64 r_ra()
{
  uint64 x;
  asm volatile("mv %0, ra" : "=r"(x));
  return x;
}

// 刷新页表
static inline void sfence_vma()
{
  // 这里是直接清空，后续会优化
  asm volatile("sfence.vma zero, zero");
}

typedef uint64 pte_t;
typedef uint64 *pagetable_t; // 512 PTEs

#endif