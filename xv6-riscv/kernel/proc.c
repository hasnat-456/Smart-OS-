
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "procinfo.h"
#include "defs.h"

struct cpu cpus[NCPU];

struct proc proc[NPROC];

// SmartOS: scheduler configuration.
struct spinlock sched_lock;
int sched_policy;

// SmartOS: scheduler statistics and logical timer clock.
static struct spinlock schedstats_lock;
static uint64 sched_clock;
static uint64 sched_dispatches;
static uint64 sched_context_switches;
static uint64 sched_timer_ticks;
static uint64 sched_completed_processes;
static uint64 sched_total_wait_ticks;
static uint64 sched_total_turnaround_ticks;

// SmartOS: record a process lifecycle event.
// The caller must already hold the process lock.
static void
record_event(struct proc *p, enum procevent event)
{
  int i;

  if (p->event_count < MAX_PROC_EVENTS) {
    p->events[p->event_count] = event;
    p->event_count++;
  } else {
    // Keep the first event (CREATED) permanently.
    for (i = 2; i < MAX_PROC_EVENTS; i++) {
      p->events[i - 1] = p->events[i];
    }

    p->events[MAX_PROC_EVENTS - 1] = event;
  }
}

// Return the current SmartOS logical scheduling clock.
static uint64
sched_clock_now(void)
{
  uint64 now;

  acquire(&schedstats_lock);
  now = sched_clock;
  release(&schedstats_lock);

  return now;
}

// Mark a process runnable and record when it became ready.
// The caller must hold p->lock.
static void
mark_ready(struct proc *p)
{
  p->state = RUNNABLE;
  p->ready_tick = sched_clock_now();
}

// Record one scheduler dispatch. The caller must hold p->lock.
static void
record_dispatch(struct proc *p)
{
  uint64 now = sched_clock_now();

  if (now >= p->ready_tick)
    p->waiting_ticks += now - p->ready_tick;

  p->ready_tick = now;

  if (p->first_run_tick == 0)
    p->first_run_tick = now;

  acquire(&schedstats_lock);
  sched_dispatches++;
  release(&schedstats_lock);
}

// Count one kernel context-switch transition.
static void
record_context_switch(void)
{
  acquire(&schedstats_lock);
  sched_context_switches++;
  release(&schedstats_lock);
}

// Called once for each timer interrupt handled by a CPU.
void
account_sched_tick(void)
{
  struct proc *p;

  acquire(&schedstats_lock);
  sched_clock++;
  sched_timer_ticks++;
  release(&schedstats_lock);

  p = myproc();
  if (p != 0) {
    acquire(&p->lock);
    if (p->state == RUNNING)
      p->running_ticks++;
    release(&p->lock);
  }
}

// Copy a consistent snapshot of system-wide scheduling statistics.
int
getschedstats(uint64 addr)
{
  struct schedstats stats;

  acquire(&sched_lock);
  stats.policy = sched_policy;
  release(&sched_lock);

  acquire(&schedstats_lock);
  stats.dispatches = sched_dispatches;
  stats.context_switches = sched_context_switches;
  stats.timer_ticks = sched_timer_ticks;
  stats.completed_processes = sched_completed_processes;
  stats.total_wait_ticks = sched_total_wait_ticks;
  stats.total_turnaround_ticks = sched_total_turnaround_ticks;
  release(&schedstats_lock);

  if (either_copyout(1, addr, &stats, sizeof(stats)) < 0)
    return -1;

  return 0;
}

struct proc *initproc;

int nextpid = 1;
struct spinlock pid_lock;

extern void forkret(void);
static void freeproc(struct proc *p);

extern char trampoline[];

// Helps ensure that wakeups of wait()ing parents are not lost.
struct spinlock wait_lock;

// Allocate a page for each process's kernel stack.
void
proc_mapstacks(pagetable_t kpgtbl)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    char *pa = kalloc();

    if (pa == 0)
      panic("kalloc");

    uint64 va = KSTACK((int)(p - proc));
    kvmmap(kpgtbl, va, (uint64)pa, PGSIZE, PTE_R | PTE_W);
  }
}

// Initialize the proc table.
void
procinit(void)
{
  struct proc *p;

  initlock(&pid_lock, "nextpid");
  initlock(&wait_lock, "wait_lock");

  // SmartOS: initialize scheduler configuration.
  initlock(&sched_lock, "sched_lock");
  initlock(&schedstats_lock, "schedstats_lock");
  sched_policy = SCHED_PRIORITY;

  for (p = proc; p < &proc[NPROC]; p++) {
    initlock(&p->lock, "proc");
    p->state = UNUSED;
    p->kstack = KSTACK((int)(p - proc));
  }
}

