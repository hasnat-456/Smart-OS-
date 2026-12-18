#include "kernel/types.h"
#include "kernel/procinfo.h"
#include "user/user.h"

#define WORKERS 3
#define WORK_ITERATIONS 3000000

static int priorities[WORKERS] = {2, 5, 8};

static char *
policyname(int policy)
{
  if (policy == SCHED_BASELINE)
    return "BASELINE";

  return "PRIORITY";
}

static void
worker(int priority)
{
  uint64 i;
  volatile uint64 total = 0;

  if (setpriority(getpid(), priority) < 0)
    exit(1);

  // Identical CPU-bound workload for every child.
  for (i = 0; i < WORK_ITERATIONS; i++)
    total += i % 97;

  if (total == 0)
    printf("Unexpected zero workload result.\n");

  exit(0);
}

static void
run_test(int policy)
{
  int i;
  int pid;
  int failed = 0;

  struct schedstats before;
  struct schedstats after;

  uint64 completed;
  uint64 wait_ticks;
  uint64 turnaround_ticks;

  printf("\nRunning %s scheduler workload...\n", policyname(policy));

  if (setschedpolicy(policy) < 0) {
    printf("Could not select scheduler policy.\n");
    return;
  }

  if (getschedstats(&before) < 0) {
    printf("Could not read initial statistics.\n");
    return;
  }

  for (i = 0; i < WORKERS; i++) {
    pid = fork();

    if (pid < 0) {
      printf("Fork failed.\n");
      failed = 1;
      break;
    }

    if (pid == 0)
      worker(priorities[i]);
  }

  // Reap every successfully created child.
  while (wait(0) >= 0)
    ;

  if (getschedstats(&after) < 0) {
    printf("Could not read final statistics.\n");
    return;
  }

  completed = after.completed_processes - before.completed_processes;
  wait_ticks = after.total_wait_ticks - before.total_wait_ticks;

  turnaround_ticks =
    after.total_turnaround_ticks - before.total_turnaround_ticks;

  printf("%s results:\n", policyname(policy));

  printf("  Dispatches:          %lu\n",
         after.dispatches - before.dispatches);

  printf("  Context switches:    %lu\n",
         after.context_switches - before.context_switches);

  printf("  Timer ticks:         %lu\n",
         after.timer_ticks - before.timer_ticks);

  printf("  Completed workers:   %lu\n", completed);
  printf("  Total waiting ticks: %lu\n", wait_ticks);
  printf("  Total turnaround:    %lu\n", turnaround_ticks);

  if (completed > 0) {
    printf("  Average waiting:     %lu ticks\n",
           wait_ticks / completed);

    printf("  Average turnaround:  %lu ticks\n",
           turnaround_ticks / completed);
  }

  if (failed)
    printf("  Note: workload was incomplete because fork failed.\n");
}

int
main(void)
{
  printf("SMARTOS SCHEDULER COMPARISON\n");
  printf("----------------------------\n");

  printf("Same workload: %d CPU-bound child processes.\n", WORKERS);

  printf("Priorities: 2, 5, and 8; each runs %d iterations.\n",
         WORK_ITERATIONS);

  printf("For a cleaner comparison, boot xv6 with CPUS=1.\n");

  run_test(SCHED_BASELINE);
  run_test(SCHED_PRIORITY);

  // Leave SmartOS using the custom scheduler.
  if (setschedpolicy(SCHED_PRIORITY) < 0)
    printf("Warning: could not restore priority scheduler.\n");

  printf("\nComparison completed. Use 'sched' to view current statistics.\n");

  exit(0);
}
