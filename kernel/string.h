#ifndef STRING_H
#define STRING_H

#include "types.h"

void *memset(void *str, int c, uint32 n);
void *memmove(void *dst, const void *src, uint32 n);
int strlen(const char *s);
int strncmp(const char *p, const char *q, uint32 n);
char *strncpy(char *dst, const char *src, uint32 n);
#endif