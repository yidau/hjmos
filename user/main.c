#include "userlib.h"
#include "userio.h"


int main()
{
    
    char *argv[8];
    int pid = fork();
    if (pid == 0)
    {
        argv[0] = "shell";
        argv[1] = 0;
        exec("shell", argv);
        exit();
    }
    while (1)
    {
        wait();
    }
}