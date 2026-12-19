
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
    int pid = getpid();

    printf("Priority Hold Test\n");
    printf("Process PID: %d\n", pid);

    if (setpriority(pid, 8) == 0) {
        printf("Priority successfully changed to 8\n");
    } else {
        printf("Priority change failed\n");
        exit(1);
    }

    // Keep this process alive while the child runs.
    int child = fork();

    if (child < 0) {
        printf("Fork failed\n");
        exit(1);
    }

    if (child == 0) {
        while (1) {
            // Keep the child running.
        }
    }

    wait(0);
    exit(0);
}

