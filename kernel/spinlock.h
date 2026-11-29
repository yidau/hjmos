#ifndef SPIN_H
#define SPIN_H

#include "types.h"
#include "riscv.h"
#include "cpu.h"

typedef struct
{
    volatile uint32 locked;
} spinlock_t;

void init_lock(spinlock_t *lk);
void acquire_lock(spinlock_t *lk);
void release_lock(spinlock_t *lk);

#endif