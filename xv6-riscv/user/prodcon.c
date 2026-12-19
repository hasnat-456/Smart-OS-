#include "kernel/types.h"
#include "user/user.h"
#include "syncdemo.h"

#define ITEMS 4

void
producer(int id, int empty, int full, int lock)
{
  for(int i = 0; i < ITEMS; i++) {
    sem_wait(empty);
    mutex_lock(lock);

    struct DemoQueue q;
    if(demo_read("pc.dat", &q, sizeof(q)) == 0) {
      demo_queue_put(&q, id * 100 + i);
      demo_write("pc.dat", &q, sizeof(q));
    }

    mutex_unlock(lock);
    sem_post(full);
  }
  exit(0);
}

void
consumer(int full, int empty, int lock)
{
  for(int i = 0; i < ITEMS; i++) {
    sem_wait(full);
    mutex_lock(lock);

    struct DemoQueue q;
    int value = -1;

    if(demo_read("pc.dat", &q, sizeof(q)) == 0) {
      value = demo_queue_get(&q);
      demo_write("pc.dat", &q, sizeof(q));
    }

    mutex_unlock(lock);
    sem_post(empty);
    printf("Consumer received item %d\n", value);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  struct DemoQueue q;
  q.head = q.tail = q.count = 0;
  demo_write("pc.dat", &q, sizeof(q));

  int empty = sem_create(DEMO_QCAP, DEMO_QCAP);
  int full = sem_create(0, DEMO_QCAP);
  int lock = mutex_create();

  if(empty < 0 || full < 0 || lock < 0) {
    printf("Producer-Consumer: synchronization setup failed\n");
    exit(1);
  }

  printf("Starting Producer-Consumer demonstration\n");

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      producer(i + 1, empty, full, lock);

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      consumer(full, empty, lock);

  for(int i = 0; i < 4; i++)
    wait(0);

  printf("Producer-Consumer demonstration completed\n");

  mutex_destroy(lock);
  sem_destroy(empty);
  sem_destroy(full);
  exit(0);
}
