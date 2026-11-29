#include "userlib.h"
#include "userio.h"
int main(int argc, char **argv)
{
    if (argc != 2)
    {
        printf("err: sleep usage false");
        exit();
    }

    sleep(atoi(argv[1]));
    exit();
}