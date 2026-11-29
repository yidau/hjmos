#include "scheduler.h"
extern struct proc procs[];
// 调度器
extern void test();
void scheduler(void)
{
    struct cpu *c = mycpu();
    c->proc = 0;
    c->int_ena = 0;
    c->int_dep = 0;
    while (1)
    {
        intr_on();
        for (int i = 0; i < NPROC; i++)
        {
            acquire_lock(&procs[i].lock);
            if (procs[i].state == RUNNABLE)
            {
                // myprintf("hart %d: 调度进程: %d\n", r_tp(), procs[i].pid);
                procs[i].state = RUNNING;
                c->proc = &procs[i];
                swtch(&c->context, &procs[i].context);
                c->proc = 0;
            }
            release_lock(&procs[i].lock);
        }
    }
}

// 进程轮换
void sched(void)
{
    int int_ena = mycpu()->int_ena;
    swtch(&myproc()->context, &mycpu()->context);
    mycpu()->int_ena = int_ena;
}

// 进程主动放弃
void yield(void)
{

    struct proc *p = myproc();
    acquire_lock(&p->lock);
    p->state = RUNNABLE;
    sched();
    release_lock(&p->lock);
}

void sleep(void *chan, spinlock_t *lk)
{
    if (myproc() == 0)
    {
        myprintf("%d\n", r_tp());
        panic("sleep proc=0");
    }
    acquire_lock(&myproc()->lock);
    release_lock(lk);
    myproc()->chan = chan;
    myproc()->state = SLEEPING;
    sched();
    myproc()->chan = 0;
    release_lock(&myproc()->lock);
    acquire_lock(lk);
}

void wakeup(void *chan)
{
    for (int i = 0; i < NPROC; i++)
    {
        if (&procs[i] == myproc())
            continue;
        acquire_lock(&procs[i].lock);
        if (procs[i].state == SLEEPING && procs[i].chan == chan)
            procs[i].state = RUNNABLE;
        release_lock(&procs[i].lock);
    }
}