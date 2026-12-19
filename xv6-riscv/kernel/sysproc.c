
#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if (t == SBRK_EAGER || n < 0) {
    if (growproc(n) < 0)
      return -1;
  } else {
    if (addr + n < addr)
      return -1;
    if (addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }

  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;

  acquire(&tickslock);
  ticks0 = ticks;

  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }

    sleep(&ticks, &tickslock);
  }

  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);

  return xticks;
}

// SmartOS: return the number of allocated process entries.
uint64
sys_getprocesscount(void)
{
  return getprocesscount();
}

// SmartOS: return information about a process-table entry.
uint64
sys_getprocinfo(void)
{
  int index;
  uint64 addr;

  argint(0, &index);
  argaddr(1, &addr);

  return getprocinfo(index, addr);
}

// SmartOS: retrieve one lifecycle event from a process.
uint64
sys_getprocevent(void)
{
  int index;
  int event_index;
  uint64 addr;

  argint(0, &index);
  argint(1, &event_index);
  argaddr(2, &addr);

  return getprocevent(index, event_index, addr);
}

// SmartOS: change a process priority.
uint64
sys_setpriority(void)
{
  int pid;
  int priority;

  argint(0, &pid);
  argint(1, &priority);

  return setpriority(pid, priority);
}

// SmartOS: change the active scheduler policy.
uint64
sys_setschedpolicy(void)
{
  int policy;

  argint(0, &policy);
  return setschedpolicy(policy);
}

// SmartOS: retrieve system-wide scheduler statistics.
uint64
sys_getschedstats(void)
{
  uint64 addr;

  argaddr(0, &addr);
  return getschedstats(addr);
}

// SmartOS: create a mutex.
uint64
sys_mutex_create(void)
{
  return mutex_create();
}

// SmartOS: acquire a mutex.
uint64
sys_mutex_lock(void)
{
  int id;

  argint(0, &id);
  return mutex_lock(id);
}

// SmartOS: release a mutex.
uint64
sys_mutex_unlock(void)
{
  int id;

  argint(0, &id);
  return mutex_unlock(id);
}

// SmartOS: destroy a mutex.
uint64
sys_mutex_destroy(void)
{
  int id;

  argint(0, &id);
  return mutex_destroy(id);
}

// SmartOS: create a semaphore.
uint64
sys_sem_create(void)
{
  int initial;
  int maximum;

  argint(0, &initial);
  argint(1, &maximum);

  return sem_create(initial, maximum);
}

// SmartOS: wait on a semaphore.
uint64
sys_sem_wait(void)
{
  int id;

  argint(0, &id);

  return sem_wait(id);
}

// SmartOS: post to a semaphore.
uint64
sys_sem_post(void)
{
  int id;

  argint(0, &id);

  return sem_post(id);
}

// SmartOS: destroy a semaphore.
uint64
sys_sem_destroy(void)
{
  int id;

  argint(0, &id);

  return sem_destroy(id);
}

// SmartOS resource manager system calls.
uint64
sys_resource_create(void)
{
  int total;
  argint(0, &total);
  return resource_create(total);
}

uint64
sys_resource_request(void)
{
  int id, units;
  argint(0, &id);
  argint(1, &units);
  return resource_request(id, units);
}

uint64
sys_resource_release(void)
{
  int id, units;
  argint(0, &id);
  argint(1, &units);
  return resource_release(id, units);
}

uint64
sys_resource_setmax(void)
{
  int id, maximum;
  argint(0, &id);
  argint(1, &maximum);
  return resource_setmax(id, maximum);
}

uint64
sys_resource_setmode(void)
{
  int mode;
  argint(0, &mode);
  return resource_setmode(mode);
}

uint64
sys_resource_detect(void)
{
  uint64 addr;
  argaddr(0, &addr);
  return resource_detect(addr);
}

uint64
sys_resource_getstate(void)
{
  uint64 addr;
  argaddr(0, &addr);
  return resource_getstate(addr);
}

uint64
sys_resource_safety(void)
{
  uint64 addr;
  argaddr(0, &addr);
  return resource_safety(addr);
}

uint64
sys_resource_getprocess(void)
{
  int slot;
  uint64 addr;
  argint(0, &slot);
  argaddr(1, &addr);
  return resource_getprocess(slot, addr);
}
