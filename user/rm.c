#include "userlib.h"
#include "userio.h"

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: rm <file>\n");
        exit();
    }
    if (unlink(argv[1]) < 0)
        printf("rm: cannot remove '%s'\n", argv[1]);
    exit();
}
