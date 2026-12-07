
#include "types.h"
#include "param.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define MQ_COUNT    4
#define MQ_CAPACITY 8
#define MQ_MSG_SIZE 64

struct mq_message {
  int len;
  char data[MQ_MSG_SIZE];
};

struct message_queue {
  struct spinlock lock;
  int active;
  int closed;
  int head;
  int tail;
  int count;
  struct mq_message messages[MQ_CAPACITY];
};

static struct message_queue queues[MQ_COUNT];

void
mqueueinit(void)
{
  for (int i = 0; i < MQ_COUNT; i++) {
    initlock(&queues[i].lock, "message_queue");
    queues[i].active = 0;
    queues[i].closed = 0;
    queues[i].head = 0;
    queues[i].tail = 0;
    queues[i].count = 0;
  }
}

int
mq_create(void)
{
  for (int i = 0; i < MQ_COUNT; i++) {
    struct message_queue *q = &queues[i];

    acquire(&q->lock);
    if (!q->active) {
      q->active = 1;
      q->closed = 0;
      q->head = 0;
      q->tail = 0;
      q->count = 0;
      release(&q->lock);
      return i + 1;
    }
    release(&q->lock);
  }

  return -1;
}

int
mq_send(int id, char *data, int len)
{
  if (id < 1 || id > MQ_COUNT || len < 1 || len > MQ_MSG_SIZE)
    return -1;

  struct message_queue *q = &queues[id - 1];

  acquire(&q->lock);

  if (!q->active || q->closed || q->count == MQ_CAPACITY) {
    release(&q->lock);
    return -1;
  }

  struct mq_message *m = &q->messages[q->tail];
  m->len = len;

  for (int i = 0; i < len; i++)
    m->data[i] = data[i];

  q->tail = (q->tail + 1) % MQ_CAPACITY;
  q->count++;

  wakeup(q);
  release(&q->lock);

  return len;
}

int
mq_recv(int id, char *data, int maxlen)
{
  if (id < 1 || id > MQ_COUNT || maxlen < 1 || maxlen > MQ_MSG_SIZE)
    return -1;

  struct message_queue *q = &queues[id - 1];

  acquire(&q->lock);

  while (q->active && q->count == 0 && !q->closed) {
    // Register for wakeup before releasing queue lock.
    sleep_prepare(q);

    // Release queue lock before sleeping.
    release(&q->lock);

    sleep();

    // Check queue again after waking.
    acquire(&q->lock);
  }

  if (!q->active || q->count == 0) {
    release(&q->lock);
    return -1;
  }

  struct mq_message *m = &q->messages[q->head];

  if (maxlen < m->len) {
    release(&q->lock);
    return -1;
  }

  int len = m->len;

  for (int i = 0; i < len; i++)
    data[i] = m->data[i];

  q->head = (q->head + 1) % MQ_CAPACITY;
  q->count--;

  release(&q->lock);

  return len;
}

int
mq_close(int id)
{
  if (id < 1 || id > MQ_COUNT)
    return -1;

  struct message_queue *q = &queues[id - 1];

  acquire(&q->lock);

  if (!q->active || q->closed) {
    release(&q->lock);
    return -1;
  }

  q->closed = 1;
  wakeup(q);

  release(&q->lock);
  return 0;
}
