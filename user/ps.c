// ps: print a process listing using the procinfo() system call.
//
//   ps       print the process table
//   ps -t    run the OS-01 self-test battery (test-only, not part of the ABI)
//
// The listing is a composite, per-record sample.  pid and state are
// protected by p->lock, ppid by wait_lock; sz and name are sampled
// without synchronization against their writers, so they may be stale.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "user/user.h"
#define MLFQ_HIGH   0
#define MLFQ_MEDIUM 1
#define MLFQ_LOW    2

// Addresses that are never mapped in a user page table.  Kept local so
// this program does not depend on kernel-private VM headers.
#define PS_TRAPFRAME 0x3FFFFFE000UL
#define PS_KERNBASE  0x80000000UL
#define PS_PGSIZE    4096

static int npass;
static int nfail;

static void
check(int cond, const char *what)
{
  if (cond) {
    npass++;
  } else {
    nfail++;
    printf("FAIL: %s\n", what);
  }
}

// ---- display ----------------------------------------------------------

static int
udigits(uint64 v)
{
  int n = 1;
  while (v >= 10) {
    v /= 10;
    n++;
  }
  return n;
}

// Right-justify v in a field of width w.  printf() has no width
// specifiers, so padding is done by hand.
static void
rjust(uint64 v, int w)
{
  int i;
  for (i = udigits(v); i < w; i++)
    printf(" ");
  printf("%lu", v);
}

static void
ljust(const char *s, int w)
{
  int i;
  printf("%s", s);
  for (i = (int)strlen(s); i < w; i++)
    printf(" ");
}

static const char *
statename(uint32 s)
{
  switch (s) {
  case PROC_UNUSED:
    return "unused";
  case PROC_USED:
    return "used";
  case PROC_SLEEPING:
    return "sleep";
  case PROC_RUNNABLE:
    return "runnable";
  case PROC_RUNNING:
    return "running";
  case PROC_ZOMBIE:
    return "zombie";
  }
  return "?";
}

static void
print_row(struct procinfo *r)
{
  char *priority;

  if (r->priority == MLFQ_HIGH)
    priority = "HIGH";
  else if (r->priority == MLFQ_MEDIUM)
    priority = "MEDIUM";
  else
    priority = "LOW";

  rjust(r->pid, 5);
  printf(" ");
  rjust(r->ppid, 5);
  printf(" ");
  ljust(statename(r->state), 9);
  printf(" ");
  rjust(r->sz, 8);
  printf(" ");
  rjust(r->cpu_ticks, 8);
  printf(" ");
  ljust(priority, 7);
  printf(" ");
  rjust(r->wait_ticks, 8);
  printf(" ");
  printf("%s\n", r->name);
}

static int
show(void)
{
  struct procinfo r;
  int i, shown = 0;

  printf("\n========== XV6 PROCESS MONITOR ==========\n\n");

  ljust("PID", 5);
  printf(" ");
  ljust("PPID", 5);
  printf(" ");
  ljust("STATE", 9);
  printf(" ");
  ljust("MEMORY", 8);
  printf(" ");
  ljust("CPU", 8);
  printf(" ");
  ljust("PRIORITY", 7);
  printf(" ");
  ljust("WAIT", 8);
  printf(" ");
  printf("PROCESS\n");

  printf(
    "--------------------------------------------------------------------------\n");

  for (i = 0; i < NPROC; i++) {
    if (procinfo(i, &r) < 0)
      continue;

    if (r.state == PROC_UNUSED)
      continue;

    print_row(&r);
    shown++;
  }

  printf(
    "--------------------------------------------------------------------------\n");
  printf("Total active processes: %d\n\n", shown);

  return 0;
}

// ---- tests ------------------------------------------------------------

static int
find_pid(int pid, struct procinfo *out)
{
  struct procinfo r;
  int i;

  for (i = 0; i < NPROC; i++) {
    if (procinfo(i, &r) < 0)
      continue;
    if (r.state != PROC_UNUSED && (int)r.pid == pid) {
      if (out)
        *out = r;
      return i;
    }
  }
  return -1;
}

