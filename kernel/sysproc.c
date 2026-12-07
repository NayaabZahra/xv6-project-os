#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "procinfo.h"
#include "vm.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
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
    if (growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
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

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

// Copy a snapshot of process-table slot idx into the caller's buffer.
// The snapshot is built in kernel memory with all locks released before
// copyout, so no lock is held across a user-memory access.
uint64
sys_procinfo(void)
{
  struct procinfo rec;
  struct proc *p = myproc();
  int idx;
  uint64 dst;

  idx = 0;
  dst = 0;
  argint(0, &idx);
  argaddr(1, &dst);

  if (proc_snapshot(idx, &rec) < 0)
    return -1;
  if (copyout(p->pagetable, p->sz, dst, (char *)&rec, sizeof(rec)) < 0)
    return -1;
  return 0;
}

// Set the calling process's trace mask. Bit n enables tracing of
// syscall n; bit 0 is invalid because syscall 0 does not exist.
// Returns the previous mask, or -1 if the mask is invalid.
uint64
sys_trace(void)
{
  int mask;
  uint32 m, prev;
  struct proc *p = myproc();

  argint(0, &mask);
  m = (uint32)mask;
  if (m & 1u)
    return -1;
  prev = p->tracemask;
  p->tracemask = m;
  return prev;
}
uint64
sys_mq_create(void)
{
  return mq_create();
}

uint64
sys_mq_send(void)
{
  int id, len;
  uint64 addr;
  char data[64];

  argint(0, &id);
  argaddr(1, &addr);
  argint(2, &len);

  if (len < 1 || len > 64)
    return -1;

  if (copyin(myproc()->pagetable, 0, data, addr, len) < 0)
    return -1;

  return mq_send(id, data, len);
}

uint64
sys_mq_recv(void)
{
  int id, maxlen;
  uint64 addr;
  char data[64];

  argint(0, &id);
  argaddr(1, &addr);
  argint(2, &maxlen);

  if (maxlen < 1 || maxlen > 64)
    return -1;

  int len = mq_recv(id, data, maxlen);

  if (len < 0)
    return -1;

  if (copyout(myproc()->pagetable, 0, addr, data, len) < 0)
    return -1;

  return len;
}

uint64
sys_mq_close(void)
{
  int id;
  argint(0, &id);
  return mq_close(id);
}