// Must be called with interrupts disabled.
int
cpuid()
{
  int id = r_tp();
  return id;
}

// Return this CPU's cpu struct.
struct cpu *
mycpu(void)
{
  int id = cpuid();
  struct cpu *c = &cpus[id];
  return c;
}

// Return the current struct proc.
struct proc *
myproc(void)
{
  push_off();
  struct cpu *c = mycpu();
  struct proc *p = c->proc;
  pop_off();
  return p;
}

int
allocpid()
{
  int pid;

  acquire(&pid_lock);
  pid = nextpid;
  nextpid = nextpid + 1;
  release(&pid_lock);

  return pid;
}

// Allocate and initialize a process.
static struct proc *
allocproc(void)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    if (p->state == UNUSED) {
      goto found;
    } else {
      release(&p->lock);
    }
  }

  return 0;

found:
  p->pid = allocpid();
  p->state = USED;

  // SmartOS: initialize CPU scheduling priority.
  p->priority = 5;

  // SmartOS: initialize process lifecycle history.
  p->event_count = 0;

  // SmartOS: initialize scheduling measurements.
  p->created_tick = sched_clock_now();
  p->ready_tick = p->created_tick;
  p->first_run_tick = 0;
  p->waiting_ticks = 0;
  p->running_ticks = 0;
  p->finish_tick = 0;

  // Allocate a trapframe page.
  if ((p->trapframe = (struct trapframe *)kalloc()) == 0) {
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // Create an empty user page table.
  p->pagetable = proc_pagetable(p);

  if (p->pagetable == 0) {
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // Set up new context to start executing at forkret.
  memset(&p->context, 0, sizeof(p->context));
  p->context.ra = (uint64)forkret;
  p->context.sp = p->kstack + PGSIZE;

  return p;
}

// Free a proc structure and the data hanging from it.
// p->lock must be held.
static void
freeproc(struct proc *p)
{
  if (p->trapframe)
    kfree((void *)p->trapframe);

  p->trapframe = 0;

  if (p->pagetable)
    proc_freepagetable(p->pagetable, p->sz);

  p->pagetable = 0;
  p->sz = 0;
  p->pid = 0;
  p->priority = 0;
  p->event_count = 0;
  p->created_tick = 0;
  p->ready_tick = 0;
  p->first_run_tick = 0;
  p->waiting_ticks = 0;
  p->running_ticks = 0;
  p->finish_tick = 0;
  p->name[0] = 0;
  p->chan = 0;
  p->killed = 0;
  p->xstate = 0;
  p->state = UNUSED;
}

// Create a user page table for a given process.
pagetable_t
proc_pagetable(struct proc *p)
{
  pagetable_t pagetable;

  pagetable = uvmcreate();

  if (pagetable == 0)
    return 0;

  if (mappages(pagetable, TRAMPOLINE, PGSIZE,
               (uint64)trampoline, PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }

  if (mappages(pagetable, TRAPFRAME, PGSIZE,
               (uint64)(p->trapframe), PTE_R | PTE_W) < 0) {
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }

  return pagetable;
}

// Free a process's page table.
void
proc_freepagetable(pagetable_t pagetable, uint64 sz)
{
  uvmunmap(pagetable, TRAMPOLINE, 1, 0);
  uvmunmap(pagetable, TRAPFRAME, 1, 0);
  uvmfree(pagetable, sz);
}

// Set up first user process.
void
userinit(void)
{
  struct proc *p;

  p = allocproc();
  initproc = p;

  p->cwd = namei("/");

  // SmartOS: record process creation.
  record_event(p, EVENT_CREATED);

  mark_ready(p);

  // SmartOS: record that the process is ready.
  record_event(p, EVENT_READY);

  release(&p->lock);
}

// Grow or shrink user memory by n bytes.
int
growproc(int n)
{
  uint64 sz;
  struct proc *p = myproc();

  sz = p->sz;

  if (n > 0) {
    if (sz + n > TRAPFRAME) {
      return -1;
    }

    if ((sz = uvmalloc(p->pagetable, sz, sz + n, PTE_W)) == 0) {
      return -1;
    }
  } else if (n < 0) {
    sz = uvmdealloc(p->pagetable, sz, sz + n);
  }

  p->sz = sz;
  return 0;
}

// SmartOS: change the scheduling priority of a process.
int
setpriority(int pid, int priority)
{
  struct proc *p;

  // Validate the priority range.
  if (priority < 0 || priority > 10)
    return -1;

  // Find the process using its PID.
  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    if (p->state != UNUSED && p->pid == pid) {
      p->priority = priority;
      release(&p->lock);
      return 0;
    }

    release(&p->lock);
  }

  // Process with the given PID was not found.
  return -1;
}

// SmartOS: change the active CPU scheduling policy.
int
setschedpolicy(int policy)
{
  // Accept only the supported scheduling policies.
  if (policy != SCHED_BASELINE &&
      policy != SCHED_PRIORITY)
    return -1;

  // Update the policy safely.
  acquire(&sched_lock);
  sched_policy = policy;
  release(&sched_lock);

  return 0;
}

// Create a new process, copying the parent.
int
kfork(void)
{
  int i, pid;
  struct proc *np;
  struct proc *p = myproc();

  if ((np = allocproc()) == 0) {
    return -1;
  }

  if (uvmcopy(p->pagetable, np->pagetable, p->sz) < 0) {
    freeproc(np);
    release(&np->lock);
    return -1;
  }

  np->sz = p->sz;

  *(np->trapframe) = *(p->trapframe);
  np->trapframe->a0 = 0;

  for (i = 0; i < NOFILE; i++) {
    if (p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);
  }

  np->cwd = idup(p->cwd);

  safestrcpy(np->name, p->name, sizeof(p->name));

  pid = np->pid;

  release(&np->lock);

  acquire(&wait_lock);
  np->parent = p;
  release(&wait_lock);

  acquire(&np->lock);

  // SmartOS: record child process creation.
  record_event(np, EVENT_CREATED);

  mark_ready(np);

  // SmartOS: record that the child is ready.
  record_event(np, EVENT_READY);

  release(&np->lock);

  return pid;
}

// Pass p's abandoned children to init.
void
reparent(struct proc *p)
{
  struct proc *pp;

  for (pp = proc; pp < &proc[NPROC]; pp++) {
    if (pp->parent == p) {
      pp->parent = initproc;
      wakeup(initproc);
    }
  }
}

// Exit the current process. Does not return.
void
kexit(int status)
{
  struct proc *p = myproc();

  if (p == initproc)
    panic("init exiting");

  for (int fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd]) {
      struct file *f = p->ofile[fd];
      fileclose(f);
      p->ofile[fd] = 0;
    }
  }

  begin_op();
  iput(p->cwd);
  end_op();
  p->cwd = 0;

  // SmartOS: release synchronization and resource allocations.
  mutex_release_process(p);
  resource_release_process(p);

  acquire(&wait_lock);

  reparent(p);
  wakeup(p->parent);

  acquire(&p->lock);

  p->xstate = status;

  // SmartOS: finalize this process's scheduling measurements.
  p->finish_tick = sched_clock_now();

  acquire(&schedstats_lock);
  sched_completed_processes++;
  sched_total_wait_ticks += p->waiting_ticks;
  if (p->finish_tick >= p->created_tick)
    sched_total_turnaround_ticks += p->finish_tick - p->created_tick;
  release(&schedstats_lock);

  // SmartOS: record process exit.
  record_event(p, EVENT_EXITED);

  p->state = ZOMBIE;

  release(&wait_lock);

  sched();

  panic("zombie exit");
}

