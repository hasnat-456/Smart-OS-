#ifndef SYNCDEMO_H
#define SYNCDEMO_H

#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define DEMO_QCAP 8

struct DemoQueue {
  int items[DEMO_QCAP];
  int head;
  int tail;
  int count;
};

static inline int
demo_read(char *path, void *data, int size)
{
  int fd = open(path, O_RDWR);
  if(fd < 0)
    return -1;

  int n = read(fd, data, size);
  close(fd);
  return n == size ? 0 : -1;
}

static inline int
demo_write(char *path, void *data, int size)
{
  int fd = open(path, O_CREATE | O_RDWR);
  if(fd < 0)
    return -1;

  int n = write(fd, data, size);
  close(fd);
  return n == size ? 0 : -1;
}

static inline int
demo_queue_put(struct DemoQueue *q, int value)
{
  if(q->count >= DEMO_QCAP)
    return -1;

  q->items[q->tail] = value;
  q->tail = (q->tail + 1) % DEMO_QCAP;
  q->count++;
  return 0;
}

static inline int
demo_queue_get(struct DemoQueue *q)
{
  if(q->count <= 0)
    return -1;

  int value = q->items[q->head];
  q->head = (q->head + 1) % DEMO_QCAP;
  q->count--;
  return value;
}

#endif
