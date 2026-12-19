// SmartOS: resource allocation, deadlock detection,
// resource ordering prevention, and Banker's algorithm.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "resourceinfo.h"

struct resource_type {
  int used;
  int total;
  int available;
};

struct resource_process {
  int used;
  int pid;
  int allocation[NRESOURCE];
  int maximum[NRESOURCE];
  int request[NRESOURCE];
};

static struct resource_type resources[NRESOURCE];
static struct resource_process processes[NPROC];
static struct spinlock resource_lock;
static int resource_mode;
static int resource_changed;

// Caller must hold resource_lock.
static struct resource_process *
find_process(int pid, int create)
{
  int free_slot = -1;

  for (int i = 0; i < NPROC; i++) {
    if (processes[i].used && processes[i].pid == pid)
      return &processes[i];

    if (!processes[i].used && free_slot < 0)
      free_slot = i;
  }

  if (!create || free_slot < 0)
    return 0;

  struct resource_process *p = &processes[free_slot];
  memset(p, 0, sizeof(*p));
  p->used = 1;
  p->pid = pid;
  return p;
}

// Check whether the current allocation state is safe.
// If sequence is not null, save the PIDs in a safe completion order.
// Caller must hold resource_lock.
static int
is_safe(int *sequence, int *sequence_count)
{
  int work[NRESOURCE];
  int finish[NPROC];
  int count = 0;

  for (int r = 0; r < NRESOURCE; r++)
    work[r] = resources[r].available;

  for (int p = 0; p < NPROC; p++)
    finish[p] = !processes[p].used;

  for (int pass = 0; pass < NPROC; pass++) {
    int progress = 0;

    for (int p = 0; p < NPROC; p++) {
      if (finish[p])
        continue;

      int possible = 1;

      for (int r = 0; r < NRESOURCE; r++) {
        int need = processes[p].maximum[r] -
                   processes[p].allocation[r];

        if (need < 0 || need > work[r]) {
          possible = 0;
          break;
        }
      }

      if (possible) {
        for (int r = 0; r < NRESOURCE; r++)
          work[r] += processes[p].allocation[r];

        finish[p] = 1;

        if (sequence)
          sequence[count] = processes[p].pid;

        count++;
        progress = 1;
      }
    }

    if (!progress)
      break;
  }

  for (int p = 0; p < NPROC; p++) {
    if (!finish[p]) {
      if (sequence_count)
        *sequence_count = 0;
      return 0;
    }
  }

  if (sequence_count)
    *sequence_count = count;

  return 1;
}

void
resourceinit(void)
{
  initlock(&resource_lock, "resource");

  memset(resources, 0, sizeof(resources));
  memset(processes, 0, sizeof(processes));

  resource_mode = RESOURCE_NORMAL;
  resource_changed = 0;
}

// Create a resource type. The returned ID is its table index.
int
resource_create(int total)
{
  if (total <= 0)
    return -1;

  acquire(&resource_lock);

  for (int i = 0; i < NRESOURCE; i++) {
    if (!resources[i].used) {
      resources[i].used = 1;
      resources[i].total = total;
      resources[i].available = total;

      release(&resource_lock);
      return i;
    }
  }

  release(&resource_lock);
  return -1;
}

// Set this process's maximum claim for a resource.
int
resource_setmax(int id, int maximum)
{
  struct resource_process *p;

  if (id < 0 || id >= NRESOURCE || maximum < 0)
    return -1;

  acquire(&resource_lock);

  if (!resources[id].used || maximum > resources[id].total) {
    release(&resource_lock);
    return -1;
  }

  p = find_process(myproc()->pid, 1);

  if (p == 0 || maximum < p->allocation[id]) {
    release(&resource_lock);
    return -1;
  }

  p->maximum[id] = maximum;

  release(&resource_lock);
  return 0;
}

// Change resource-management mode.
int
resource_setmode(int mode)
{
  if (mode < RESOURCE_NORMAL || mode > RESOURCE_AVOIDANCE)
    return -1;

  acquire(&resource_lock);
  resource_mode = mode;
  wakeup(&resource_changed);
  release(&resource_lock);

  return 0;
}

// Request resource instances. Normal mode can block.
// Prevention mode enforces increasing resource-ID order.
// Avoidance mode uses Banker's safety check and rejects unsafe requests.
int
resource_request(int id, int units)
{
  struct proc *current = myproc();
  struct resource_process *p;

  if (id < 0 || id >= NRESOURCE || units <= 0)
    return -1;

  acquire(&resource_lock);

  if (!resources[id].used) {
    release(&resource_lock);
    return -1;
  }

  p = find_process(current->pid, 1);

  if (p == 0) {
    release(&resource_lock);
    return -1;
  }

  if (resource_mode == RESOURCE_PREVENTION) {
    for (int r = id + 1; r < NRESOURCE; r++) {
      if (p->allocation[r] > 0) {
        release(&resource_lock);
        return -1;
      }
    }
  }

  if (resource_mode == RESOURCE_AVOIDANCE) {
    if (p->maximum[id] == 0 ||
        units > p->maximum[id] - p->allocation[id] ||
        units > resources[id].available) {
      release(&resource_lock);
      return -1;
    }

    resources[id].available -= units;
    p->allocation[id] += units;

    if (!is_safe(0, 0)) {
      resources[id].available += units;
      p->allocation[id] -= units;
      release(&resource_lock);
      return -1;
    }

    release(&resource_lock);
    return 0;
  }

  if (units > resources[id].total ||
      units > resources[id].total - p->allocation[id]) {
    release(&resource_lock);
    return -1;
  }

  p->request[id] = units;

  while (resources[id].available < units) {
    if (killed(current)) {
      p->request[id] = 0;
      release(&resource_lock);
      return -1;
    }

    sleep(&resource_changed, &resource_lock);

    if (resource_mode == RESOURCE_PREVENTION) {
      for (int r = id + 1; r < NRESOURCE; r++) {
        if (p->allocation[r] > 0) {
          p->request[id] = 0;
          release(&resource_lock);
          return -1;
        }
      }
    }

    if (resource_mode == RESOURCE_AVOIDANCE) {
      p->request[id] = 0;
      release(&resource_lock);
      return -1;
    }
  }

  if (killed(current)) {
    p->request[id] = 0;
    release(&resource_lock);
    return -1;
  }

  resources[id].available -= units;
  p->allocation[id] += units;
  p->request[id] = 0;

  release(&resource_lock);
  return 0;
}

