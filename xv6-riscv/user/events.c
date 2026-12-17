
#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "user/user.h"

// Convert event number into readable text.
char *
geteventname(int event)
{
    switch (event) {
    case EVENT_CREATED:
        return "CREATED";
    case EVENT_READY:
        return "READY";
    case EVENT_RUNNING:
        return "RUNNING";
    case EVENT_SLEEPING:
        return "SLEEPING";
    case EVENT_EXITED:
        return "EXITED";
    default:
        return "UNKNOWN";
    }
}

int
main(void)
{
    int i, j;
    int result;

    struct procinfo pinfo;
    struct proceventinfo einfo;

    printf("SMARTOS PROCESS LIFECYCLE EVENTS\n");
    printf("--------------------------------\n");

    // Check every process-table entry.
    for (i = 0; i < NPROC; i++) {

        result = getprocinfo(i, &pinfo);

        if (result == 1) {

            printf("\nPID: %d  Name: %s\n", pinfo.pid, pinfo.name);

            // Display the stored events for this process.
            for (j = 0; j < MAX_PROC_EVENTS; j++) {

                result = getprocevent(i, j, &einfo);

                if (result == 1) {
                    printf("  %s\n", geteventname(einfo.event));
                }
                else if (result == 0) {
                    break;
                }
                else {
                    printf("  Error retrieving event\n");
                    break;
                }
            }
        }
    }

    exit(0);
}
