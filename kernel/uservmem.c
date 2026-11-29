
#include "uservmem.h"
void uvminit(pagetable_t pagetable, uint8 *src, uint32 sz)
{
    if (sz > PGSIZE)
        panic("uvminit: large src");
    void *mem = kmem_alloc();
    memset(mem, 0, PGSIZE);
    init_pte(pagetable, 0, (uint64)mem, PTE_W | PTE_R | PTE_X | PTE_U);
    memmove(mem, src, sz);
}
// 缩小用户虚拟内存从 oldsz 到 newsz，释放多余的物理页
uint64 uvmdealloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz)
{
    if (newsz >= oldsz)
        return oldsz;
    uint64 newbound = PGROUNDUP(newsz);
    if (newbound < PGROUNDUP(oldsz))
    {
        for (uint64 va = newbound; va < PGROUNDUP(oldsz); va += PGSIZE)
        {
            pte_t *pte = find_pte(pagetable, va);
            if (pte && (*pte & PTE_V))
            {
                uint64 pa = PTE2PA(*pte);
                kmem_free(pa);
                *pte = 0;
            }
        }
    }
    return newsz;
}

// 释放用户页表
void free_user_pagetable(pagetable_t pagetable)
{
    pte_t *pte;
    // 清除 TRAMPOLINE 映射
    pte = find_pte(pagetable, TRAMPOLINE);
    if (pte && (*pte & PTE_V))
        *pte = 0;
    // 清除 TRAPFRAME 映射
    pte = find_pte(pagetable, TRAPFRAME);
    if (pte && (*pte & PTE_V))
        *pte = 0;
    // 清除 BUFFER 映射
    pte = find_pte(pagetable, BUFFER);
    if (pte && (*pte & PTE_V))
        *pte = 0;
    free_pgtbl_pte(pagetable);
}

// 扩展用户虚拟内存从 oldsz 到 newsz，为新页面分配物理内存并建立映射
uint64 uvmalloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz, int perm)
{
    if (newsz < oldsz)
        return oldsz;
    for (uint64 va = PGROUNDUP(oldsz); va < newsz; va += PGSIZE)
    {
        char *mem = (char *)kmem_alloc();
        if (mem == 0)
            return 0;
        memset(mem, 0, PGSIZE);
        if (init_pte(pagetable, va, (uint64)mem, perm | PTE_R | PTE_U) < 0)
        {
            kmem_free((uint64)mem);
            return 0;
        }
    }
    return newsz;
}
int uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
    for (uint64 va = 0; va < sz; va += PGSIZE)
    {
        pte_t *pte_p = find_pte(old, va);
        uint64 pa = PTE2PA(*pte_p);
        uint64 flags = PTE_FLAGS(*pte_p);
        char *mem = (char *)kmem_alloc();
        if (mem == 0)
            return 0;
        memmove(mem, (char *)pa, PGSIZE);
        if (init_pte(new, va, (uint64)mem, flags) < 0)
        {
            kmem_free((uint64)mem);
            return 0;
        }
    }
    return 1;
}
// 清除虚拟地址 va 所在页面的 PTE_U 位（用于创建保护用户程序）
void uvmclear(pagetable_t pagetable, uint64 va)
{
    pte_t *pte_p;
    pte_p = find_pte(pagetable, va);
    if (pte_p == 0)
        panic("uvmclear");
    *pte_p &= ~PTE_U;
}