// Wait for a child process to exit and return its pid.
int
kwait(uint64 addr)
{
  struct proc *pp;
  int havekids, pid;
  struct proc *p = myproc();

  acquire(&wait_lock);

  for (;;) {
    havekids = 0;

    for (pp = proc; pp < &proc[NPROC]; pp++) {
      if (pp->parent == p) {
        acquire(&pp->lock);

        havekids = 1;

        if (pp->state == ZOMBIE) {
          pid = pp->pid;

          if (addr != 0 &&
              copyout(p->pagetable, p->sz, addr,
                      (char *)&pp->xstate,
                      sizeof(pp->xstate)) < 0) {
            release(&pp->lock);
            release(&wait_lock);
            return -1;
          }

          pp->parent = 0;
          freeproc(pp);

          release(&pp->lock);
          release(&wait_lock);

          return pid;
        }

        release(&pp->lock);
      }
    }

    if (!havekids || killed(p)) {
      release(&wait_lock);
      return -1;
    }

    sleep(p, &wait_lock);
  }
}

// Per-CPU process scheduler.
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  // Shared position for round-robin selection.
  // Access is protected by sched_lock.
  static int last_index = NPROC - 1;

  c->proc = 0;

  for (;;) {
    intr_on();
    intr_off();

    int found = 0;
    int policy;

    // Read the current scheduling policy safely.
    acquire(&sched_lock);
    policy = sched_policy;

    // Original xv6 scheduler: baseline policy.
    if (policy == SCHED_BASELINE) {
      release(&sched_lock);

      for (p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);

        if (p->state == RUNNABLE) {
          p->state = RUNNING;
          record_dispatch(p);

          // SmartOS: record when a process starts running.
          record_event(p, EVENT_RUNNING);

          c->proc = p;

          record_context_switch();
          swtch(&c->context, &p->context);
          record_context_switch();

          mycpu()->intena = 0;
          c->proc = 0;
          found = 1;
        }

        release(&p->lock);
      }
    }

    // SmartOS: priority-based round-robin scheduling.
    else {
      int best_index = -1;
      int best_priority = -1;
      int index;
      int offset;

      // Find the highest-priority runnable process.
      // Start after the previously selected process.
      for (offset = 1; offset <= NPROC; offset++) {
        index = (last_index + offset) % NPROC;
        p = &proc[index];

        acquire(&p->lock);

        if (p->state == RUNNABLE &&
            p->priority > best_priority) {
          best_priority = p->priority;
          best_index = index;
        }

        release(&p->lock);
      }

      // Run the selected process.
      if (best_index >= 0) {
        p = &proc[best_index];

        acquire(&p->lock);

        // Check that the process is still runnable.
        if (p->state == RUNNABLE) {
          p->state = RUNNING;
          record_dispatch(p);

          // SmartOS: record when a process starts running.
          record_event(p, EVENT_RUNNING);

          c->proc = p;

          // Update the round-robin position.
          last_index = best_index;

          // Release scheduler lock while the process runs.
          release(&sched_lock);

          record_context_switch();
          swtch(&c->context, &p->context);
          record_context_switch();

          mycpu()->intena = 0;
          c->proc = 0;
          found = 1;

          // SmartOS: release process lock after returning
          // from the process context to the scheduler.
          release(&p->lock);

        } else {
          release(&p->lock);
          release(&sched_lock);
        }
      } else {
        release(&sched_lock);
      }
    }

    if (found == 0) {
      asm volatile("wfi");
    }
  }
}

