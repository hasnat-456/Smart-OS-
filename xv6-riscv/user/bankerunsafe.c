#include "kernel/types.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

int
main(void)
{
  int resource;
  int ready[2], gate1[2], gate2[2], resultpipe[2];
  int pid1, pid2;
  int result;
  int i;
  struct banker_safety_info safety;
  char signal, first, second;

  printf("\nSmartOS Phase 5: Banker's Unsafe State Test\n");

  resource = resource_create(3);

  if (resource < 0) {
    printf("Resource creation failed\n");
    exit(1);
  }

  if (resource_setmode(RESOURCE_AVOIDANCE) < 0) {
    printf("Could not enable avoidance mode\n");
    exit(1);
  }

  if (pipe(ready) < 0 || pipe(gate1) < 0 ||
      pipe(gate2) < 0 || pipe(resultpipe) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid1 = fork();

  if (pid1 == 0) {
    close(ready[0]);
    close(gate1[1]);
    close(gate2[0]);
    close(gate2[1]);
    close(resultpipe[0]);

    if (resource_setmax(resource, 3) < 0 ||
        resource_request(resource, 1) < 0) {
      write(ready[1], "E", 1);
      exit(1);
    }

    write(ready[1], "A", 1);
    read(gate1[0], &signal, 1);

    printf("Process P1 requesting another instance...\n");

    result = resource_request(resource, 1);
    write(resultpipe[1], &result, sizeof(result));
    exit(0);
  }

  if (pid1 < 0) {
    printf("First fork failed\n");
    exit(1);
  }

  pid2 = fork();

  if (pid2 == 0) {
    close(ready[0]);
    close(gate1[0]);
    close(gate1[1]);
    close(gate2[1]);
    close(resultpipe[0]);
    close(resultpipe[1]);

    if (resource_setmax(resource, 2) < 0 ||
        resource_request(resource, 1) < 0) {
      write(ready[1], "E", 1);
      exit(1);
    }

    write(ready[1], "B", 1);
    read(gate2[0], &signal, 1);
    exit(0);
  }

  if (pid2 < 0) {
    printf("Second fork failed\n");
    kill(pid1);
    wait(0);
    exit(1);
  }

  close(ready[1]);
  close(gate1[0]);
  close(gate2[0]);
  close(resultpipe[1]);

  read(ready[0], &first, 1);
  read(ready[0], &second, 1);

  if (!((first == 'A' && second == 'B') ||
        (first == 'B' && second == 'A'))) {
    printf("Process setup failed\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    exit(1);
  }

  printf("Both processes acquired one instance.\n");
  printf("Available instances: 1\n");
  printf("P1: Allocation=1, Maximum=3, Need=2\n");
  printf("P2: Allocation=1, Maximum=2, Need=1\n");

  printf("\nChecking the initial state using Banker's algorithm...\n");

  if (resource_safety(&safety) < 0) {
    printf("Could not retrieve Banker's safety result.\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    exit(1);
  }

  if (safety.safe) {
    printf("Initial state is SAFE.\n");
    printf("Safe sequence: ");

    for (i = 0; i < safety.count; i++) {
      printf("%d", safety.sequence[i]);

      if (i < safety.count - 1)
        printf(" -> ");
    }

    printf("\n");
  } else {
    printf("Initial state is UNSAFE.\n");
  }

  write(gate1[1], "G", 1);

  if (read(resultpipe[0], &result, sizeof(result))
      != sizeof(result)) {
    printf("Could not read P1 request result\n");
    kill(pid1);
    kill(pid2);
    wait(0);
    wait(0);
    exit(1);
  }

  if (result < 0) {
    printf("P1 request rejected by Banker's algorithm.\n");
    printf("Unsafe state prevented: PASS\n");
  } else {
    printf("P1 request was granted unexpectedly.\n");
    printf("Unsafe state prevention: FAIL\n");
  }

  kill(pid2);
  wait(0);
  wait(0);

  resource_setmode(RESOURCE_NORMAL);

  printf("Banker's unsafe-state test completed.\n");
  exit(0);
}