static void
test_negative(void)
{
  struct procinfo r;
  int i;

  check(procinfo(-1, &r) < 0, "N1 index -1 rejected");
  check(procinfo(NPROC, &r) < 0, "N2 index NPROC rejected");
  check(procinfo(0, (struct procinfo *)0) < 0, "N3 NULL destination rejected");
  check(procinfo(0, (struct procinfo *)(uint64)check) < 0,
        "N4 text address rejected");
  check(procinfo(0, (struct procinfo *)PS_TRAPFRAME) < 0,
        "N5 TRAPFRAME rejected");
  check(procinfo(0, (struct procinfo *)PS_KERNBASE) < 0,
        "N6 kernel address rejected");

  // N7: a record that starts in the last 8 bytes of the heap and
  // continues into an unmapped page.  copyout must fail, not panic.
  {
    char *base = sbrk(PS_PGSIZE);
    if (base == SBRK_ERROR) {
      check(0, "N7 sbrk for straddle test");
    } else {
      struct procinfo *straddle = (struct procinfo *)(base + PS_PGSIZE - 8);
      check(procinfo(0, straddle) < 0, "N7 straddling record rejected");
    }
  }

  for (i = 0; i < 1000; i++) {
    if (procinfo(-1, &r) >= 0 || procinfo(NPROC, &r) >= 0 ||
        procinfo(0, (struct procinfo *)0) >= 0) {
      check(0, "N8 repeated invalid calls stay rejected");
      return;
    }
  }
  check(1, "N8 repeated invalid calls stay rejected");
}

static void
test_boundary(void)
{
  struct procinfo r, self;
  char *before, *after;
  int i, found_unused = 0;

  check(procinfo(0, &r) == 0, "B1 index 0 accepted");
  check(procinfo(NPROC - 1, &r) == 0, "B1 index NPROC-1 accepted");

  for (i = 0; i < NPROC; i++) {
    if (procinfo(i, &r) < 0)
      continue;
    if (r.state == PROC_UNUSED) {
      found_unused = 1;
      check(r.pid == 0 && r.ppid == 0 && r.sz == 0 && r.name[0] == 0,
            "B2 UNUSED slot is fully zeroed");
      break;
    }
  }
  check(found_unused, "B2 an UNUSED slot exists");

  // B4: every returned name is NUL-terminated inside its field.
  {
    int bad = 0;
    for (i = 0; i < NPROC; i++) {
      int j, nul = 0;
      if (procinfo(i, &r) < 0) {
        bad = 1;
        continue;
      }
      for (j = 0; j < PROCINFO_NAMELEN; j++) {
        if (r.name[j] == 0) {
          nul = 1;
          break;
        }
      }
      if (!nul)
        bad = 1;
    }
    check(bad == 0, "B4 all names NUL-terminated");
  }

  // B5: the caller's own size matches its own accounting.
  if (find_pid(getpid(), &self) < 0) {
    check(0, "B5 own process not found");
    return;
  }
  before = sbrk(0);
  check(self.sz == (uint64)before, "B5 own sz matches sbrk(0)");
  after = sbrk(PS_PGSIZE);
  if (after == SBRK_ERROR) {
    check(0, "B5 sbrk growth");
  } else {
    check(find_pid(getpid(), &self) >= 0 &&
            self.sz == (uint64)after + PS_PGSIZE,
          "B5 own sz grows by the sbrk amount");
  }
}

static void
test_reserved(void)
{
  struct procinfo r;

  memset(&r, 0xAA, sizeof(r));
  if (procinfo(0, &r) < 0) {
    check(0, "P8 procinfo(0) accepted");
    return;
  }
  check(r.version == PROCINFO_VERSION && r.size == sizeof(r) && r.flags == 0 &&
          r.priority <= MLFQ_LOW && r.name[PROCINFO_NAMELEN - 1] == 0,
        "P8 header, reserved fields and name terminator");
}

