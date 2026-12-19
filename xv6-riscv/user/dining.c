#include "kernel/types.h"
#include "user/user.h"

void
philosopher(int id, int forks[])
{
  int left = id;
  int right = (id + 1) % 5;

  int first = left < right ? left : right;
  int second = left < right ? right : left;

  for(int i = 0; i < 3; i++) {
    printf("Philosopher %d is thinking\n", id + 1);

    sem_wait(forks[first]);
    sem_wait(forks[second]);

    printf("Philosopher %d is eating\n", id + 1);

    sem_post(forks[second]);
    sem_post(forks[first]);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  int forks[5];

  for(int i = 0; i < 5; i++) {
    forks[i] = sem_create(1, 1);
    if(forks[i] < 0) {
      printf("Dining Philosophers: semaphore creation failed\n");
      exit(1);
    }
  }

  printf("Starting Dining Philosophers demonstration\n");

  for(int i = 0; i < 5; i++)
    if(fork() == 0)
      philosopher(i, forks);

  for(int i = 0; i < 5; i++)
    wait(0);

  for(int i = 0; i < 5; i++)
    sem_destroy(forks[i]);

  printf("Dining Philosophers demonstration completed\n");
  exit(0);
}
