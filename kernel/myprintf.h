#ifndef MYPRINTF_H
#define MYPRINTF_H

#include <stdarg.h>
#include "uart.h"
#include "types.h"

void init_printf(void);
int myprintf(const char *fmt, ...);
void panic(char *s);
void printlogo(void);
#endif