#include "kernel/types.h"
#include "user/user.h"
#include "syncdemo.h"

#define JOBS 4

void
submit_jobs(int id, int empty, int full, int lock)
{
  for(int i = 0; i < JOBS; i++) {
    int job = id * 100 + i + 1;

    sem_wait(empty);
    mutex_lock(lock);

    struct DemoQueue q;
    if(demo_read("spool.dat", &q, sizeof(q)) == 0) {
      demo_queue_put(&q, job);
      demo_write("spool.dat", &q, sizeof(q));
    }

    mutex_unlock(lock);
    sem_post(full);

    printf("Producer %d submitted job %d\n", id, job);
  }
  exit(0);
}

void
printer(int empty, int full, int lock)
{
  for(int i = 0; i < JOBS * 2; i++) {
    sem_wait(full);
    mutex_lock(lock);

    struct DemoQueue q;
    int job = -1;

    if(demo_read("spool.dat", &q, sizeof(q)) == 0) {
      job = demo_queue_get(&q);
      demo_write("spool.dat", &q, sizeof(q));
    }

    mutex_unlock(lock);
    sem_post(empty);

    printf("Printer processed job %d\n", job);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  struct DemoQueue q;
  q.head = q.tail = q.count = 0;
  demo_write("spool.dat", &q, sizeof(q));

  int empty = sem_create(DEMO_QCAP, DEMO_QCAP);
  int full = sem_create(0, DEMO_QCAP);
  int lock = mutex_create();

  if(empty < 0 || full < 0 || lock < 0) {
    printf("Printer Spooler: synchronization setup failed\n");
    exit(1);
  }

  printf("Starting Printer Spooler demonstration\n");

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      submit_jobs(i + 1, empty, full, lock);

  if(fork() == 0)
    printer(empty, full, lock);

  for(int i = 0; i < 3; i++)
    wait(0);

  printf("Printer Spooler demonstration completed\n");

  mutex_destroy(lock);
  sem_destroy(empty);
  sem_destroy(full);
  exit(0);
}
