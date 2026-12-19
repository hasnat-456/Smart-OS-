#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

static void
launch(char *program, char *argument)
{
  int pid;
  char *args[3];

  args[0] = program;
  args[1] = argument;
  args[2] = 0;

  pid = fork();

  if (pid < 0) {
    printf("Fork failed.\n");
    return;
  }

  if (pid == 0) {
    exec(program, args);
    printf("Could not execute %s\n", program);
    exit(1);
  }

  wait(0);
}

static void
showresources(void)
{
  int i, found;
  struct resource_state state;
  struct resource_process_state process;

  if (resource_getstate(&state) < 0) {
    printf("Could not retrieve resource information.\n");
    return;
  }

  printf("\nSMARTOS RESOURCE MONITOR\n");
  printf("------------------------\n");
  printf("Resource types: %d\n", state.resource_count);

  for (i = 0; i < NRESOURCE; i++) {
    if (state.total[i] > 0) {
      printf("Resource %d: Total=%d Available=%d\n",
             i, state.total[i], state.available[i]);
    }
  }

  printf("\nProcess resource allocations:\n");
  found = 0;

  for (i = 0; i < NPROC; i++) {
    if (resource_getprocess(i, &process) < 0)
      continue;

    if (process.pid == 0)
      continue;

    for (int r = 0; r < NRESOURCE; r++) {
      if (process.allocation[r] > 0 ||
          process.maximum[r] > 0 ||
          process.request[r] > 0) {
        printf("PID %d Resource %d: Allocated=%d Maximum=%d Need=%d Request=%d\n",
               process.pid, r, process.allocation[r],
               process.maximum[r], process.need[r],
               process.request[r]);
        found = 1;
      }
    }
  }

  if (!found)
    printf("No active resource allocations found.\n");
}

static void
checkdeadlock(void)
{
  int count, i;
  struct deadlock_info info;

  count = resource_detect(&info);

  if (count < 0) {
    printf("Deadlock detection failed.\n");
    return;
  }

  printf("\nSMARTOS DEADLOCK CHECK\n");
  printf("----------------------\n");

  if (count == 0) {
    printf("No deadlocked processes detected.\n");
    return;
  }

  printf("Deadlocked processes: %d\n", count);

  for (i = 0; i < info.count; i++)
    printf("Deadlocked PID: %d\n", info.pids[i]);
}

static void
checkbanker(void)
{
  int i;
  struct banker_safety_info info;

  if (resource_safety(&info) < 0) {
    printf("Banker's safety check failed.\n");
    return;
  }

  printf("\nBANKER'S SAFETY CHECK\n");
  printf("--------------------\n");

  if (info.safe == 0) {
    printf("Current resource state is UNSAFE.\n");
    return;
  }

  printf("Current resource state is SAFE.\n");

  if (info.count > 0) {
    printf("Safe sequence: ");

    for (i = 0; i < info.count; i++) {
      printf("%d", info.sequence[i]);

      if (i < info.count - 1)
        printf(" -> ");
    }

    printf("\n");
  }
}

static void
help(void)
{
  printf("\nSMARTOS COMMAND INTERFACE\n");
  printf("-------------------------\n");
  printf("help              Show available commands\n");
  printf("ps                Process monitor\n");
  printf("sched             Scheduler statistics\n");
  printf("sched 0           Select baseline scheduler\n");
  printf("sched 1           Select priority scheduler\n");
  printf("stats             Scheduler statistics\n");
  printf("resources         Resource monitor\n");
  printf("deadlock-check    Detect deadlocks\n");
  printf("banker-check      Check Banker's safety\n");
  printf("events            Process lifecycle events\n");
  printf("mutex-test        Run mutex test\n");
  printf("semaphore-test    Run semaphore test\n");
  printf("ipc-test          Run IPC test\n");
  printf("event-test        Run event test\n");
  printf("recovery-test     Run deadlock recovery test\n");
  printf("resource-test     Run resource manager test\n");
  printf("exit              Exit SmartOS command interface\n");
  printf("\nNote: Live mutex/semaphore state inspection is not exposed by the current API.\n");
}

int
main(void)
{
  char line[128];
  char *command;
  char *argument;
  int i;

  printf("\n");
  printf("====================================\n");
  printf("       SMARTOS COMMAND INTERFACE    \n");
  printf("====================================\n");
  printf("Type 'help' to see available commands.\n");

  while (1) {
    printf("\nsmartos> ");

    memset(line, 0, sizeof(line));

    if (gets(line, sizeof(line)) == 0)
      break;

    i = strlen(line);

    if (i > 0 && line[i - 1] == '\n')
      line[i - 1] = 0;

    command = line;

    while (*command == ' ' || *command == '\t')
      command++;

    if (*command == 0)
      continue;

    argument = command;

    while (*argument != 0 &&
           *argument != ' ' &&
           *argument != '\t')
      argument++;

    if (*argument != 0) {
      *argument++ = 0;

      while (*argument == ' ' || *argument == '\t')
        argument++;

      if (*argument == 0)
        argument = 0;
      else {
        char *end = argument;

        while (*end != 0 && *end != ' ' && *end != '\t')
          end++;

        if (*end != 0) {
          printf("Please enter only one argument.\n");
          continue;
        }
      }
    } else {
      argument = 0;
    }

    if (strcmp(command, "help") == 0) {
      help();
    } else if (strcmp(command, "exit") == 0 ||
               strcmp(command, "quit") == 0) {
      break;
    } else if (strcmp(command, "ps") == 0 && argument == 0) {
      launch("ps", 0);
    } else if (strcmp(command, "sched") == 0) {
      if (argument != 0 &&
          strcmp(argument, "0") != 0 &&
          strcmp(argument, "1") != 0) {
        printf("Usage: sched [0|1]\n");
      } else {
        launch("sched", argument);
      }
    } else if (strcmp(command, "stats") == 0 && argument == 0) {
      launch("sched", 0);
    } else if (strcmp(command, "resources") == 0 && argument == 0) {
      showresources();
    } else if (strcmp(command, "deadlock-check") == 0 && argument == 0) {
      checkdeadlock();
    } else if (strcmp(command, "banker-check") == 0 && argument == 0) {
      checkbanker();
    } else if (strcmp(command, "events") == 0 && argument == 0) {
      launch("events", 0);
    } else if (strcmp(command, "mutex-test") == 0 && argument == 0) {
      launch("mutextest", 0);
    } else if (strcmp(command, "semaphore-test") == 0 && argument == 0) {
      launch("semtest", 0);
    } else if (strcmp(command, "ipc-test") == 0 && argument == 0) {
      launch("ipctest", 0);
    } else if (strcmp(command, "event-test") == 0 && argument == 0) {
      launch("eventtest", 0);
    } else if (strcmp(command, "recovery-test") == 0 && argument == 0) {
      launch("recoverytest", 0);
    } else if (strcmp(command, "resource-test") == 0 && argument == 0) {
      launch("resourcetest", 0);
    } else {
      printf("Unknown command or invalid arguments. Type 'help'.\n");
    }
  }

  printf("Leaving SmartOS command interface.\n");
  exit(0);
}
