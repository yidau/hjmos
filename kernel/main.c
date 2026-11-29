// 内核逻辑层入口，目前先测试打印能力
#include "types.h"
#include "spinlock.h"
#include "riscv.h"
#include <stdarg.h>
#include "uart.h"
#include "kmem.h"
#include "vmem.h"
#include "myprintf.h"
#include "trap.h"
#include "proc.h"
#include "virtio.h"
#include "flash.h"
#include "file.h"
extern void bcache_init();
extern void fs_init(int dev);

volatile int32 inited = 0;
volatile int32 started = 0;
spinlock_t inited_lock;
void main(void)
{
    if (r_tp() == 0)
    { // boot hart需要初始化的
        init_uart();
        init_printf();
        init_kmem();
        init_vmem();
        init_proc();
        turn_on_page();
        init_traphartid();
        plicinit();
        plicinithart();
        flashinit();
        virtio_disk_init();
        bcache_init();
        fs_init(1);    // 设置文件系统设备号（无磁盘 I/O）
        icache_init(); // 初始化 inode 缓存（仅初始化锁，无磁盘 I/O）
        file_init();   // 初始化文件表（仅初始化锁，无磁盘 I/O）
        init_userproc();
        __sync_synchronize();
        init_lock(&inited_lock);
        acquire_lock(&inited_lock);
        inited++;
        release_lock(&inited_lock);
        myprintf("hart:%d ready\n", r_tp());
    }
    else
    {
        while (inited == 0)
        {
        }
        turn_on_page();
        init_traphartid();
        plicinithart();
        __sync_synchronize();
        acquire_lock(&inited_lock);
        inited++;
        release_lock(&inited_lock);
        myprintf("hart:%d ready\n", r_tp());
    }

    while (inited < NCPU)
    {
    }
    scheduler();

    while (1)
    {
    }
}