// Switch to scheduler.
void
sched(void)
{
  int intena;
  struct proc *p = myproc();

  if (!holding(&p->lock))
    panic("sched p->lock");

  if (mycpu()->noff != 1)
    panic("sched locks");

  if (p->state == RUNNING)
    panic("sched RUNNING");

  if (intr_get())
    panic("sched interruptible");

  intena = mycpu()->intena;

  swtch(&p->context, &mycpu()->context);

  mycpu()->intena = intena;
}

// Give up the CPU for one scheduling round.
void
yield(void)
{
  struct proc *p = myproc();

  acquire(&p->lock);

  mark_ready(p);

  // SmartOS: record that the process is ready again.
  record_event(p, EVENT_READY);

  sched();

  release(&p->lock);
}

// A fork child's very first scheduling by scheduler().
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  release(&p->lock);

  if (first) {
    first = 0;
    fsinit(ROOTDEV);

    p->trapframe->a0 =
      kexec("/init", (char *[]){"/init", 0});

    if (p->trapframe->a0 == -1) {
      panic("exec");
    }
  }

  prepare_return();

  uint64 satp = MAKE_SATP(p->pagetable);
  uint64 trampoline_userret = TRAMPOLINE + (userret - trampoline);

  ((void (*)(uint64))trampoline_userret)(satp);
}

// Atomically release lk and sleep on chan.
void
sleep(void *chan, struct spinlock *lk)
{
  struct proc *p = myproc();

  if (chan == 0)
    panic("sleep: zero chan");

  if (lk == 0)
    panic("sleep: zero lock");

  if (lk == &p->lock)
    panic("sleep: p->lock");

  acquire(&p->lock);

  // Release the condition lock only after acquiring p->lock.
  release(lk);

  p->chan = chan;
  p->state = SLEEPING;

  // SmartOS: record sleeping event.
  record_event(p, EVENT_SLEEPING);

  sched();

  // Process has been woken up and is running again.
  p->chan = 0;

  release(&p->lock);

  // Reacquire the original condition lock.
  acquire(lk);
}

// Wake up all processes sleeping on channel chan.
void
wakeup(void *chan)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    if (p->chan == chan) {
      p->chan = 0;

      if (p->state == SLEEPING) {
        mark_ready(p);

        // SmartOS: record that the process is ready again.
        record_event(p, EVENT_READY);
      }
    }

    release(&p->lock);
  }
}