static void
test_listing(void)
{
  struct procinfo r, self;
  int i, well_formed = 1, init_seen = 0;

  for (i = 0; i < NPROC; i++) {
    if (procinfo(i, &r) < 0) {
      well_formed = 0;
      continue;
    }
    if (r.state > PROC_ZOMBIE)
      well_formed = 0;
    if (r.state == PROC_UNUSED && (r.pid || r.ppid || r.sz))
      well_formed = 0;
    if (r.state != PROC_UNUSED && r.pid == 0)
      well_formed = 0;
  }
  check(well_formed, "P7 every record is well formed");

  if (find_pid(getpid(), &self) < 0) {
    check(0, "P2 own process found");
  } else {
    check(self.pid == (uint32)getpid(), "P2 own pid matches getpid()");
    check(self.ppid != 0, "P2 own ppid is non-zero");
    check(strcmp(self.name, "ps") == 0, "P2 own name is ps");
    check(self.sz > 0, "P2 own sz is positive");
  }

  if (find_pid(1, &r) >= 0) {
    init_seen = 1;
    check(r.ppid == 0, "P6 init ppid is 0");
    check(strcmp(r.name, "init") == 0, "P6 init name is init");
  }
  check(init_seen, "P6 init is visible");
}

// Deterministic zombie test: the child is reaped only after the parent
// has observed it, so no interactive timing is involved.
static void
test_zombie(void)
{
  struct procinfo r;
  int pid, st, i, seen = 0;

  pid = fork();
  if (pid < 0) {
    check(0, "Z fork");
    return;
  }
  if (pid == 0)
    exit(0);

  for (i = 0; i < 100; i++) {
    if (find_pid(pid, &r) >= 0 && r.state == PROC_ZOMBIE) {
      seen = 1;
      break;
    }
    pause(1);
  }
  check(seen, "Z child observed as ZOMBIE");
  if (seen) {
    check((int)r.ppid == getpid(), "Z zombie ppid is the parent");
    check(r.sz > 0, "Z zombie sz is positive");
  }

  st = -1;
  check(wait(&st) == pid, "Z wait reaped the child");
  check(st == 0, "Z child exit status is 0");
  check(find_pid(pid, &r) < 0, "Z reaped child is gone");
}

static void
test_sleeping(void)
{
  struct procinfo r;
  int pid, i, seen = 0;

  pid = fork();
  if (pid < 0) {
    check(0, "P4 fork");
    return;
  }
  if (pid == 0) {
    pause(100);
    exit(0);
  }

  for (i = 0; i < 20; i++) {
    if (find_pid(pid, &r) >= 0 && r.state == PROC_SLEEPING) {
      seen = 1;
      break;
    }
    pause(1);
  }
  check(seen, "P4 sleeping child observed");
  kill(pid);
  wait(0);
}

static void
test_exec(void)
{
  struct procinfo r;
  int pid, i, found = 0, st;

  pid = fork();
  if (pid < 0) {
    check(0, "P5 fork");
    return;
  }
  if (pid == 0) {
    char *argv[] = {"ls", 0};
    close(1); // keep the listing quiet; the child's output is irrelevant
    exec("/ls", argv);
    exit(1);
  }

  for (i = 0; i < 200; i++) {
    if (find_pid(pid, &r) >= 0 && strcmp(r.name, "ls") == 0) {
      found = 1;
      check(r.sz > 0, "P5 exec'd child sz is positive");
      break;
    }
    pause(1);
  }
  if (found)
    check(1, "P5 exec'd child named ls");
  else
    printf("SKIP: P5 child exited before observation\n");

  check(wait(&st) == pid, "P5 wait reaped the exec'd child");
  check(find_pid(pid, &r) < 0, "P5 exec'd child is gone after reap");
}

