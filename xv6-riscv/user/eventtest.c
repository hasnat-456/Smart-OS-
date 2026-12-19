#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "kernel/resourceinfo.h"
#include "user/user.h"

int
has_event(int slot, int wanted)
{
  int j;
  struct proceventinfo info;

  for (j = 0; j < MAX_PROC_EVENTS; j++) {
    if (getprocevent(slot, j, &info) == 1) {
      if (info.event == wanted)
        return 1;
    } else {
      break;
    }
  }

  return 0;
}

int
main(void)
{
  int rid;
  int ready[2];
  int pid;
  int slot = -1;
  int i;
  int start;
  int exited = 0;
  int status;
  char signal;

  struct procinfo pinfo;
  struct proceventinfo einfo;

  printf("\nSMARTOS PHASE 6: EVENT TEST\n");
  printf("---------------------------\n");

  rid = resource_create(1);

  if (rid < 0) {
    printf("Resource creation failed\n");
    exit(1);
  }

  resource_setmode(RESOURCE_NORMAL);

  if (pipe(ready) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid = fork();

  if (pid == 0) {
    close(ready[0]);

    if (resource_request(rid, 1) < 0)
      exit(1);

    write(ready[1], "R", 1);
    close(ready[1]);

    while (1)
      ;
  }

  if (pid < 0) {
    printf("Fork failed\n");
    exit(1);
  }

  close(ready[1]);

  if (read(ready[0], &signal, 1) != 1) {
    printf("Child resource acquisition failed\n");
    kill(pid);
    wait(0);
    close(ready[0]);
    exit(1);
  }

  close(ready[0]);

  printf("Child PID: %d\n", pid);
  printf("Child acquired one resource.\n");

  for (i = 0; i < NPROC; i++) {
    if (getprocinfo(i, &pinfo) == 1 && pinfo.pid == pid) {
      slot = i;
      break;
    }
  }

  if (slot < 0) {
    printf("Could not find child process.\n");
    kill(pid);
    wait(0);
    exit(1);
  }

  printf("\nRequesting child termination...\n");

  if (kill(pid) < 0) {
    printf("Termination request failed.\n");
    wait(0);
    exit(1);
  }

  printf("Termination request recorded.\n");

  start = uptime();

  while (uptime() - start < 100) {
    if (has_event(slot, EVENT_EXITED)) {
      exited = 1;
      break;
    }
  }

  if (!exited) {
    printf("Child did not exit within the test limit.\n");
    wait(0);
    exit(1);
  }

  printf("\nChild lifecycle events:\n");

  for (i = 0; i < MAX_PROC_EVENTS; i++) {
    if (getprocevent(slot, i, &einfo) == 1) {
      if (einfo.event == EVENT_CREATED)
        printf("CREATED\n");
      else if (einfo.event == EVENT_READY)
        printf("READY\n");
      else if (einfo.event == EVENT_RUNNING)
        printf("RUNNING\n");
      else if (einfo.event == EVENT_SLEEPING)
        printf("SLEEPING\n");
      else if (einfo.event == EVENT_KILL_REQUESTED)
        printf("KILL_REQUESTED\n");
      else if (einfo.event == EVENT_EXITED)
        printf("EXITED\n");
    } else {
      break;
    }
  }

  printf("\nChecking resource cleanup...\n");

  if (resource_request(rid, 1) < 0) {
    printf("Resource was not released.\n");
    wait(0);
    exit(1);
  }

  printf("Resource successfully released by child.\n");

  resource_release(rid, 1);

  status = 0;
  wait(&status);

  printf("\nEVENT AND TERMINATION TEST: PASS\n");

  exit(0);
}
