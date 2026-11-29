#include "cpu.h"

struct cpu cpus[NCPU];

struct cpu *mycpu(void)
{
    return &cpus[r_tp()];
}

void push_off(void)
{
    int intr = intr_get();
    intr_off();
    if (mycpu()->int_dep == 0)
        mycpu()->int_ena = intr;
    mycpu()->int_dep++;
}

void pop_off(void)
{
    mycpu()->int_dep--;
    if (mycpu()->int_dep == 0 && mycpu()->int_ena)
        intr_on();
}