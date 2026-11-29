#include "sleeplock.h"
#include "scheduler.h"

void init_sleeplock(struct sleeplock *lk)
{
    init_lock(&lk->spinlock);
    lk->locked = 0;
}
// 锁被占用就sleep，所没被占用就拿走
void acquire_sleeplock(struct sleeplock *lk)
{
    acquire_lock(&lk->spinlock);
    while (lk->locked)
        sleep(lk, &lk->spinlock);
    lk->locked = 1;
    release_lock(&lk->spinlock);
}
// 释放锁并唤醒
void release_sleeplock(struct sleeplock *lk)
{
    acquire_lock(&lk->spinlock);
    lk->locked = 0;
    wakeup(lk);
    release_lock(&lk->spinlock);
}

// 检查当前 CPU 是否持有该睡眠锁
int holding_sleeplock(struct sleeplock *lk)
{
    int r;
    acquire_lock(&lk->spinlock);
    r = lk->locked;
    release_lock(&lk->spinlock);
    return r;
}
