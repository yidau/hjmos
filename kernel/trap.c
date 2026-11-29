#include "trap.h"

extern void kernelvec();

extern char trampoline[], uservec[], userret[];

volatile uint64 global_ticks = 0;
spinlock_t tickslock;

void init_traphartid(void)
{
    init_lock(&tickslock);
    w_stvec((uint64)kernelvec);
    w_sie(r_sie() | SIE_SSIE | SIE_SEIE);
}
// 返回1设备中断，0不是
int devintr(uint64 scause)
{
    if (scause == 0x8000000000000009L)
    {
        int irq = plic_claim();
        if (irq == VIRTIO0_IRQ)
        {
            virtio_disk_intr();
        }
        if (irq == VIRTIO1_IRQ)
        {
            // virtio_net_intr();
        }
        if (irq == UART0_IRQ)
            uart_intr();
        if (irq != 0)
            plic_complete(irq);
        if (irq != 0 && irq != UART0_IRQ && irq != VIRTIO0_IRQ && irq != VIRTIO1_IRQ)
            myprintf("devintr: unknown irq %d\n", irq);
        return 1;
    }
    return 0;
}

void kerneltrap()
{

    uint64 scause = r_scause();
    uint64 sepc = r_sepc();
    uint64 stval = r_stval();
    uint64 sstatus = r_sstatus();
    if (devintr(scause) == 1)
    {
    }
    else if (scause == 0x8000000000000001L)
    {
        // 清除 SSIP，否则会反复触发
        w_sip(r_sip() & ~SIP_SSIP);
        if (r_tp() == 0)
        {
            global_ticks++; // 只有 CPU 0 递增全局 ticks
            wakeup((void *)&global_ticks);
        }
        mycpu()->ticks++;
        if (myproc() != 0 && myproc()->state == RUNNING)
        {

            yield();
        }
    }
    else
    {
        myprintf("kerneltrap(): unexpected scause %p\n            sepc=%p stval=%p \n", scause, sepc, stval);
        while (1)
        {
        } // 停止，避免打印过多内容
    }
    w_sepc(sepc);
    w_sstatus(sstatus);
}
void usertrap(void)
{
    if (myproc() == 0)
        panic("usertrap");
    if ((r_sstatus() & SSTATUS_SPP) != 0)
        panic("usertrap: not from user mode");
    w_stvec((uint64)kernelvec);
    struct proc *p = myproc();
    p->trapframe->epc = r_sepc();
    if (r_scause() == 8)
    {
        p->trapframe->epc += 4; // ecall 指令长度为 4，返回时跳过它
        syscall();
    }
    else if (r_scause() == 0x8000000000000001L)
    {
        w_sip(r_sip() & ~2);
        if (myproc() != 0 && myproc()->state == RUNNING)
        {

            yield();
        }
    }
    else if (r_scause() == 0x8000000000000009L)
    {
        int irq = plic_claim();
        if (irq == VIRTIO0_IRQ)
        {
            virtio_disk_intr();
        }
        if (irq == VIRTIO1_IRQ)
        {
            // virtio_net_intr();
        }
        if (irq == UART0_IRQ)
        {
            uart_intr();
        }
        if (irq != 0)
            plic_complete(irq);
        if (irq != 0 && irq != UART0_IRQ && irq != VIRTIO0_IRQ && irq != VIRTIO1_IRQ)
            myprintf("usertrap: unknown irq %d\n", irq);
    }
    else
    {
        myprintf("usertrap(): unexpected scause %p pid=%d\n", r_scause(), p->pid);
        myprintf("            sepc=%p stval=%p\n", r_sepc(), r_stval());
        while (1)
        {
        } // 挂起以便观察
    }
    usertrapret();
}
void usertrapret(void)
{
    // while(1){}
    // myprintf("get in usertrapret");

    if (myproc() == 0)
        panic("usertrapret");
    intr_off();
    myproc()->trapframe->kernel_hartid = r_tp();
    myproc()->trapframe->kernel_satp = r_satp();
    myproc()->trapframe->kernel_sp = myproc()->kstack + PGSIZE;
    myproc()->trapframe->kernel_trap = (uint64)usertrap;

    w_stvec(TRAMPOLINE + (uservec - trampoline));

    unsigned long x = r_sstatus();
    x &= ~SSTATUS_SPP; // sret后去U态
    x |= SSTATUS_SPIE; // U态开启中断
    w_sstatus(x);
    w_sepc(myproc()->trapframe->epc);

    uint64 satp = MAKE_SATP(myproc()->user_pgtbl);   // myproc()->user_pgtbl作PPN位 ASID暂定为0 MODE位sv39
    uint64 fn = TRAMPOLINE + (userret - trampoline); // trampoline.S 中的userret()
    ((void (*)(uint64, uint64))fn)(TRAPFRAME, satp);
}
