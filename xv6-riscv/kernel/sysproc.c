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

    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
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
