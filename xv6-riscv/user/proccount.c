
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
    printf("Allocated process entries: %d\n", getprocesscount());

    exit(0);
}