// Kill the process with the given pid.
int
kkill(int pid)
{
  struct proc *p;

  if (pid == 0)
    return -1;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    if (p->pid == pid) {
      if (p->state == ZOMBIE || p->state == UNUSED) {
        release(&p->lock);
        return -1;
      }

      if (!p->killed) {
        p->killed = 1;
        record_event(p, EVENT_KILL_REQUESTED);
      }

      if (p->state == SLEEPING) {
        mark_ready(p);
        record_event(p, EVENT_READY);
      }

      release(&p->lock);
      return 0;
    }

    release(&p->lock);
  }

  return -1;
}

void
setkilled(struct proc *p)
{
  acquire(&p->lock);
  p->killed = 1;
  release(&p->lock);
}

int
killed(struct proc *p)
{
  int k;

  acquire(&p->lock);
  k = p->killed;
  release(&p->lock);

  return k;
}

// Copy to either a user address, or kernel address.
int
either_copyout(int user_dst, uint64 dst, void *src, uint64 len)
{
  struct proc *p = myproc();

  if (user_dst) {
    return copyout(p->pagetable, p->sz, dst, src, len);
  } else {
    memmove((char *)dst, src, len);
    return 0;
  }
}

// Copy from either a user address, or kernel address.
int
either_copyin(void *dst, int user_src, uint64 src, uint64 len)
{
  struct proc *p = myproc();

  if (user_src) {
    return copyin(p->pagetable, p->sz, (char *)dst, src, len);
  } else {
    memmove(dst, (char *)src, len);
    return 0;
  }
}

// Print a process listing to console.
void
procdump(void)
{
  static char *states[] = {
    [UNUSED]    = "unused",
    [USED]      = "used",
    [SLEEPING]  = "sleep ",
    [RUNNABLE]  = "runble",
    [RUNNING]   = "run   ",
    [ZOMBIE]    = "zombie"
  };

  struct proc *p;
  char *state;

  printk("\n");

  for (p = proc; p < &proc[NPROC]; p++) {
    if (p->state == UNUSED)
      continue;

    if (p->state >= 0 && p->state < NELEM(states) &&
        states[p->state]) {
      state = states[p->state];
    } else {
      state = "???";
    }

    printk("%d %s %s", p->pid, state, p->name);
    printk("\n");
  }
}

// SmartOS: return the number of allocated process entries.
int
getprocesscount(void)
{
  struct proc *p;
  int count = 0;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    if (p->state != UNUSED) {
      count++;
    }

    release(&p->lock);
  }

  return count;
}

// SmartOS: return information about a process-table entry.
int
getprocinfo(int index, uint64 addr)
{
  struct proc *p;
  struct procinfo info;

  if (index < 0 || index >= NPROC) {
    return -1;
  }

  p = &proc[index];

  acquire(&wait_lock);
  acquire(&p->lock);

  if (p->state == UNUSED) {
    release(&p->lock);
    release(&wait_lock);
    return 0;
  }

  info.pid = p->pid;

  if (p->parent != 0) {
    info.ppid = p->parent->pid;
  } else {
    info.ppid = 0;
  }

  info.state = p->state;

  // SmartOS: include process scheduling priority.
  info.priority = p->priority;

  safestrcpy(info.name, p->name, sizeof(info.name));

  {
    uint64 now = sched_clock_now();

    info.waiting_ticks = p->waiting_ticks;
    if (p->state == RUNNABLE && now >= p->ready_tick)
      info.waiting_ticks += now - p->ready_tick;

    info.running_ticks = p->running_ticks;

    if (p->state == ZOMBIE) {
      info.turnaround_ticks = p->finish_tick - p->created_tick;
    } else {
      info.turnaround_ticks = now >= p->created_tick
                                ? now - p->created_tick : 0;
    }
  }

  release(&p->lock);
  release(&wait_lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0) {
    return -1;
  }

  return 1;
}

// SmartOS: retrieve one lifecycle event from a process.
int
getprocevent(int index, int event_index, uint64 addr)
{
  struct proc *p;
  struct proceventinfo info;

  if (index < 0 || index >= NPROC) {
    return -1;
  }

  if (event_index < 0 || event_index >= MAX_PROC_EVENTS) {
    return -1;
  }

  p = &proc[index];

  acquire(&p->lock);

  if (p->state == UNUSED || event_index >= p->event_count) {
    release(&p->lock);
    return 0;
  }

  info.pid = p->pid;
  info.event = p->events[event_index];

  release(&p->lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0) {
    return -1;
  }

  return 1;
}

