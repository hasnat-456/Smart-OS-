#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "user/user.h"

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

  printf("PID PPID PRIO STATE WAIT RUN TURN NAME\n");
  printf("---------------------------------------------------------------\n");

  for (i = 0; i < NPROC; i++) {
    result = getprocinfo(i, &info);

    if (result == 1) {
      printf("%d %d %d %s %lu %lu %lu %s\n",
             info.pid,
             info.ppid,
             info.priority,
             getstate(info.state),
             info.waiting_ticks,
             info.running_ticks,
             info.turnaround_ticks,
             info.name);
    }
  }

  exit(0);
}