// Release resource instances held by the current process.
int
resource_release(int id, int units)
{
  struct resource_process *p;

  if (id < 0 || id >= NRESOURCE || units <= 0)
    return -1;

  acquire(&resource_lock);

  p = find_process(myproc()->pid, 0);

  if (p == 0 || !resources[id].used ||
      units > p->allocation[id]) {
    release(&resource_lock);
    return -1;
  }

  p->allocation[id] -= units;
  resources[id].available += units;

  wakeup(&resource_changed);

  release(&resource_lock);
  return 0;
}

// Detect deadlocked processes using Available, Allocation, and Request.
int
resource_detect(uint64 addr)
{
  struct deadlock_info info;
  int work[NRESOURCE];
  int finish[NPROC];

  memset(&info, 0, sizeof(info));

  acquire(&resource_lock);

  for (int r = 0; r < NRESOURCE; r++) {
    work[r] = resources[r].available;
    info.available[r] = resources[r].available;
    info.total[r] = resources[r].total;
  }

  for (int p = 0; p < NPROC; p++) {
    int has_allocation = 0;

    finish[p] = !processes[p].used;

    if (!processes[p].used)
      continue;

    for (int r = 0; r < NRESOURCE; r++) {
      if (processes[p].allocation[r] > 0)
        has_allocation = 1;
    }

    if (!has_allocation)
      finish[p] = 1;
  }

  for (int pass = 0; pass < NPROC; pass++) {
    int progress = 0;

    for (int p = 0; p < NPROC; p++) {
      if (finish[p])
        continue;

      int possible = 1;

      for (int r = 0; r < NRESOURCE; r++) {
        if (processes[p].request[r] > work[r]) {
          possible = 0;
          break;
        }
      }

      if (possible) {
        for (int r = 0; r < NRESOURCE; r++)
          work[r] += processes[p].allocation[r];

        finish[p] = 1;
        progress = 1;
      }
    }

    if (!progress)
      break;
  }

  for (int p = 0; p < NPROC; p++) {
    if (processes[p].used && !finish[p])
      info.pids[info.count++] = processes[p].pid;
  }

  release(&resource_lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0)
    return -1;

  return info.count;
}

// Return resource information for the calling process.
int
resource_getstate(uint64 addr)
{
  struct resource_state info;
  struct resource_process *p;

  memset(&info, 0, sizeof(info));

  acquire(&resource_lock);

  info.pid = myproc()->pid;
  info.mode = resource_mode;

  p = find_process(info.pid, 0);

  for (int r = 0; r < NRESOURCE; r++) {
    if (!resources[r].used)
      continue;

    info.resource_count++;
    info.total[r] = resources[r].total;
    info.available[r] = resources[r].available;

    if (p != 0) {
      info.allocation[r] = p->allocation[r];
      info.maximum[r] = p->maximum[r];
      info.request[r] = p->request[r];
      info.need[r] = p->maximum[r] - p->allocation[r];
    }
  }

  release(&resource_lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0)
    return -1;

  return 0;
}

// Return the Banker's safety result and safe sequence.
int
resource_safety(uint64 addr)
{
  struct banker_safety_info info;

  memset(&info, 0, sizeof(info));

  acquire(&resource_lock);
  info.safe = is_safe(info.sequence, &info.count);
  release(&resource_lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0)
    return -1;

  return 0;
}

// Return the resource information for one process-table slot.
// An unused slot is returned with pid == 0.
int
resource_getprocess(int slot, uint64 addr)
{
  struct resource_process_state info;

  if (slot < 0 || slot >= NPROC)
    return -1;

  memset(&info, 0, sizeof(info));

  acquire(&resource_lock);

  if (processes[slot].used) {
    info.pid = processes[slot].pid;

    for (int r = 0; r < NRESOURCE; r++) {
      info.allocation[r] = processes[slot].allocation[r];
      info.maximum[r] = processes[slot].maximum[r];
      info.need[r] = processes[slot].maximum[r] -
                     processes[slot].allocation[r];
      info.request[r] = processes[slot].request[r];
    }
  }

  release(&resource_lock);

  if (either_copyout(1, addr, &info, sizeof(info)) < 0)
    return -1;

  return 0;
}

// Return every resource held by an exiting process.
void
resource_release_process(struct proc *procptr)
{
  struct resource_process *p;

  acquire(&resource_lock);

  p = find_process(procptr->pid, 0);

  if (p != 0) {
    for (int r = 0; r < NRESOURCE; r++) {
      resources[r].available += p->allocation[r];
    }

    memset(p, 0, sizeof(*p));
    wakeup(&resource_changed);
  }

  release(&resource_lock);
}
