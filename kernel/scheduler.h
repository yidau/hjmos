#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "proc.h"

void scheduler(void);
void sched(void);
void yield(void);
void sleep(void *chan, spinlock_t *lk);
void wakeup(void *chan);
#endif