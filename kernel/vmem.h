#ifndef VMEM_H
#define VMEM_H

#include "types.h"
#include "riscv.h"
#include "spinlock.h"
#include "myprintf.h"
#include "string.h"
#include "kmem.h"
#include "proc.h"
#include "plic.h"
#include "flash.h"

extern pagetable_t kl_pgtbl;

void init_vmem(void);
void turn_on_page(void);
int init_pte(pagetable_t pagetable, uint64 va, uint64 pa, int32 perm);
int init_range_pte(pagetable_t pagetable, uint64 va, uint64 pa, uint64 size, int perm);
void free_pgtbl_pte(pagetable_t pagetable);
pte_t *find_pte(pagetable_t pagetable, uint64 va);
uint64 walkaddr(pagetable_t pagetable, uint64 va);

int copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len);
int copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len);
int copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max);
int uvmcopy(pagetable_t old, pagetable_t new, uint64 sz);

#endif