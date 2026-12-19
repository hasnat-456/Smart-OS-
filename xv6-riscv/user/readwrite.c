#include "kernel/types.h"
#include "user/user.h"
#include "syncdemo.h"

struct RWCount {
  int readers;
};

struct RWValue {
  int value;
};

void
reader(int count_lock, int resource_lock, int id)
{
  for(int i = 0; i < 5; i++) {
    mutex_lock(count_lock);

    struct RWCount c;
    demo_read("rwcount.dat", &c, sizeof(c));
    c.readers++;
    demo_write("rwcount.dat", &c, sizeof(c));

    if(c.readers == 1)
      mutex_lock(resource_lock);

    mutex_unlock(count_lock);

    struct RWValue v;
    demo_read("rwvalue.dat", &v, sizeof(v));
    printf("Reader %d read value %d\n", id, v.value);

    mutex_lock(count_lock);
    demo_read("rwcount.dat", &c, sizeof(c));
    c.readers--;
    demo_write("rwcount.dat", &c, sizeof(c));

    if(c.readers == 0)
      mutex_unlock(resource_lock);

    mutex_unlock(count_lock);
  }
  exit(0);
}

void
writer(int resource_lock, int id)
{
  for(int i = 0; i < 5; i++) {
    mutex_lock(resource_lock);

    struct RWValue v;
    demo_read("rwvalue.dat", &v, sizeof(v));
    v.value++;
    demo_write("rwvalue.dat", &v, sizeof(v));

    printf("Writer %d updated value to %d\n", id, v.value);
    mutex_unlock(resource_lock);
  }
  exit(0);
}

int
main(int argc, char *argv[])
{
  struct RWCount c;
  struct RWValue v;
  c.readers = 0;
  v.value = 0;

  demo_write("rwcount.dat", &c, sizeof(c));
  demo_write("rwvalue.dat", &v, sizeof(v));

  int count_lock = mutex_create();
  int resource_lock = mutex_create();

  if(count_lock < 0 || resource_lock < 0) {
    printf("Reader-Writer: mutex creation failed\n");
    exit(1);
  }

  printf("Starting Reader-Writer demonstration\n");

  for(int i = 0; i < 3; i++)
    if(fork() == 0)
      reader(count_lock, resource_lock, i + 1);

  for(int i = 0; i < 2; i++)
    if(fork() == 0)
      writer(resource_lock, i + 1);

  for(int i = 0; i < 5; i++)
    wait(0);

  demo_read("rwvalue.dat", &v, sizeof(v));
  printf("Final shared value: %d (expected 10)\n", v.value);

  mutex_destroy(count_lock);
  mutex_destroy(resource_lock);
  exit(0);
}
