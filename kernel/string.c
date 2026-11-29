#include "string.h"

// memset 会将str所在地址的内存，用n个(char)c填满
void *memset(void *str, int c, uint32 n)
{
  uint8 *p = (uint8 *)str;
  uint32 len = n;
  while (len && (((uint64)p) & 7ULL))
  {
    *p++ = (uint8)c;
    len--;
  }
  uint64 byte = (uint8)c;
  uint64 pattern = byte;
  pattern |= pattern << 8;
  pattern |= pattern << 16;
  pattern |= pattern << 32;
  uint64 *p64 = (uint64 *)p;
  while (len >= 8)
  {
    *p64++ = pattern;
    len -= 8;
  }
  p = (uint8 *)p64;
  while (len)
  {
    *p++ = (uint8)c;
    len--;
  }
  return str;
}

void *memmove(void *dst, const void *src, uint32 n)
{
  const char *s;
  char *d;

  if (n == 0)
    return dst;
  s = src;
  d = dst;
  if (s < d && s + n > d)
  {
    s += n;
    d += n;
    while (n-- > 0)
      *--d = *--s;
  }
  else
    while (n-- > 0)
      *d++ = *s++;

  return dst;
}
int strlen(const char *s)
{
  int n;

  for (n = 0; s[n]; n++)
    ;
  return n;
}
int strncmp(const char *p, const char *q, uint32 n)
{
  while (n > 0 && *p && *p == *q)
    n--, p++, q++;
  if (n == 0)
    return 0;
  return (uint8)*p - (uint8)*q;
}

char *strncpy(char *dst, const char *src, uint32 n)
{
  char *os = dst;
  while (n-- > 0 && (*dst++ = *src++) != 0)
    ;
  while (n-- > 0)
    *dst++ = 0;
  return os;
}