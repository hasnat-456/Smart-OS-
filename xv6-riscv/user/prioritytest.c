#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
    int pid = getpid();

    printf("Testing SmartOS setpriority system call\n");
    printf("Current process PID: %d\n", pid);

    // Test a valid priority.
    if (setpriority(pid, 8) == 0)
        printf("Priority 8: Accepted\n");
    else
        printf("Priority 8: Failed\n");

    // Test an invalid priority.
    if (setpriority(pid, 11) < 0)
        printf("Priority 11: Correctly rejected\n");
    else
        printf("Priority 11: Incorrectly accepted\n");

    // Test a negative priority.
    if (setpriority(pid, -1) < 0)
        printf("Priority -1: Correctly rejected\n");
    else
        printf("Priority -1: Incorrectly accepted\n");

    exit(0);
}
