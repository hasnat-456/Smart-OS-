
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int id;
  int ready[2];
  int acquired[2];
  int pid;
  int status;
  char signal;

  printf("Starting mutex tests...\n");

  // Test 1: Create mutex
  id = mutex_create();

  if (id < 0) {
    printf("FAIL: mutex creation\n");
    exit(1);
  }

  printf("PASS: mutex creation\n");

  // Test 2: Lock mutex
  if (mutex_lock(id) != 0) {
    printf("FAIL: mutex lock\n");
    exit(1);
  }

  printf("PASS: mutex lock\n");

  // Test 3: Recursive lock should fail
  if (mutex_lock(id) != -1) {
    printf("FAIL: recursive lock protection\n");
    exit(1);
  }

  printf("PASS: recursive lock protection\n");

  // Test 4: Unlock mutex
  if (mutex_unlock(id) != 0) {
    printf("FAIL: mutex unlock\n");
    exit(1);
  }

  printf("PASS: mutex unlock\n");

  // Test 5: Unlocking again should fail
  if (mutex_unlock(id) != -1) {
    printf("FAIL: invalid unlock protection\n");
    exit(1);
  }

  printf("PASS: invalid unlock protection\n");

  // Test 6: Destroy mutex
  if (mutex_destroy(id) != 0) {
    printf("FAIL: mutex destruction\n");
    exit(1);
  }

  printf("PASS: mutex destruction\n");

  // Test 7: Locking destroyed mutex should fail
  if (mutex_lock(id) != -1) {
    printf("FAIL: destroyed mutex protection\n");
    exit(1);
  }

  printf("PASS: destroyed mutex protection\n");

  // Test 8: Create mutex for multi-process testing
  id = mutex_create();

  if (id < 0) {
    printf("FAIL: multi-process mutex creation\n");
    exit(1);
  }

  // Create pipes for parent-child communication
  if (pipe(ready) < 0 || pipe(acquired) < 0) {
    printf("FAIL: pipe creation\n");
    exit(1);
  }

  // Parent locks the mutex before creating child
  if (mutex_lock(id) != 0) {
    printf("FAIL: parent mutex lock\n");
    exit(1);
  }

  pid = fork();

  if (pid < 0) {
    printf("FAIL: fork\n");
    exit(1);
  }

  if (pid == 0) {
    // Child process
    close(ready[0]);
    close(acquired[0]);

    // Inform parent that child is ready
    signal = 'R';
    write(ready[1], &signal, 1);

    // Child should block because parent owns the mutex
    if (mutex_lock(id) != 0) {
      signal = 'F';
      write(acquired[1], &signal, 1);
      exit(1);
    }

    // Child acquired the mutex
    if (mutex_unlock(id) != 0) {
      signal = 'F';
      write(acquired[1], &signal, 1);
      exit(1);
    }

    signal = 'A';
    write(acquired[1], &signal, 1);

    close(ready[1]);
    close(acquired[1]);

    exit(0);
  }

  // Parent process
  close(ready[1]);
  close(acquired[1]);

  // Wait for child to announce its lock attempt
  if (read(ready[0], &signal, 1) != 1 || signal != 'R') {
    printf("FAIL: child ready signal\n");
    exit(1);
  }

  printf("Child is requesting the locked mutex...\n");

  // Give the child time to attempt locking
  for (volatile int i = 0; i < 10000000; i++) {
    // Delay loop
  }

  // Parent releases the mutex
  if (mutex_unlock(id) != 0) {
    printf("FAIL: parent mutex unlock\n");
    exit(1);
  }

  // Wait for child to report successful acquisition
  if (read(acquired[0], &signal, 1) != 1 || signal != 'A') {
    printf("FAIL: child mutex acquisition\n");
    exit(1);
  }

  // Wait for child to finish
  wait(&status);

  if (status != 0) {
    printf("FAIL: child process\n");
    exit(1);
  }

  printf("PASS: child acquired mutex after parent unlocked it\n");

  close(ready[0]);
  close(acquired[0]);

  // Test 9: Destroy mutex after both processes finish
  if (mutex_destroy(id) != 0) {
    printf("FAIL: multi-process mutex destruction\n");
    exit(1);
  }

  printf("PASS: multi-process mutex destruction\n");

  printf("All mutex tests passed!\n");

  exit(0);
}

