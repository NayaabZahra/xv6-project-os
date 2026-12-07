#ifndef KERNEL_PROCINFO_H
#define KERNEL_PROCINFO_H

#define PROCINFO_VERSION 2
#define PROCINFO_NAMELEN 16

#define PROC_UNUSED   0
#define PROC_USED     1
#define PROC_SLEEPING 2
#define PROC_RUNNABLE 3
#define PROC_RUNNING  4
#define PROC_ZOMBIE   5

struct procinfo {
  uint32 version;
  uint32 size;
  uint32 pid;
  uint32 ppid;
  uint32 state;
  uint32 flags;
  uint64 sz;
  char name[PROCINFO_NAMELEN];

  // OS-01 scheduler and OS-02 monitoring statistics
  uint64 cpu_ticks;
  uint32 priority;
  uint32 wait_ticks; // Capped at UINT32_MAX
};

typedef char procinfo_size_assert[(sizeof(struct procinfo) == 64) ? 1 : -1];

#endif