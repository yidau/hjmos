#include "timer.h"

extern void timervec();

uint64 timer_scratch[NCPU][5];

void init_timer(void)
{
    int id = r_mhartid();
    uint64 interval = 1000000;

    // 用 hart id 算出一个均匀分布的相位偏移
    uint64 phase = (uint64)id * interval / NCPU;
    uint64 now = *(uint64 *)CLINT_MTIME;

    // 对齐到下一个周期边界，再加上各自的相位
    uint64 base = (now / interval + 1) * interval;
    *(uint64 *)CLINT_MTIMECMP(id) = base + phase;
    // 这段内存在.bss中，内存虚拟化后是可读可写的
    uint64 *scratch = &timer_scratch[id][0];
    scratch[3] = CLINT_MTIMECMP(id);
    scratch[4] = interval;

    w_mscratch((uint64)scratch);
    w_mtvec((uint64)timervec);
    w_mstatus(r_mstatus() | MSTATUS_MIE);
    w_mie(r_mie() | MIE_MTIE);
}