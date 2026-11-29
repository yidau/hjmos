#ifndef PROC_H
#define PROC_H

#include "riscv.h"
#include "uservmem.h"
#include "myprintf.h"
#include "spinlock.h"
#include "kmem.h"
#include "trap.h"
#include "cpu.h"
#include "file.h"

//
struct trapframe
{
    uint64 kernel_satp;   // 进程的页表
    uint64 kernel_sp;     // 进程的栈顶
    uint64 kernel_trap;   // user下一次trap时处理函数地址
    uint64 epc;           // 保存user的$pc
    uint64 kernel_hartid; // hart的id
    uint64 ra;
    uint64 sp;
    uint64 gp;
    uint64 tp;
    uint64 t0;
    uint64 t1;
    uint64 t2;
    uint64 s0;
    uint64 s1;
    uint64 a0; // 112
    uint64 a1;
    uint64 a2;
    uint64 a3;
    uint64 a4;
    uint64 a5;
    uint64 a6;
    uint64 a7;
    uint64 s2;
    uint64 s3;
    uint64 s4;
    uint64 s5;
    uint64 s6;
    uint64 s7;
    uint64 s8;
    uint64 s9;
    uint64 s10;
    uint64 s11;
    uint64 t3;
    uint64 t4;
    uint64 t5;
    uint64 t6;
};

enum procstate
{
    UNUSED,
    USED,
    SLEEPING,
    RUNNABLE,
    RUNNING,
    ZOMBIE
};

struct proc
{
    spinlock_t lock;

    // 使用时必须持有lock
    enum procstate state; // proc状态
    int pid;              // proc ID
    void *chan;           // 唤醒通道
    int killed;           // 是否需要被回收
    int xstate;           // 退出返回值
    struct proc *father;  // 父亲进程

    // 不需要持有lock

    uint64 kstack;          // kstack虚拟地址 ，在内核态中使用的栈
    uint64 sz;              // 记录普通用户已经拥有的空间
    pagetable_t user_pgtbl; // 用户态中使用的页表
    int8 *buffer;
    struct file *ofile[NOFILE]; // 打开文件表
    struct trapframe *trapframe; // trapframe，供用户态trap时使用
    struct context context;      // 上下文
};

struct proc *myproc(void);
struct proc *proc_alloc(void);

void init_proc(void);
void init_userproc(void);
pagetable_t proc_pagetable(struct proc *proc);

#endif