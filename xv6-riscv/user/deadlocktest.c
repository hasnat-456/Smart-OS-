#include "kernel/types.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

int
main(void)
{
  int first, second;
  int ready[2], gate[2];
  int pid1, pid2;
  char signal;
  struct deadlock_info info;

  printf("\nSmartOS Phase 5: Real Deadlock Detection Test\n");

  first = resource_create(1);
  second = resource_create(1);

  if (first < 0 || second < 0) {
    printf("Resource creation failed\n");
    exit(1);
  }

  resource_setmode(RESOURCE_NORMAL);

  if (pipe(ready) < 0 || pipe(gate) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid1 = fork();

  if (pid1 == 0) {
    close(ready[0]);
    close(gate[1]);

    if (resource_request(first, 1) < 0)
      exit(1);

    write(ready[1], "A", 1);
    read(gate[0], &signal, 1);

    printf("Child A requesting second resource...\n");
    resource_request(second, 1);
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

    if (resource_request(second, 1) < 0)
      exit(1);

    write(ready[1], "B", 1);
    read(gate[0], &signal, 1);

    printf("Child B requesting first resource...\n");
    resource_request(first, 1);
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

  // Wait until both children hold their first resource.
  read(ready[0], &signal, 1);
  read(ready[0], &signal, 1);

  printf("Both children acquired their first resource.\n");

  // Allow both children to request their second resource.
  write(gate[1], "GO", 2);

  // Give both children time to enter the resource wait loop.
  int start = uptime();
  while (uptime() - start < 20)
    ;

  printf("\nRunning deadlock detection...\n");

  int count = resource_detect(&info);

  if (count < 0) {
    printf("Deadlock detection system call failed.\n");
  } else {
    printf("Deadlocked processes detected: %d\n", count);

    for (int i = 0; i < info.count; i++)
      printf("Deadlocked PID: %d\n", info.pids[i]);

    if (count == 2)
      printf("Deadlock detection: PASS\n");
    else
      printf("Deadlock detection: FAIL\n");
  }

  // Terminate both blocked children. Their exit cleanup releases resources.
  printf("\nStopping blocked processes...\n");
  kill(pid1);
  kill(pid2);

  wait(0);
  wait(0);

  printf("Both child processes have exited.\n");
  printf("Deadlock test completed.\n");

  exit(0);
}
