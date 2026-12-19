
#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

int
main(void)
{
  int first, second;
  int ready[2], gate[2], done[2];
  int pid1, pid2;
  int victim = -1;
  int victim_allocation = -1;
  int total;
  int count;
  int completed = 0;
  int survivor_completed = 0;
  int start;
  int request1, request2;
  char signal;
  struct deadlock_info info;
  struct resource_process_state state;

  printf("\nSMARTOS PHASE 6: DEADLOCK RECOVERY TEST\n");
  printf("---------------------------------------\n");

  first = resource_create(1);
  second = resource_create(1);

  if (first < 0 || second < 0) {
    printf("Resource creation failed\n");
    exit(1);
  }

  resource_setmode(RESOURCE_NORMAL);

  if (pipe(ready) < 0 || pipe(gate) < 0 || pipe(done) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid1 = fork();

  if (pid1 == 0) {
    close(ready[0]);
    close(gate[1]);
    close(done[0]);

    if (resource_request(first, 1) < 0)
      exit(1);

    write(ready[1], "A", 1);
    read(gate[0], &signal, 1);

    printf("Child A requesting resource 2\n");

    if (resource_request(second, 1) < 0)
      exit(1);

    printf("Child A completed successfully\n");
    write(done[1], "C", 1);
    exit(0);
  }

  if (pid1 < 0) {
    printf("First fork failed\n");
    exit(1);
  }

  pid2 = fork();

  if (pid2 == 0) {
    close(ready[0]);
    close(gate[1]);
    close(done[0]);

    if (resource_request(second, 1) < 0)
      exit(1);

    write(ready[1], "B", 1);
    read(gate[0], &signal, 1);

    printf("Child B requesting resource 1\n");

    if (resource_request(first, 1) < 0)
      exit(1);

    printf("Child B completed successfully\n");
    write(done[1], "C", 1);
    exit(0);
  }

  if (pid2 < 0) {
    printf("Second fork failed\n");
    kill(pid1);
    wait(0);
    exit(1);
  }

  close(ready[1]);
  close(gate[0]);
  close(done[1]);

  read(ready[0], &signal, 1);
  read(ready[0], &signal, 1);

  printf("Both children acquired one resource.\n");

  write(gate[1], "GO", 2);

  // Wait until both children have registered their blocked requests.
  start = uptime();
  request1 = 0;
  request2 = 0;

  while (uptime() - start < 100) {
    request1 = 0;
    request2 = 0;

    for (int i = 0; i < NPROC; i++) {
      if (resource_getprocess(i, &state) < 0)
        continue;

      if (state.pid == pid1 || state.pid == pid2) {
        int has_request = 0;

        for (int r = 0; r < NRESOURCE; r++) {
          if (state.request[r] > 0)
            has_request = 1;
        }

        if (state.pid == pid1)
          request1 = has_request;

        if (state.pid == pid2)
          request2 = has_request;
      }
    }

    if (request1 && request2)
      break;
  }

  if (!request1 || !request2) {
    printf("Both children did not reach the resource-wait state.\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    close(ready[0]);
    close(gate[1]);
    close(done[0]);
    exit(1);
  }

  printf("Both children have outstanding resource requests.\n");
  printf("\nRunning deadlock detection...\n");

  count = resource_detect(&info);

  if (count <= 0) {
    printf("Expected deadlock was not detected.\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    close(ready[0]);
    close(gate[1]);
    close(done[0]);
    exit(1);
  }

  printf("Deadlocked processes: %d\n", count);

  // Select the process with the largest allocation.
  // If tied, select the process with the lower PID.
  for (int i = 0; i < NPROC; i++) {
    if (resource_getprocess(i, &state) < 0)
      continue;

    for (int j = 0; j < info.count; j++) {
      if (state.pid == info.pids[j]) {
        total = 0;

        for (int r = 0; r < NRESOURCE; r++)
          total += state.allocation[r];

        if (total > victim_allocation ||
            (total == victim_allocation &&
             (victim < 0 || state.pid < victim))) {
          victim_allocation = total;
          victim = state.pid;
        }
      }
    }
  }

  if (victim < 0) {
    printf("Could not select a recovery victim.\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    close(ready[0]);
    close(gate[1]);
    close(done[0]);
    exit(1);
  }

  printf("Selected victim PID: %d\n", victim);
  printf("Victim allocated resource units: %d\n",
         victim_allocation);

  printf("\nTerminating selected victim...\n");

  if (kill(victim) < 0) {
    printf("Victim termination request failed.\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    close(ready[0]);
    close(gate[1]);
    close(done[0]);
    exit(1);
  }

  // Check whether the surviving child completes.
  if (read(done[0], &signal, 1) == 1) {
    survivor_completed = 1;
    printf("Surviving child completed successfully.\n");
  } else {
    printf("Surviving child did not complete.\n");
  }

  // wait() can reap either child, so wait for both.
  wait(0);
  wait(0);

  printf("\nChecking resource state after recovery...\n");

  count = resource_detect(&info);

  if (count == 0)
    printf("No remaining deadlock detected.\n");
  else
    printf("Remaining deadlocked processes: %d\n", count);

  if (count == 0 && survivor_completed)
    completed = 1;

  if (completed)
    printf("DEADLOCK RECOVERY: PASS\n");
  else
    printf("DEADLOCK RECOVERY: FAIL\n");

  close(ready[0]);
  close(gate[1]);
  close(done[0]);

  exit(completed ? 0 : 1);
}
