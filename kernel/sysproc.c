#include "types.h"
#include "spinlock.h"
#include "riscv.h"
#include <stdarg.h>
#include "uart.h"
#include "kmem.h"
#include "uservmem.h"
#include "myprintf.h"
#include "trap.h"
#include "proc.h"
#include "virtio.h"
#include "syscall.h"
#include "exe.h"
#include "file.h"

#define MAXPATH 128
#define MAXARG 32
#define NELEM(x) (sizeof(x) / sizeof((x)[0]))
extern struct proc procs[NPROC];
extern struct proc *iproc;
uint64 sys_exec(void)
{
    char path[MAXPATH], *argv[MAXARG];
    int i;
    uint64 uargv, uarg;

    argstr(0, path, MAXPATH);
    argaddr(1, &uargv);

    memset(argv, 0, sizeof(argv));
    for (i = 0;; i++)
    {
        if (i >= (int)NELEM(argv))
            goto bad;
        if (fetchaddr(uargv + sizeof(uint64) * i, (uint64 *)&uarg) < 0)
            goto bad;
        if (uarg == 0)
        {
            argv[i] = 0;
            break;
        }
        argv[i] = (char *)kmem_alloc();
        if (argv[i] == 0)
            goto bad;
        if (fetchstr(uarg, argv[i], PGSIZE) < 0)
            goto bad;
    }
    int ret = exec(path, argv);

    for (i = 0; i < (int)NELEM(argv) && argv[i] != 0; i++)
        kmem_free((uint64)argv[i]);

    return ret;
bad:
    for (i = 0; i < (int)NELEM(argv) && argv[i] != 0; i++)
        kmem_free((uint64)argv[i]);
    return -1;
}

uint64 sys_exit(void)
{
    struct proc *p = myproc();
    if (p == iproc)
    {
        panic("panic: iproc exit");
    }
    // 关闭所有打开的文件
    for (int fd = 0; fd < NOFILE; fd++)
    {
        if (p->ofile[fd])
        {
            file_close(p->ofile[fd]);
            p->ofile[fd] = 0;
        }
    }
    for (int i = 0; i < NPROC; i++)
    {
        if (procs[i].father == p)
        {
            acquire_lock(&procs[i].lock);
            procs[i].father = iproc;
            release_lock(&procs[i].lock);
        }
    }
    acquire_lock(&p->lock);
    p->killed = 1;
    p->state = ZOMBIE;
    release_lock(&p->lock);
    sched();
    return 0;
}

uint64 sys_fork(void)
{
    struct proc *p = myproc();
    struct proc *np = proc_alloc();
    if (np == 0)
        return -1;
    if (uvmcopy(p->user_pgtbl, np->user_pgtbl, p->sz) == 0)
    {
        free_user_pagetable(p->user_pgtbl);
        release_lock(&np->lock);
        return -1;
    }
    release_lock(&np->lock);
    *(np->trapframe) = *(p->trapframe);
    np->trapframe->a0 = 0;
    np->sz = p->sz;
    // 复制文件描述符表
    for (int fd = 0; fd < NOFILE; fd++)
    {
        if (p->ofile[fd])
            np->ofile[fd] = file_dup(p->ofile[fd]);
    }
    int pid;
    acquire_lock(&np->lock);
    np->state = RUNNABLE;
    np->father = p;
    pid = np->pid;
    release_lock(&np->lock);
    return pid;
}

extern spinlock_t wait_lock;
uint64 sys_wait(void)
{
    acquire_lock(&wait_lock);
    while (1)
    {
        int havechild = 0;
        for (int i = 0; i < NPROC; i++)
        {
            if (procs[i].father == myproc())
            {
                havechild = 1;
                acquire_lock(&procs[i].lock);
                if (procs[i].state == ZOMBIE)
                {
                    int pid = procs[i].pid;
                    procs[i].state = UNUSED;
                    procs[i].father = 0;
                    free_user_pagetable(procs[i].user_pgtbl);
                    release_lock(&procs[i].lock);
                    release_lock(&wait_lock);
                    return pid;
                }
                release_lock(&procs[i].lock);
            }
        }
        release_lock(&wait_lock);
        if (havechild == 0)
            return -1;
        yield();
        acquire_lock(&wait_lock);
    }
}

#define UART_PUTC 0
#define UART_PUTS 1
#define UART_GETC 2
#define UART_GETC_BLOCKING 3
#define UART_GETS_BLOCKING 4
uint64 sys_uart(void)
{
    int cmd;
    argint(0, &cmd);

    switch (cmd)
    {
    case UART_PUTC:
    {
        int c;
        argint(1, &c);
        uart_putc((int8)c);
        return 0;
    }
    case UART_PUTS:
    {
        char buf[512];
        argstr(1, buf, sizeof(buf));
        uart_puts(buf);
        return 0;
    }
    case UART_GETC:
    {
        return uart_getc(); // 无数据返回 -1
    }
    case UART_GETC_BLOCKING:
    {
        return uart_getc_blocking(); // 阻塞直到有数据
    }
    case UART_GETS_BLOCKING:
    {
        char buf[512];
        int sz;
        sz = uart_gets_blocking(buf);
        if (sz > PGSIZE)
            return -1;
        memmove(myproc()->buffer, buf, sz);
        return sz;
    }
    default:
        return -1;
    }
}

extern uint64 global_ticks;
extern spinlock_t tickslock;
uint64 sys_sleep(void)
{
    int n;
    argint(0, &n);

    acquire_lock(&tickslock);
    uint64 start = global_ticks;
    while (global_ticks - start < (uint64)n)
    {
        sleep((void *)&global_ticks, &tickslock);
    }

    release_lock(&tickslock);
    return 0;
}

uint64 sys_net(void)
{
    return 0;
}

// ========== debug 系统调用 ==========

uint64 sys_sbrk(void)
{
    int n;
    argint(0, &n);
    struct proc *p = myproc();
    uint64 oldsz = p->sz;
    if (n > 0)
    {
        if (uvmalloc(p->user_pgtbl, oldsz, oldsz + n, PTE_W) == 0)
            return -1;
        p->sz = oldsz + n;
    }
    else if (n < 0)
    {
        uint64 newsz = oldsz + n;
        if (newsz < 0)
            return -1;
        uvmdealloc(p->user_pgtbl, oldsz, newsz);
        p->sz = newsz;
    }
    return oldsz;
}

uint64 sys_debug(void)
{
    int cmd;
    argint(0, &cmd);

    if (cmd == 0)
    {
        char *states[] = {"UNUSED", "USED", "RUNNABLE", "RUNNING", "ZOMBIE"};
        myprintf("\nPID\tSTATE\t\tFATHER\n");
        for (int i = 0; i < NPROC; i++)
        {
            if (procs[i].state != UNUSED)
            {
                myprintf("%d\t%s\t\t%d\n",
                         procs[i].pid,
                         states[procs[i].state],
                         procs[i].father ? procs[i].father->pid : -1);
            }
        }
        return 0;
    }
    return -1;
}