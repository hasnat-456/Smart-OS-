#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  int sem;
  int ready[2];
  int pid;
  int status;
  char signal;

  printf("\n===== SmartOS Semaphore Tests =====\n");

  // Test 1: Invalid semaphore creation.
  printf("\nTest 1: Invalid creation arguments\n");

  if (sem_create(-1, 1) == -1 &&
      sem_create(2, 1) == -1 &&
      sem_create(0, 0) == -1) {
    printf("PASS: Invalid arguments rejected\n");
  } else {
    printf("FAIL: Invalid arguments accepted\n");
  }

  // Test 2: Counting semaphore.
  printf("\nTest 2: Counting semaphore\n");

  sem = sem_create(2, 3);

  if (sem < 0) {
    printf("FAIL: Semaphore creation\n");
    exit(1);
  }

  if (sem_wait(sem) == 0 &&
      sem_wait(sem) == 0 &&
      sem_post(sem) == 0 &&
      sem_post(sem) == 0 &&
      sem_post(sem) == 0 &&
      sem_post(sem) == -1) {
    printf("PASS: Counting and maximum value checked\n");
  } else {
    printf("FAIL: Counting semaphore operations\n");
    exit(1);
  }

  if (sem_wait(sem) == 0 &&
      sem_wait(sem) == 0 &&
      sem_wait(sem) == 0 &&
      sem_destroy(sem) == 0) {
    printf("PASS: Semaphore destruction\n");
  } else {
    printf("FAIL: Semaphore destruction\n");
    exit(1);
  }

  // Test 3: Invalid and destroyed handles.
  printf("\nTest 3: Invalid semaphore handles\n");

  if (sem_wait(-1) == -1 &&
      sem_post(-1) == -1 &&
      sem_destroy(-1) == -1 &&
      sem_wait(sem) == -1) {
    printf("PASS: Invalid and stale handles rejected\n");
  } else {
    printf("FAIL: Invalid handle accepted\n");
    exit(1);
  }

  // Test 4: Process waiting and waking.
  printf("\nTest 4: Process blocking and wakeup\n");

  sem = sem_create(0, 1);

  if (sem < 0 || pipe(ready) < 0) {
    printf("FAIL: Setup for wakeup test\n");
    exit(1);
  }

  pid = fork();

  if (pid < 0) {
    printf("FAIL: Fork\n");
    exit(1);
  }

  if (pid == 0) {
    close(ready[0]);

    // Tell the parent that this child is ready.
    signal = 'R';
    write(ready[1], &signal, 1);
    close(ready[1]);

    // This should block until the parent posts.
    if (sem_wait(sem) == 0) {
      printf("Child: Woken successfully\n");
      exit(0);
    }

    printf("Child: Semaphore wait failed\n");
    exit(1);
  }

  close(ready[1]);

  if (read(ready[0], &signal, 1) != 1) {
    printf("FAIL: Child readiness signal\n");
    exit(1);
  }

  close(ready[0]);

  // Give the child time to enter sem_wait().
  pause(2);

  if (sem_post(sem) != 0) {
    printf("FAIL: Parent could not post semaphore\n");
    exit(1);
  }

  if (wait(&status) != pid || status != 0) {
    printf("FAIL: Child process did not complete correctly\n");
    exit(1);
  }

  if (sem_destroy(sem) != 0) {
    printf("FAIL: Could not destroy semaphore\n");
    exit(1);
  }

  printf("PASS: Waiting process completed after post\n");

  printf("\n===== Semaphore Tests Completed =====\n");

  exit(0);
}
