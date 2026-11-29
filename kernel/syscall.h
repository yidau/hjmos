#ifndef SYSCALL_H
#define SYSCALL_H

#include "types.h"
#include "proc.h"
#include "myprintf.h"
#include "syscall_num.h"

int fetchaddr(uint64, uint64 *);
int fetchstr(uint64, char *, int);
int argint(int, int *);
int argaddr(int, uint64 *);
int argstr(int, char *, int);
void syscall(void);

#endif