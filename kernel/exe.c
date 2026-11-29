// kernel/exe.c
#include "exe.h"

#define MAXARG 32

// ELF flags -> PTE 权限位
static int
flags2perm(int flags)
{
    int perm = 0;
    if (flags & 0x1) // PF_X
        perm |= PTE_X;
    if (flags & 0x2) // PF_W
        perm |= PTE_W;
    if (flags & 0x4) // PF_R
        perm |= PTE_R;
    return perm;
}

static int
flash_loadseg(pagetable_t pagetable, uint64 va, uint64 flash_addr, uint32 offset, uint32 sz)
{
    uint32 i, n;
    uint64 pa;

    for (i = 0; i < sz; i += PGSIZE)
    {
        pa = walkaddr(pagetable, va + i);
        if (pa == 0)
            panic("flash_loadseg: address not mapped");

        n = sz - i;
        if (n > PGSIZE)
            n = PGSIZE;

        memmove((void *)pa, (void *)(flash_addr + offset + i), n);
    }
    return 0;
}

int exec(char *name, char **argv)
{
    uint64 flash_addr;
    uint32 flash_size;
    int i, off;
    uint64 argc, sz = 0, sp, stackbase;
    uint64 ustack[MAXARG + 1];
    struct elfhdr elf;
    struct proghdr ph;
    pagetable_t pagetable = 0, oldpagetable;
    struct proc *p = myproc();

    if (flash_find(name, &flash_addr, &flash_size) < 0)
    {
        myprintf("exec: program '%s' not found in flash\n", name);
        return -1;
    }

    // 读取 ELF 头部
    memmove(&elf, (void *)flash_addr, sizeof(elf));

    if (elf.magic != ELF_MAGIC)
    {
        myprintf("exec: '%s' not a valid ELF\n", name);
        return -1;
    }
    if ((pagetable = proc_pagetable(p)) == 0)
        goto bad;
    for (i = 0, off = elf.phoff; i < elf.phnum; i++, off += sizeof(ph))
    {
        memmove(&ph, (void *)(flash_addr + off), sizeof(ph));
        if (ph.type != ELF_PROG_LOAD)
            continue;
        if (ph.memsz < ph.filesz)
            goto bad;
        if (ph.vaddr + ph.memsz < ph.vaddr)
            goto bad;
        if (ph.vaddr % PGSIZE != 0)
            goto bad;
        uint64 sz1;
        if ((sz1 = uvmalloc(pagetable, sz, ph.vaddr + ph.memsz, flags2perm(ph.flags))) == 0)
            goto bad;
        sz = sz1;
        if (flash_loadseg(pagetable, ph.vaddr, flash_addr, ph.off, ph.filesz) < 0)
            goto bad;
    }
    // 每个exec先分配2个页表
    sz = PGROUNDUP(sz);
    {
        uint64 sz1;
        if ((sz1 = uvmalloc(pagetable, sz, sz + INIT_PG * PGSIZE, PTE_W)) == 0)
            goto bad;
        sz = sz1;
    }
    uvmclear(pagetable, sz - INIT_PG * PGSIZE);

    sp = sz;
    stackbase = sp - PGSIZE;
    argc = 0;
    if (argv)
    {
        for (; argv[argc]; argc++)
        {
            if (argc >= MAXARG)
                goto bad;
            sp -= strlen(argv[argc]) + 1;
            sp -= sp % 16;
            if (sp < stackbase)
                goto bad;
            if (copyout(pagetable, sp, argv[argc], strlen(argv[argc]) + 1) < 0)
                goto bad;
            ustack[argc] = sp;
        }
    }

    ustack[argc] = 0;
    sp -= (argc + 1) * sizeof(uint64);
    sp -= sp % 16;
    if (sp < stackbase)
        goto bad;
    if (copyout(pagetable, sp, (char *)ustack, (argc + 1) * sizeof(uint64)) < 0)
        goto bad;

    // 覆盖旧的进程空间
    memset(p->trapframe, 0, sizeof(*p->trapframe));
    p->trapframe->a1 = sp;
    oldpagetable = p->user_pgtbl;
    p->user_pgtbl = pagetable;
    p->sz = sz;
    p->trapframe->epc = elf.entry;
    p->trapframe->sp = sp;
    free_user_pagetable(oldpagetable);
    return argc;
bad:
    if (pagetable)
        free_user_pagetable(pagetable);
    return -1;
}