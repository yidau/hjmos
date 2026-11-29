#include "syscall.h"

int fetchaddr(uint64 addr, uint64 *ip)
{
    struct proc *p = myproc();
    if (addr >= p->sz || addr + sizeof(uint64) > p->sz)
        return -1;
    if (copyin(p->user_pgtbl, (char *)ip, addr, sizeof(*ip)) != 0)
        return -1;
    return 0;
}
int fetchstr(uint64 addr, char *buf, int max)
{
    struct proc *p = myproc();
    int err = copyinstr(p->user_pgtbl, buf, addr, max);
    if (err < 0)
        return err;
    return strlen(buf);
}
static uint64
argraw(int n)
{
    struct proc *p = myproc();
    switch (n)
    {
    case 0:
        return p->trapframe->a0;
    case 1:
        return p->trapframe->a1;
    case 2:
        return p->trapframe->a2;
    case 3:
        return p->trapframe->a3;
    case 4:
        return p->trapframe->a4;
    case 5:
        return p->trapframe->a5;
    }
    panic("argraw");
    return -1;
}
int argint(int n, int *ip)
{
    *ip = argraw(n);
    return 0;
}
int argaddr(int n, uint64 *ip)
{
    *ip = argraw(n);
    return 0;
}
int argstr(int n, char *buf, int max)
{
    uint64 addr;
    if (argaddr(n, &addr) < 0)
        return -1;
    return fetchstr(addr, buf, max);
}

extern uint64 sys_exec(void);
extern uint64 sys_exit(void);
extern uint64 sys_fork(void);
extern uint64 sys_wait(void);
extern uint64 sys_uart(void);
extern uint64 sys_sleep(void);
extern uint64 sys_net(void);
extern uint64 sys_open(void);
extern uint64 sys_read(void);
extern uint64 sys_write(void);
extern uint64 sys_close(void);
extern uint64 sys_fstat(void);
extern uint64 sys_mkdir(void);
extern uint64 sys_unlink(void);
extern uint64 sys_chdir(void);
extern uint64 sys_dup(void);
extern uint64 sys_sbrk(void);
extern uint64 sys_debug(void);

static uint64 (*syscalls[])(void) = {
    [SYS_exec]  sys_exec,
    [SYS_exit]  sys_exit,
    [SYS_fork]  sys_fork,
    [SYS_wait]  sys_wait,
    [SYS_uart]  sys_uart,
    [SYS_sleep] sys_sleep,
    [SYS_net]   sys_net,
    [SYS_open]  sys_open,
    [SYS_read]  sys_read,
    [SYS_write] sys_write,
    [SYS_close] sys_close,
    [SYS_fstat] sys_fstat,
    [SYS_mkdir] sys_mkdir,
    [SYS_unlink] sys_unlink,
    [SYS_chdir] sys_chdir,
    [SYS_dup]   sys_dup,
    [SYS_sbrk]  sys_sbrk,

    [SYS_debug] sys_debug,
};

void syscall(void)
{
    struct proc *p = myproc();
    int num = p->trapframe->a7; // 调用值放a7
    if (num > 0 && num < sizeof(syscalls) / sizeof(syscalls[0]) && syscalls[num])
    {
        p->trapframe->a0 = syscalls[num](); // 返回值放到a0
    }
    else
    {
        myprintf("unknown syscall %d from pid %d\n", num, p->pid);
        p->trapframe->a0 = -1;
    }
}
