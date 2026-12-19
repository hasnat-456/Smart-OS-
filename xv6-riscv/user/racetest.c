#include "kernel/types.h"
#include "user/user.h"
#include "syncdemo.h"

struct Counter {
  int value;
};

void
race_worker(int ready, int gate)
{
  struct Counter c;

  demo_read("race.dat", &c, sizeof(c));

  /* Tell the parent that this process has read the old value. */
  sem_post(ready);

  /* Both processes wait here until both have read the same value. */
  sem_wait(gate);

  c.value++;
  demo_write("race.dat", &c, sizeof(c));

  exit(0);
}

void
locked_worker(int lock)
{
  for(int i = 0; i < 100; i++) {
    mutex_lock(lock);

    struct Counter c;
    demo_read("race.dat", &c, sizeof(c));
    c.value++;
    demo_write("race.dat", &c, sizeof(c));

    mutex_unlock(lock);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  struct Counter c;
  c.value = 0;
  demo_write("race.dat", &c, sizeof(c));

  int ready = sem_create(0, 2);
  int gate = sem_create(0, 2);

  if(ready < 0 || gate < 0) {
    printf("Race test: semaphore creation failed\n");
    exit(1);
  }

  printf("Running deliberately unsynchronized increments\n");

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      race_worker(ready, gate);

  /* Wait until both children have read the original counter. */
  sem_wait(ready);
  sem_wait(ready);

  /* Now allow both children to write their incremented value. */
  sem_post(gate);
  sem_post(gate);

  wait(0);
  wait(0);

  demo_read("race.dat", &c, sizeof(c));
  printf("Without mutex: expected 2, actual %d\n", c.value);

  sem_destroy(ready);
  sem_destroy(gate);

  c.value = 0;
  demo_write("race.dat", &c, sizeof(c));

  int lock = mutex_create();
  if(lock < 0) {
    printf("Race test: mutex creation failed\n");
    exit(1);
  }

  printf("Running increments with mutex protection\n");

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      locked_worker(lock);

  wait(0);
  wait(0);

  demo_read("race.dat", &c, sizeof(c));
  printf("With mutex: expected 200, actual %d\n", c.value);

  mutex_destroy(lock);
  exit(0);
}
