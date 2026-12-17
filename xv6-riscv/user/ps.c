
#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "user/user.h"

// Convert process state number into readable text.
char *
getstate(int state)
{
    switch (state) {
    case 1:
        return "USED";
    case 2:
        return "SLEEPING";
    case 3:
        return "RUNNABLE";
    case 4:
        return "RUNNING";
    case 5:
        return "ZOMBIE";
    default:
        return "UNKNOWN";
    }
}

int
main(void)
{
    int i;
    int result;
    struct procinfo info;

    printf("PID\tPPID\tSTATE\t\tNAME\n");
    printf("------------------------------------------\n");

    for (i = 0; i < NPROC; i++) {
        result = getprocinfo(i, &info);

        if (result == 1) {
            printf("%d\t%d\t%s\t%s\n",
                   info.pid,
                   info.ppid,
                   getstate(info.state),
                   info.name);
        }
    }

    exit(0);
}