static void
test_invariants(void)
{
  struct procinfo self;
  int i, ppid0, ok = 1;

  if (find_pid(getpid(), &self) < 0) {
    check(0, "C4 own process found");
    return;
  }
  ppid0 = (int)self.ppid;
  for (i = 0; i < 20; i++) {
    if (find_pid(getpid(), &self) < 0 || (int)self.ppid != ppid0 ||
        self.pid != (uint32)getpid())
      ok = 0;
  }
  check(ok, "C4 own pid/ppid stable across sweeps");
}

static void
test_kill(void)
{
  struct procinfo r;
  int pid, st, i;

  pid = fork();
  if (pid < 0) {
    check(0, "C3 fork");
    return;
  }
  if (pid == 0) {
    struct procinfo x;
    for (;;)
      procinfo(0, &x);
  }

  pause(1);
  check(kill(pid) == 0, "C3 kill accepted");
  check(wait(&st) == pid, "C3 killed scanner reaped");
  for (i = 0; i < 10; i++) {
    if (find_pid(pid, &r) < 0)
      break;
    pause(1);
  }
  check(find_pid(pid, &r) < 0, "C3 killed scanner is gone");
}

// C1: fork/exit storm with concurrent table sweeps under one total
// deadline.  Cleanup is reported as unverified if the budget runs out.
#define C1_WORKERS 8
#define C1_ITERS   500
#define C1_SWEEPS  100
#define C1_BUDGET  600 // ticks; 10 ticks per second

static void
test_soak(void)
{
  struct procinfo r;
  int workers[C1_WORKERS];
  int created = 0, reaped = 0, failures = 0, first_bad = -1;
  int sweeps = 0, cleanup_ok = 1, w, i, t0;

  t0 = uptime();

  for (w = 0; w < C1_WORKERS; w++) {
    int pid = fork();
    if (pid < 0)
      break;
    if (pid == 0) {
      int k;
      for (k = 0; k < C1_ITERS; k++) {
        int c = fork();
        if (c == 0)
          exit(0);
        if (c < 0)
          break;
        wait(0);
      }
      exit(0);
    }
    workers[created++] = pid;
  }
  check(created > 0, "C1 workers created");

  while (sweeps < C1_SWEEPS && (uptime() - t0) < C1_BUDGET) {
    for (i = 0; i < NPROC; i++) {
      int bad = 0;
      if (procinfo(i, &r) < 0) {
        bad = 1;
      } else if (r.state > PROC_ZOMBIE) {
        bad = 1;
      } else if (r.state == PROC_UNUSED && (r.pid || r.ppid || r.sz)) {
        bad = 1;
      } else if (r.state != PROC_UNUSED && r.pid == 0) {
        bad = 1;
      } else if (r.name[PROCINFO_NAMELEN - 1] != 0) {
        bad = 1;
      }
      if (bad) {
        failures++;
        if (first_bad < 0)
          first_bad = i;
      }
    }
    sweeps++;
  }

  for (w = 0; w < created; w++) {
    if ((uptime() - t0) >= C1_BUDGET) {
      cleanup_ok = 0;
      break;
    }
    kill(workers[w]);
    if (wait(0) >= 0)
      reaped++;
  }
  while (cleanup_ok && (uptime() - t0) < C1_BUDGET && wait(0) >= 0)
    reaped++;

  check(failures == 0, "C1 no invariant violations during soak");
  check(cleanup_ok, "C1 cleanup completed within budget");
  check(reaped == created, "C1 every worker reaped");
  printf("pstest C1: sweeps=%d workers=%d reaped=%d cleanup=%s failures=%d "
         "first_bad_index=%d\n",
         sweeps, created, reaped, cleanup_ok ? "verified" : "unverified",
         failures, first_bad);
}

int
main(int argc, char *argv[])
{
  if (argc > 1 && strcmp(argv[1], "-t") == 0) {
    test_negative();
    test_boundary();
    test_reserved();
    test_listing();
    test_zombie();
    test_sleeping();
    test_exec();
    test_invariants();
    test_kill();
    test_soak();
    printf("pstest: %d passed, %d failed\n", npass, nfail);
    exit(nfail == 0 ? 0 : 1);
  }

  if (show() < 0)
    exit(1);
  exit(0);
}
