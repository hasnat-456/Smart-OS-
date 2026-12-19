// SmartOS kernel mutex implementation.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define NMUTEX 32
#define MUTEX_SLOT_BITS 5
#define MUTEX_SLOT_MASK (NMUTEX - 1)
#define MUTEX_MAX_GENERATION 0x03ffffffU

struct kernel_mutex {
  int used;
  uint generation;
  int owner;
  int waiters;
};

static struct kernel_mutex mutexes[NMUTEX];
static struct spinlock mutex_table_lock;

// Convert a handle into a table entry.
// The caller must hold mutex_table_lock.
static struct kernel_mutex *
mutex_lookup(int id)
{
  uint slot;
  uint generation;
  struct kernel_mutex *m;

  if (id <= 0)
    return 0;

  slot = (uint)id & MUTEX_SLOT_MASK;
  generation = (uint)id >> MUTEX_SLOT_BITS;

  if (generation == 0 || slot >= NMUTEX)
    return 0;

  m = &mutexes[slot];

  if (!m->used || m->generation != generation)
    return 0;

  return m;
}

// Initialize the mutex table.
void
mutexinit(void)
{
  initlock(&mutex_table_lock, "mutex_table");

  for (int i = 0; i < NMUTEX; i++) {
    mutexes[i].used = 0;
    mutexes[i].generation = 0;
    mutexes[i].owner = 0;
    mutexes[i].waiters = 0;
  }
}

// Create a mutex and return its handle.
int
mutex_create(void)
{
  struct kernel_mutex *m;
  uint generation;
  int id;

  acquire(&mutex_table_lock);

  for (int i = 0; i < NMUTEX; i++) {
    m = &mutexes[i];

    if (!m->used) {
      generation = m->generation;

      if (generation >= MUTEX_MAX_GENERATION)
        generation = 1;
      else
        generation++;

      if (generation == 0)
        generation = 1;

      m->generation = generation;
      m->used = 1;
      m->owner = 0;
      m->waiters = 0;

      id = (int)((generation << MUTEX_SLOT_BITS) | (uint)i);

      release(&mutex_table_lock);
      return id;
    }
  }

  release(&mutex_table_lock);
  return -1;
}

// Acquire a mutex. Sleep if another process owns it.
int
mutex_lock(int id)
{
  struct kernel_mutex *m;
  struct proc *p = myproc();

  acquire(&mutex_table_lock);

  m = mutex_lookup(id);

  if (m == 0) {
    release(&mutex_table_lock);
    return -1;
  }

  while (m->owner != 0) {
    // Do not allow recursive locking.
    if (m->owner == p->pid) {
      release(&mutex_table_lock);
      return -1;
    }

    if (killed(p)) {
      release(&mutex_table_lock);
      return -1;
    }

    m->waiters++;

    // Atomically release the table lock and sleep.
    sleep(m, &mutex_table_lock);

    // sleep() returns with mutex_table_lock reacquired.
    m->waiters--;
  }

  if (killed(p)) {
    release(&mutex_table_lock);
    return -1;
  }

  m->owner = p->pid;

  release(&mutex_table_lock);
  return 0;
}

// Release a mutex owned by the current process.
int
mutex_unlock(int id)
{
  struct kernel_mutex *m;
  struct proc *p = myproc();

  acquire(&mutex_table_lock);

  m = mutex_lookup(id);

  if (m == 0 || m->owner != p->pid) {
    release(&mutex_table_lock);
    return -1;
  }

  m->owner = 0;

  // Wake processes waiting for this mutex.
  wakeup(m);

  release(&mutex_table_lock);
  return 0;
}

// Destroy an unlocked mutex with no waiting processes.
int
mutex_destroy(int id)
{
  struct kernel_mutex *m;

  acquire(&mutex_table_lock);

  m = mutex_lookup(id);

  if (m == 0 || m->owner != 0 || m->waiters != 0) {
    release(&mutex_table_lock);
    return -1;
  }

  m->used = 0;

  release(&mutex_table_lock);
  return 0;
}

// Release every mutex owned by a process that is exiting.
void
mutex_release_process(struct proc *p)
{
  struct kernel_mutex *m;

  acquire(&mutex_table_lock);

  for (int i = 0; i < NMUTEX; i++) {
    m = &mutexes[i];

    if (m->used && m->owner == p->pid) {
      m->owner = 0;
      wakeup(m);
    }
  }

  release(&mutex_table_lock);
}
