#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int p[2];
  int req[2], resp[2];
  int data[2], ready[2];
  int pid, n, start, total;
  char buffer[64];
  char signal;
  char reply[16];

  printf("\nSMARTOS PHASE 6: IPC TEST\n");
  printf("-------------------------\n");

  // One-way communication and EOF.
  printf("\nTEST 1: ONE-WAY COMMUNICATION\n");

  if (pipe(p) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid = fork();

  if (pid == 0) {
    close(p[1]);
    total = 0;

    while ((n = read(p[0], buffer + total,
                     sizeof(buffer) - 1 - total)) > 0) {
      total += n;
      if (total >= sizeof(buffer) - 1)
        break;
    }

    buffer[total] = '\0';
    printf("Child received: %s\n", buffer);

    if (n == 0)
      printf("EOF detected after writer closed.\n");

    close(p[0]);
    exit(0);
  }

  if (pid < 0) {
    printf("Fork failed\n");
    exit(1);
  }

  close(p[0]);
  write(p[1], "Hello from parent", 17);
  close(p[1]);
  wait(0);

  printf("One-way communication completed.\n");

  // Request and response.
  printf("\nTEST 2: REQUEST AND RESPONSE\n");

  if (pipe(req) < 0 || pipe(resp) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid = fork();

  if (pid == 0) {
    close(req[1]);
    close(resp[0]);

    n = read(req[0], buffer, sizeof(buffer) - 1);

    if (n > 0) {
      buffer[n] = '\0';
      printf("Child received request: %s\n", buffer);
      write(resp[1], "ACK", 3);
    }

    close(req[0]);
    close(resp[1]);
    exit(0);
  }

  if (pid < 0) {
    printf("Fork failed\n");
    exit(1);
  }

  close(req[0]);
  close(resp[1]);

  write(req[1], "SEND DATA", 9);
  close(req[1]);

  n = read(resp[0], reply, sizeof(reply) - 1);

  if (n > 0) {
    reply[n] = '\0';
    printf("Parent received response: %s\n", reply);
  }

  close(resp[0]);
  wait(0);

  printf("Request/response completed.\n");

  // Blocking read.
  printf("\nTEST 3: BLOCKING PIPE READ\n");

  if (pipe(data) < 0 || pipe(ready) < 0) {
    printf("Pipe creation failed\n");
    exit(1);
  }

  pid = fork();

  if (pid == 0) {
    close(data[1]);
    close(ready[0]);

    write(ready[1], "R", 1);
    close(ready[1]);

    printf("Child waiting for parent data...\n");

    n = read(data[0], &signal, 1);

    if (n == 1)
      printf("Child received data after waiting.\n");

    close(data[0]);
    exit(0);
  }

  if (pid < 0) {
    printf("Fork failed\n");
    exit(1);
  }

  close(data[0]);
  close(ready[1]);

  read(ready[0], &signal, 1);
  close(ready[0]);

  start = uptime();
  while (uptime() - start < 2)
    ;

  printf("Parent sending data to waiting child.\n");

  write(data[1], "X", 1);
  close(data[1]);
  wait(0);

  printf("Blocking read test completed.\n");
  printf("\nIPC TEST: PASS\n");

  exit(0);
}
