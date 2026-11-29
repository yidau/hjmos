#ifndef USERVMEM_H
#define USERVMEM_H

#include "vmem.h"

void free_user_pagetable(pagetable_t pagetable);
void unmap_leaf_pte(pagetable_t pagetable);
void uvminit(pagetable_t pagetable, uint8 *src, uint32 sz);
uint64 uvmalloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz, int perm);
uint64 uvmdealloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz);
void uvmclear(pagetable_t pagetable, uint64 va);

#endif