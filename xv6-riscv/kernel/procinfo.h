
#ifndef PROCINFO_H
#define PROCINFO_H

// SmartOS: process lifecycle events.
enum procevent {
  EVENT_CREATED,
  EVENT_READY,
  EVENT_RUNNING,
  EVENT_SLEEPING,
  EVENT_EXITED
};

// Maximum number of lifecycle events stored per process.
#define MAX_PROC_EVENTS 16

// SmartOS: information about a process.
struct procinfo {
  int pid;
  int ppid;
  int state;
  char name[16];
};

// SmartOS: information about a process lifecycle event.
struct proceventinfo {
  int pid;
  int event;
};

#endif

