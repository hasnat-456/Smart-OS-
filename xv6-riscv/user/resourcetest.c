#include "kernel/types.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

int
main(void)
{
  int first, second;
  struct resource_state state;
  struct deadlock_info deadlocks;

  printf("\nSmartOS Phase 5: Resource Manager Test\n");

  first = resource_create(3);
  second = resource_create(2);

  if (first < 0 || second < 0) {
    printf("Resource creation failed\n");
    exit(1);
  }

  printf("Created resource %d with 3 instances\n", first);
  printf("Created resource %d with 2 instances\n", second);

  printf("\nTesting Banker's avoidance mode...\n");

  if (resource_setmode(RESOURCE_AVOIDANCE) < 0 ||
      resource_setmax(first, 2) < 0 ||
      resource_setmax(second, 1) < 0) {
    printf("Avoidance configuration failed\n");
    exit(1);
  }

  if (resource_request(first, 1) == 0)
    printf("First resource request: GRANTED\n");
  else
    printf("First resource request: REJECTED\n");

  if (resource_request(second, 1) == 0)
    printf("Second resource request: GRANTED\n");
  else
    printf("Second resource request: REJECTED\n");

  if (resource_getstate(&state) == 0) {
    printf("\nResource state for PID %d\n", state.pid);

    for (int i = 0; i < NRESOURCE; i++) {
      if (state.total[i] > 0) {
        printf("Resource %d: Total=%d Available=%d "
               "Allocated=%d Maximum=%d Need=%d\n",
               i, state.total[i], state.available[i],
               state.allocation[i], state.maximum[i],
               state.need[i]);
      }
    }
  }

  printf("\nTesting deadlock detection...\n");

  int count = resource_detect(&deadlocks);

  if (count >= 0) {
    printf("Deadlocked processes detected: %d\n", count);

    for (int i = 0; i < deadlocks.count; i++)
      printf("Deadlocked PID: %d\n", deadlocks.pids[i]);
  } else {
    printf("Deadlock detection failed\n");
  }

  printf("\nReleasing allocated resources...\n");
  resource_release(first, 1);
  resource_release(second, 1);

  printf("Testing resource ordering prevention...\n");

  resource_setmode(RESOURCE_PREVENTION);

  if (resource_request(second, 1) == 0) {
    printf("Higher resource ID acquired\n");

    if (resource_request(first, 1) < 0)
      printf("Lower resource ID request rejected: PASS\n");
    else {
      printf("Unexpected lower resource acquisition\n");
      resource_release(first, 1);
    }

    resource_release(second, 1);
  } else {
    printf("Resource acquisition failed\n");
  }

  resource_setmode(RESOURCE_NORMAL);

  printf("\nPhase 5 resource manager test completed.\n");
  exit(0);
}
