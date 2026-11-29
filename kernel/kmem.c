#include "kmem.h"

// 在kernel.ld定义
// 这种写法的意思是告诉编译器有END这个位置，但不为END分配空间

extern char END[];

struct list
{
    struct list *next;
};
static struct list *kmem_head;

static spinlock_t list_lock;

// 初始化内存并分页，用链表管理内存页
void init_kmem(void)
{
    init_lock(&list_lock);
    acquire_lock(&list_lock);
    release_lock(&list_lock);
    uint64 pa = PGROUNDUP((uint64)END);
    uint64 end_pa = PGROUNDDOWN((uint64)PHYSTOP);
    for (; pa + PGSIZE <= end_pa; pa += PGSIZE)
    {
        kmem_free(pa);
    }
}
// 释放内存页，pa必须是内存页首位的物理地址，否则会panic。
// 内存页释放后会用PATTERN（0xCC）覆写
void kmem_free(uint64 pa)
{
    if ((pa % PGSIZE != 0) || (pa < (uint64)END) || (pa > PHYSTOP))
    {
        myprintf("\n%p\n", pa);
        panic("panic:kmem_free");
    }
    struct list *node = (struct list *)memset((void *)pa, PATTERN, PGSIZE);
    acquire_lock(&list_lock);
    node->next = kmem_head;
    kmem_head = node;
    release_lock(&list_lock);
}
// 申请内存页，申请成功则返回内存页的首地址，否则返回null
void *kmem_alloc(void)
{
    acquire_lock(&list_lock);
    struct list *node = kmem_head;
    if (node)
        kmem_head = kmem_head->next;
    release_lock(&list_lock);
    // 空闲内存首位存放了链表地址，需要清除
    if (node)
        memset((void *)node, PATTERN, sizeof(struct list));
    return (void *)node;
}