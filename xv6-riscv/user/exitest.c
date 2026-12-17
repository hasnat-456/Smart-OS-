#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "user/user.h"

int
main(void)
{
    int pid;
    int i;
    int result;
    struct procinfo pinfo;
    struct proceventinfo einfo;

    pid = fork();

    if (pid < 0) {
        printf("Fork failed\n");
        exit(1);
    }

    if (pid == 0) {
        // Child process exits immediately.
        exit(0);
    }

    // Parent waits briefly so the child becomes a zombie.
    for (i = 0; i < 10000000; i++) {
        // Delay only; do not call wait yet.
    }

    printf("Child PID: %d\n", pid);
    printf("Child lifecycle events:\n");

    for (i = 0; i < NPROC; i++) {
        result = getprocinfo(i, &pinfo);

        if (result == 1 && pinfo.pid == pid) {
            for (int j = 0; j < MAX_PROC_EVENTS; j++) {
                result = getprocevent(i, j, &einfo);

                if (result == 1) {
                    printf("Event: %d\n", einfo.event);
                } else {
                    break;
                }
            }
        }
    }

    wait(0);
    exit(0);
}
