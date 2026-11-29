#ifndef KMEM_H
#define KMEM_H

#include "riscv.h"
#include "types.h"
#include "spinlock.h"
#include "string.h"
#include "uart.h"
#include "myprintf.h"

void init_kmem(void);
void kmem_free(uint64 pa);
void *kmem_alloc(void);

#endif