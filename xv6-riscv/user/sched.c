#include "kernel/types.h"
#include "kernel/procinfo.h"
#include "user/user.h"

static char *
policyname(int policy)
{
  if (policy == SCHED_BASELINE)
    return "BASELINE";

  if (policy == SCHED_PRIORITY)
    return "PRIORITY";

  return "UNKNOWN";
}

int
main(int argc, char *argv[])
{
  struct schedstats stats;

  if (argc > 2) {
    printf("Usage: sched [0|1]\n");
    exit(1);
  }

  if (argc == 2) {
    int policy;

    if (strcmp(argv[1], "0") == 0)
      policy = SCHED_BASELINE;
    else if (strcmp(argv[1], "1") == 0)
      policy = SCHED_PRIORITY;
    else {
      printf("Invalid policy. Use 0 (baseline) or 1 (priority).\n");
      exit(1);
    }

    if (setschedpolicy(policy) < 0) {
      printf("Could not change scheduler policy.\n");
      exit(1);
    }

    printf("Scheduler policy changed to %s.\n", policyname(policy));
  }

  if (getschedstats(&stats) < 0) {
    printf("Could not retrieve scheduler statistics.\n");
    exit(1);
  }

  printf("\nSMARTOS SCHEDULER MONITOR\n");
  printf("------------------------\n");
  printf("Active policy:       %s (%d)\n",
         policyname(stats.policy), stats.policy);
  printf("Dispatches:          %lu\n", stats.dispatches);
  printf("Context switches:    %lu\n", stats.context_switches);
  printf("Timer ticks:         %lu\n", stats.timer_ticks);
  printf("Completed processes: %lu\n", stats.completed_processes);
  printf("Total waiting ticks: %lu\n", stats.total_wait_ticks);
  printf("Total turnaround:    %lu\n", stats.total_turnaround_ticks);

  if (stats.completed_processes > 0) {
    printf("Average waiting:     %lu ticks\n",
           stats.total_wait_ticks / stats.completed_processes);
    printf("Average turnaround:  %lu ticks\n",
           stats.total_turnaround_ticks / stats.completed_processes);
  }

  exit(0);
}
