#include "spinlock.h"

// 初始化锁，记得加&
void init_lock(spinlock_t *lk)
{
    lk->locked = 0;
    __sync_synchronize();
}

// 获取锁，记得加&
void acquire_lock(spinlock_t *lk)
{
    push_off();
    while (__sync_lock_test_and_set(&lk->locked, 1) != 0)
    {
    }
    __sync_synchronize();
}

// 释放锁，记得加&
void release_lock(spinlock_t *lk)
{
    __sync_synchronize();
    __sync_lock_release(&lk->locked);
    pop_off();
}
