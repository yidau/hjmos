

.section .text           
.global _entry       
_entry:
    csrr a0, mhartid
    la sp, stack0
    li t0, 4096
    addi a1, a0, 1
    mul t1, a1, t0
    add sp, sp, t1
    call start 
         
spin:    
    wfi               
    j spin

.section .bss           
.align 16               
stack0:
    .space 4096 * NCPU       
stack0_top: