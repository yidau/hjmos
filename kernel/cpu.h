#ifndef MYCPU_H
#define MYCPU_H

#include "context.h"

struct cpu
{
    struct proc *proc;      // 存储当前cpu正在运行proc，可空
    struct context context; // 执行swtch()后跳转的上下文
    int int_ena;
    int int_dep;
    uint64 ticks;
};

struct cpu *mycpu(void);

extern struct cpu cpus[NCPU];

void push_off(void);
void pop_off(void);
void swtch(struct context *, struct context *);
#endif