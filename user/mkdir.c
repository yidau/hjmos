#include "userlib.h"
#include "userio.h"

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: mkdir DIRECTORY...\n");
        exit();
    }
    for (int i = 1; i < argc; i++)
    {
        if (mkdir(argv[i]) < 0)
            printf("mkdir: cannot create directory '%s'\n", argv[i]);
    }
    exit();
}
