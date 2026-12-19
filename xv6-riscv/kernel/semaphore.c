
// SmartOS kernel semaphore implementation.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define NSEM 32
#define SEM_SLOT_BITS 5
#define SEM_SLOT_MASK (NSEM - 1)
#define SEM_MAX_GENERATION 0x03ffffffU

struct kernel_semaphore {
  int used;
  uint generation;
  int value;
  int maximum;
  int waiters;
};

static struct kernel_semaphore semaphores[NSEM];
static struct spinlock sem_table_lock;

// Find a semaphore using its handle.
// The caller must hold sem_table_lock.
static struct kernel_semaphore *
sem_lookup(int id)
{
  uint slot;
  uint generation;
  struct kernel_semaphore *s;

  if (id <= 0)
    return 0;

  slot = (uint)id & SEM_SLOT_MASK;
  generation = (uint)id >> SEM_SLOT_BITS;

  if (generation == 0 || slot >= NSEM)
    return 0;

  s = &semaphores[slot];

  if (!s->used || s->generation != generation)
    return 0;

  return s;
}

// Initialize the semaphore table.
void
seminit(void)
{
  initlock(&sem_table_lock, "sem_table");

  for (int i = 0; i < NSEM; i++) {
    semaphores[i].used = 0;
    semaphores[i].generation = 0;
    semaphores[i].value = 0;
    semaphores[i].maximum = 0;
    semaphores[i].waiters = 0;
  }
}

// Create a binary or counting semaphore.
int
sem_create(int initial, int maximum)
{
  struct kernel_semaphore *s;
  uint generation;
  int id;

  if (maximum <= 0 || initial < 0 || initial > maximum)
    return -1;

  acquire(&sem_table_lock);

  for (int i = 0; i < NSEM; i++) {
    s = &semaphores[i];

    if (!s->used) {
      generation = s->generation;

      if (generation >= SEM_MAX_GENERATION)
        generation = 1;
      else
        generation++;

      if (generation == 0)
        generation = 1;

      s->generation = generation;
      s->used = 1;
      s->value = initial;
      s->maximum = maximum;
      s->waiters = 0;

      id = (int)((generation << SEM_SLOT_BITS) | (uint)i);

      release(&sem_table_lock);
      return id;
    }
  }

  release(&sem_table_lock);
  return -1;
}

// Wait on a semaphore.
// If its value is zero, the process sleeps until another process posts.
int
sem_wait(int id)
{
  struct kernel_semaphore *s;
  struct proc *p = myproc();

  acquire(&sem_table_lock);

  s = sem_lookup(id);

  if (s == 0) {
    release(&sem_table_lock);
    return -1;
  }

  while (s->value == 0) {
    if (killed(p)) {
      release(&sem_table_lock);
      return -1;
    }

    s->waiters++;

    sleep(s, &sem_table_lock);

    s->waiters--;
  }

  if (killed(p)) {
    release(&sem_table_lock);
    return -1;
  }

  s->value--;

  release(&sem_table_lock);
  return 0;
}

// Post to a semaphore and wake processes waiting on it.
int
sem_post(int id)
{
  struct kernel_semaphore *s;

  acquire(&sem_table_lock);

  s = sem_lookup(id);

  if (s == 0 || s->value >= s->maximum) {
    release(&sem_table_lock);
    return -1;
  }

  s->value++;

  wakeup(s);

  release(&sem_table_lock);
  return 0;
}

// Destroy a semaphore only when no processes are waiting.
int
sem_destroy(int id)
{
  struct kernel_semaphore *s;

  acquire(&sem_table_lock);

  s = sem_lookup(id);

  if (s == 0 || s->waiters != 0) {
    release(&sem_table_lock);
    return -1;
  }

  s->used = 0;
  s->value = 0;
  s->maximum = 0;

  release(&sem_table_lock);
  return 0;
}
