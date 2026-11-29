#ifndef EXE_H
#define EXE_H

#include "types.h"
#include "myprintf.h"
#include "string.h"
#include "riscv.h"
#include "spinlock.h"

#include "elf.h"
#include "flash.h"
#include "uservmem.h"

#define INIT_PG 2

int exec(char *name, char **argv);
#endif