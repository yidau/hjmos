/*
用于汇编入口和内核逻辑之间的过渡层
后续添加：关中断，设置trap向量，初始化页表
*/
#include "riscv.h"
#include "timer.h"
extern void main(void);

void start(void)
{
    w_satp(0);
    // 下一次mret时跳入S模式，并进入main函数
    uint64 mstatus = r_mstatus();
    mstatus &= ~((uint64)3 << 11);
    mstatus |= (uint64)1 << 11;
    w_mstatus(mstatus);
    w_mepc((uint64)main);

    // 将中断和异常委托给S模式
    w_medeleg(0xffff);
    w_mideleg(0xffff);
    w_sie(r_sie() | SIE_SEIE | SIE_STIE | SIE_SSIE);

    // 允许S模式访问 整个内存
    w_pmpaddr0(0x3fffffffffffffull);
    w_pmpcfg0(0xf);

    // 进入S模式无法调用r_mhartid,将hart_id存入tp寄存器
    w_tp(r_mhartid());

    init_timer();

    asm volatile("mret");
    while (1)
    {
    }
}