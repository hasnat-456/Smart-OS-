
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "syscall.h"
#include "defs.h"

// Fetch the system call arguments from the process's trapframe.
static uint64
argraw(int n)
{
  struct proc *p = myproc();

  switch (n) {
  case 0:
    return p->trapframe->a0;
  case 1:
    return p->trapframe->a1;
  case 2:
    return p->trapframe->a2;
  case 3:
    return p->trapframe->a3;
  case 4:
    return p->trapframe->a4;
  case 5:
    return p->trapframe->a5;
  }

  panic("argraw");
  return -1;
}

void
argint(int n, int *ip)
{
  *ip = argraw(n);
}

void
argaddr(int n, uint64 *ip)
{
  *ip = argraw(n);
}

int
fetchaddr(uint64 addr, uint64 *ip)
{
  struct proc *p = myproc();

  if (addr >= p->sz || addr + sizeof(uint64) > p->sz)
    return -1;

  if (copyin(p->pagetable, p->sz, (char *)ip, addr, sizeof(*ip)) != 0)
    return -1;

  return 0;
}

int
fetchstr(uint64 addr, char *buf, int max)
{
  struct proc *p = myproc();

  if (copyinstr(p->pagetable, p->sz, buf, addr, max) < 0)
    return -1;

  return strlen(buf);
}

int
argstr(int n, char *buf, int max)
{
  uint64 addr;

  argaddr(n, &addr);

  return fetchstr(addr, buf, max);
}

// Prototypes for the functions that handle system calls.
extern uint64 sys_fork(void);
extern uint64 sys_exit(void);
extern uint64 sys_wait(void);
extern uint64 sys_pipe(void);
extern uint64 sys_read(void);
extern uint64 sys_kill(void);
extern uint64 sys_exec(void);
extern uint64 sys_fstat(void);
extern uint64 sys_chdir(void);
extern uint64 sys_dup(void);
extern uint64 sys_getpid(void);
extern uint64 sys_sbrk(void);
extern uint64 sys_pause(void);
extern uint64 sys_uptime(void);
extern uint64 sys_open(void);
extern uint64 sys_write(void);
extern uint64 sys_mknod(void);
extern uint64 sys_unlink(void);
extern uint64 sys_link(void);
extern uint64 sys_mkdir(void);
extern uint64 sys_close(void);
extern uint64 sys_sync(void);

// SmartOS system call handlers.
extern uint64 sys_getprocesscount(void);
extern uint64 sys_getprocinfo(void);
extern uint64 sys_getprocevent(void);
extern uint64 sys_setpriority(void);
extern uint64 sys_setschedpolicy(void);
extern uint64 sys_getschedstats(void);

// SmartOS mutex system call handlers.
extern uint64 sys_mutex_create(void);
extern uint64 sys_mutex_lock(void);
extern uint64 sys_mutex_unlock(void);
extern uint64 sys_mutex_destroy(void);


// SmartOS semaphore system call handlers.
extern uint64 sys_sem_create(void);
extern uint64 sys_sem_wait(void);
extern uint64 sys_sem_post(void);
extern uint64 sys_sem_destroy(void);

// SmartOS resource manager handlers.
extern uint64 sys_resource_create(void);
extern uint64 sys_resource_request(void);
extern uint64 sys_resource_release(void);
extern uint64 sys_resource_setmax(void);
extern uint64 sys_resource_setmode(void);
extern uint64 sys_resource_detect(void);
extern uint64 sys_resource_getstate(void);
extern uint64 sys_resource_safety(void);
extern uint64 sys_resource_getprocess(void);

// An array mapping syscall numbers from syscall.h
// to the function that handles the system call.
static uint64 (*syscalls[])(void) = {
  // clang-format off
  [SYS_fork]    = sys_fork,
  [SYS_exit]    = sys_exit,
  [SYS_wait]    = sys_wait,
  [SYS_pipe]    = sys_pipe,
  [SYS_read]    = sys_read,
  [SYS_kill]    = sys_kill,
  [SYS_exec]    = sys_exec,
  [SYS_fstat]   = sys_fstat,
  [SYS_chdir]   = sys_chdir,
  [SYS_dup]     = sys_dup,
  [SYS_getpid]  = sys_getpid,
  [SYS_sbrk]    = sys_sbrk,
  [SYS_pause]   = sys_pause,
  [SYS_uptime]  = sys_uptime,
  [SYS_open]    = sys_open,
  [SYS_write]   = sys_write,
  [SYS_mknod]   = sys_mknod,
  [SYS_unlink]  = sys_unlink,
  [SYS_link]    = sys_link,
  [SYS_mkdir]   = sys_mkdir,
  [SYS_close]   = sys_close,
  [SYS_sync]    = sys_sync,

  // SmartOS system calls.
  [SYS_getprocesscount] = sys_getprocesscount,
  [SYS_getprocinfo]     = sys_getprocinfo,
  [SYS_getprocevent]    = sys_getprocevent,
  [SYS_setpriority]     = sys_setpriority,
  [SYS_setschedpolicy]  = sys_setschedpolicy,
  [SYS_getschedstats]   = sys_getschedstats,

  // SmartOS mutex system calls.
  [SYS_mutex_create]  = sys_mutex_create,
  [SYS_mutex_lock]    = sys_mutex_lock,
  [SYS_mutex_unlock]  = sys_mutex_unlock,
  [SYS_mutex_destroy] = sys_mutex_destroy,
  // clang-format on

  // SmartOS semaphore system calls.
  [SYS_sem_create]  = sys_sem_create,
  [SYS_sem_wait]    = sys_sem_wait,
  [SYS_sem_post]    = sys_sem_post,
  [SYS_sem_destroy] = sys_sem_destroy,

  // SmartOS resource manager.
  [SYS_resource_create] = sys_resource_create,
  [SYS_resource_request] = sys_resource_request,
  [SYS_resource_release] = sys_resource_release,
  [SYS_resource_setmax] = sys_resource_setmax,
  [SYS_resource_setmode] = sys_resource_setmode,
  [SYS_resource_detect] = sys_resource_detect,
  [SYS_resource_getstate] = sys_resource_getstate,
  [SYS_resource_safety] = sys_resource_safety,
  [SYS_resource_getprocess] = sys_resource_getprocess,
};

void
syscall(void)
{
  int num;
  struct proc *p = myproc();

  num = p->trapframe->a7;

  if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
    p->trapframe->a0 = syscalls[num]();
  } else {
    printk("%d %s: unknown sys call %d\n", p->pid, p->name, num);
    p->trapframe->a0 = -1;
  }
}

