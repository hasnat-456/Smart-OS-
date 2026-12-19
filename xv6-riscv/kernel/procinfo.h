#ifndef PROCINFO_H
#define PROCINFO_H

#include "types.h"

// SmartOS: process lifecycle events.
enum procevent {
  EVENT_CREATED,
  EVENT_READY,
  EVENT_RUNNING,
  EVENT_SLEEPING,
  EVENT_EXITED,
  EVENT_KILL_REQUESTED
};

#define MAX_PROC_EVENTS 16

// SmartOS scheduler policies.
#define SCHED_BASELINE 0
#define SCHED_PRIORITY 1

// System-wide scheduling statistics.
struct schedstats {
  int policy;
  uint64 dispatches;
  uint64 context_switches;
  uint64 timer_ticks;
  uint64 completed_processes;
  uint64 total_wait_ticks;
  uint64 total_turnaround_ticks;
};

// Information about a process-table entry.
struct procinfo {
  int pid;
  int ppid;
  int state;
  int priority;
  char name[16];
  uint64 waiting_ticks;
  uint64 running_ticks;
  uint64 turnaround_ticks;
};

// Information about one process lifecycle event.
struct proceventinfo {
  int pid;
  int event;
};

#endif
