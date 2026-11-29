#ifndef USERLIB_H
#define USERLIB_H

int exec(const char *path, char **argv);
void exit() __attribute__((noreturn));
int fork(void);
int wait(void);
int uart(int cmd, long arg);
void sleep(int);
int net(int cmd, long arg1, long arg2);

int debug(int cmd, long arg);

int open(const char *, int);
int read(int, void *, int);
int write(int, const void *, int);
int close(int);
int fstat(int, void *);
int mkdir(const char *);
int unlink(const char *);
int chdir(const char *);
int dup(int);
void *sbrk(int);

#endif