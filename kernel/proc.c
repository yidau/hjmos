#include "proc.h"
#include "file.h"

extern char trampoline[]; // trampoline.S
extern void forkret(void);
struct proc *iproc;
int nextpid = 1;
struct proc procs[NPROC];
spinlock_t pid_lock;
spinlock_t wait_lock;
struct proc *myproc(void)
{
    struct cpu *cpu = mycpu();
    return cpu->proc;
}

// 初始化进程的pid锁，为kstack分配空间并建立映射
void init_proc(void)
{
    for (int i = 0; i < NPROC; i++)
    {
        uint64 pa = (uint64)kmem_alloc();
        if (pa == 0)
            panic("kmem_alloc");
        uint64 va = KSTACK(i);
        procs[i].kstack = va;
        init_range_pte(kl_pgtbl, va, pa, PGSIZE, PTE_W | PTE_R);
    }
    init_lock(&pid_lock);
    init_lock(&wait_lock);
    for (int i = 0; i < NPROC; i++)
    {
        init_lock(&procs[i].lock);
    }
}

// 申请并映射进程页表，失败返回0
pagetable_t proc_pagetable(struct proc *proc)
{
    pagetable_t user_pgtbl;
    user_pgtbl = (pagetable_t)kmem_alloc();
    if (user_pgtbl == 0)
        return 0;
    proc->buffer = (int8 *)kmem_alloc();
    if (proc->buffer == 0)
        return 0;
    if (init_range_pte(user_pgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_R | PTE_X) < 0)
    {

        free_pgtbl_pte(user_pgtbl);
        return 0;
    }
    if (init_range_pte(user_pgtbl, BUFFER, (uint64)proc->buffer, PGSIZE, PTE_R | PTE_W | PTE_U) < 0)
    {
        unmap_leaf_pte(user_pgtbl);
        free_pgtbl_pte(user_pgtbl);
        return 0;
    }
    if (init_range_pte(user_pgtbl, TRAPFRAME, (uint64)proc->trapframe, PGSIZE, PTE_R | PTE_W) < 0)
    {
        // xxxxxxx
        unmap_leaf_pte(user_pgtbl);
        free_pgtbl_pte(user_pgtbl);
        return 0;
    }
    return user_pgtbl;
}
// 初始化state pid trapframe user_pgtbl context
struct proc *proc_alloc(void)
{
    for (int i = 0; i < NPROC; i++)
    {
        acquire_lock(&procs[i].lock);
        if (procs[i].state == UNUSED)
        {
            procs[i].state = USED;
            acquire_lock(&pid_lock);
            procs[i].pid = nextpid;
            nextpid++;
            release_lock(&pid_lock);
            procs[i].trapframe = (struct trapframe *)kmem_alloc();
            procs[i].user_pgtbl = proc_pagetable(&procs[i]);
            memset(&procs[i].context, 0, sizeof(struct context));
            memset(procs[i].ofile, 0, sizeof(procs[i].ofile));
            procs[i].context.ra = (uint64)forkret; // 的第一次切到这个进程时调用forkret
            procs[i].context.sp = procs[i].kstack + PGSIZE;
            return &procs[i];
        }
        else
            release_lock(&procs[i].lock);
    }
    return 0;
}
uint8 initcode[] = {
    0x17, 0x05, 0x00, 0x00,
    0x13, 0x05, 0x45, 0x02,
    0x97, 0x05, 0x00, 0x00,
    0x93, 0x85, 0x35, 0x02,
    0x93, 0x08, 0x10, 0x00,
    0x73, 0x00, 0x00, 0x00,
    0x93, 0x08, 0x20, 0x00,
    0x73, 0x00, 0x00, 0x00,
    0xef, 0xf0, 0x9f, 0xff,
    0x6d, 0x61, 0x69, 0x6e,
    0x00, 0x00,
    0x00,
    0x24, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00};
// 初始化第一个进程（之后其他进程挂载到子进程）
extern void test();
extern char ETEXT[];
void init_userproc(void)
{
    struct proc *p = proc_alloc();
    uvminit(p->user_pgtbl, (uint8 *)initcode, sizeof(initcode));
    iproc = p;
    p->sz = PGSIZE;
    p->state = RUNNABLE;
    p->trapframe->epc = 0;
    p->trapframe->sp = PGSIZE; // 一页的栈空间
    release_lock(&p->lock);
}

// fork返回，第一个进程的入口也是这个
void forkret(void)
{
    // myprintf("forkret");
    release_lock(&myproc()->lock);
    // 第一个进程首次运行时，在此完成文件系统初始化
    // （需要进程上下文，因为 bread 需要 sleep）
    static int fs_inited = 0;
    if (!fs_inited)
    {
        fs_init_late();
        fs_inited = 1;
    }
    usertrapret();
}
