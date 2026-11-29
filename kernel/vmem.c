#include "vmem.h"

extern char ETEXT[];
extern char trampoline[];
pagetable_t kl_pgtbl;

// 初始化虚拟地址配置
void init_vmem(void)
{
    kl_pgtbl = (pagetable_t)kmem_alloc();
    if (kl_pgtbl == 0)
    {
        panic("alloc kernel page failed\n");
    }
    init_range_pte(kl_pgtbl, UART0, UART0, PGSIZE, PTE_W | PTE_R);
    init_range_pte(kl_pgtbl, PLIC, PLIC, 0x400000, PTE_R | PTE_W);
    init_range_pte(kl_pgtbl, FLASH_BASE, FLASH_BASE, FLASH_SIZE, PTE_R);
    init_range_pte(kl_pgtbl, VIRTIO0, VIRTIO0, PGSIZE, PTE_R | PTE_W);
    init_range_pte(kl_pgtbl, VIRTIO1, VIRTIO1, PGSIZE, PTE_R | PTE_W);
    init_range_pte(kl_pgtbl, KERNBASE, KERNBASE, (uint64)ETEXT - KERNBASE, PTE_X | PTE_R);
    init_range_pte(kl_pgtbl, (uint64)ETEXT, (uint64)ETEXT, PHYSTOP - (uint64)ETEXT, PTE_W | PTE_R);
    init_range_pte(kl_pgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_X | PTE_R);

    // 每个进程准备一个页表（加一个防止泄露的页）
}

// 初始化页表项，建立三层页表
int init_pte(pagetable_t pagetable, uint64 va, uint64 pa, int32 perm)
{
    for (int level = 2; level > 0; level--)
    {
        pte_t *pte_p = &pagetable[PX(level, va)]; // 虚拟地址的L(level)对应的页表项地址
        if (*pte_p & PTE_V)
        { // 直接进入下一层
            pagetable = (pagetable_t)PTE2PA(*pte_p);
        }
        else
        {
            pagetable = (pagetable_t)kmem_alloc();
            if (pagetable == 0) // 初始化下一层page dirctory
                return -1;
            memset(pagetable, 0, PGSIZE);
            *pte_p = PA2PTE(pagetable) | PTE_V;
        }
    }
    pagetable[PX(0, va)] = PA2PTE(pa) | PTE_V | perm;
    return 0;
}

// 初始化范围虚拟地址的页表项
int init_range_pte(pagetable_t pagetable, uint64 va, uint64 pa, uint64 size, int perm)
{
    uint64 start_va = PGROUNDDOWN(va);
    uint64 end_va = PGROUNDDOWN(va + size - 1);
    while (1)
    {
        if (init_pte(pagetable, start_va, pa, perm) == -1)
            return -1;
        if (start_va == end_va) // 这样的写法防止start_va越界
            return 0;
        start_va += PGSIZE;
        pa += PGSIZE;
    }
}

// 释放整张页表
void free_pgtbl_pte(pagetable_t pagetable)
{
    for (int i = 0; i < PDSIZE; i++)
    {
        pte_t *pte_p = &pagetable[i];
        if (!(*pte_p & PTE_V))
            continue;
        if ((*pte_p & (PTE_R | PTE_W | PTE_X)) == 0)
            free_pgtbl_pte((pagetable_t)PTE2PA(*pte_p));
        else
            kmem_free((uint64)PTE2PA(*pte_p));
    }
    kmem_free((uint64)pagetable);
}
// 只解除叶子节点pte的映射
void unmap_leaf_pte(pagetable_t pagetable)
{
    for (int i = 0; i < PDSIZE; i++)
    {
        pte_t *pte_p = &pagetable[i];
        if (!(*pte_p & PTE_V))
            continue;
        if ((*pte_p & (PTE_R | PTE_W | PTE_X)) == 0)
            unmap_leaf_pte((pagetable_t)PTE2PA(*pte_p));
        else
            *pte_p = 0;
    }
}

// 启用页表
void turn_on_page(void)
{
    w_satp(MAKE_SATP(kl_pgtbl));
    sfence_vma();
}

// 查询用户页表中 va 对应的物理地址，返回 0 表示未映射
uint64 walkaddr(pagetable_t pagetable, uint64 va)
{
    pte_t *pte;

    if (va >= MAXVA)
        return 0;

    pte = find_pte(pagetable, va);
    if (pte == 0)
        return 0;
    if ((*pte & PTE_V) == 0)
        return 0;
    if ((*pte & PTE_U) == 0)
        return 0;

    return PTE2PA(*pte);
}
// 打印虚拟地址对应的页表项
pte_t *find_pte(pagetable_t pagetable, uint64 va)
{
    for (int level = 2; level > 0; level--)
    {
        pte_t *pte_p = &pagetable[PX(level, va)];
        if (*pte_p & PTE_V)
        {
            pagetable = (pagetable_t)PTE2PA(*pte_p);
        }
        else
            return 0;
    }
    return &pagetable[PX(0, va)];
}

// 从内核空间向用户页表中的目标虚拟地址拷贝数据
int copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len)
{
    uint64 n, va0, pa0;

    while (len > 0)
    {
        va0 = PGROUNDDOWN(dstva);
        pa0 = walkaddr(pagetable, va0);
        if (pa0 == 0)
            return -1;
        n = PGSIZE - (dstva - va0);
        if (n > len)
            n = len;
        memmove((void *)(pa0 + (dstva - va0)), src, n);

        len -= n;
        src += n;
        dstva = va0 + PGSIZE;
    }
    return 0;
}

int copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
    uint64 n, va0, pa0;

    while (len > 0)
    {
        va0 = PGROUNDDOWN(srcva);
        pa0 = walkaddr(pagetable, va0);
        if (pa0 == 0)
            return -1;
        n = PGSIZE - (srcva - va0);
        if (n > len)
            n = len;
        memmove(dst, (void *)(pa0 + (srcva - va0)), n);

        len -= n;
        dst += n;
        srcva = va0 + PGSIZE;
    }
    return 0;
}
// 从用户页表中的 srcva 拷贝字符串到内核 dst，最多拷贝 max 字节（含 '\0'）
int copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max)
{
    uint64 n, va0, pa0;
    int got_null = 0;

    while (got_null == 0 && max > 0)
    {
        va0 = PGROUNDDOWN(srcva);
        pa0 = walkaddr(pagetable, va0);
        if (pa0 == 0)
            return -1;
        // 本页中从 srcva 开始还剩多少字节
        n = PGSIZE - (srcva - va0);
        if (n > max)
            n = max;
        char *p = (char *)(pa0 + (srcva - va0));
        while (n > 0)
        {
            *dst = *p;
            if (*p == '\0')
            {
                got_null = 1;
                break;
            }
            n--;
            max--;
            p++;
            dst++;
        }

        srcva = va0 + PGSIZE;
    }

    if (got_null)
        return 0;
    else
        return -1;
}
