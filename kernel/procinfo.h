// kernel/procinfo.h
//
// Public process-record ABI shared by kernel and user space.
// Requires kernel/types.h to be included before this header
// (same convention as kernel/stat.h).

#ifndef KERNEL_PROCINFO_H
#define KERNEL_PROCINFO_H

#define PROCINFO_VERSION  1
#define PROCINFO_NAMELEN 16

// Stable ABI encoding. Never cast enum procstate to these values.
#define PROC_UNUSED   0
#define PROC_USED     1
#define PROC_SLEEPING 2
#define PROC_RUNNABLE 3
#define PROC_RUNNING  4
#define PROC_ZOMBIE   5

struct procinfo {
  uint32 version;                  // PROCINFO_VERSION
  uint32 size;                     // sizeof(struct procinfo) == 64
  uint32 pid;                      // 0 when state == PROC_UNUSED
  uint32 ppid;                     // 0 when no parent (init)
  uint32 state;                    // PROC_* constant
  uint32 flags;                    // reserved; always 0 in v1
  uint64 sz;                       // virtual size in bytes
  char   name[PROCINFO_NAMELEN];   // NUL-terminated
  uint64 reserved[2];              // reserved; always 0 in v1
};

// C99 compile-time layout guards. A mismatch is a compile error.
typedef char procinfo_size_assert[
    (sizeof(struct procinfo) == 64) ? 1 : -1];
typedef char procinfo_sz_offset_assert[
    (__builtin_offsetof(struct procinfo, sz) == 24) ? 1 : -1];
typedef char procinfo_name_offset_assert[
    (__builtin_offsetof(struct procinfo, name) == 32) ? 1 : -1];

#endif // KERNEL_PROCINFO_H
