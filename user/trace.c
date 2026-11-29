// trace: system call tracer test and demonstration program.
//
// Tier A checks (mask semantics) are asserted in-process through the
// value returned by trace().  Tier B checks (actual trace lines) are
// verified by inspecting the kernel console output, because a user
// process cannot read the console it writes to.

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "kernel/procinfo.h"
#include "kernel/syscall.h"
#include "user/user.h"

#define MASK_GETPID (1 << SYS_getpid)
#define MASK_TWO    ((1 << SYS_getpid) | (1 << SYS_uptime))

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

// Return the process-table slot holding pid, or -1.  Uses OS-01's
// procinfo() so the test can talk about slots, not just PIDs.
static int
find_pid(int pid)
{
  struct procinfo r;
  int i;

  for (i = 0; i < NPROC; i++) {
    if (procinfo(i, &r) < 0)
      continue;
    if (r.state != PROC_UNUSED && (int)r.pid == pid)
      return i;
  }
  return -1;
}

// A1-A6, A9: mask semantics, no tracing output involved.
static void
test_mask(void)
{
  int m, i;

  // A1: a fresh process starts with tracing disabled.
  check(trace(0) == 0, "A1 fresh process has mask 0");

  // A2: enable one syscall, then read the mask back.
  check(trace(MASK_GETPID) == 0, "A2 set returns previous mask 0");
  check(trace(0) == MASK_GETPID, "A2 mask readback");
  check(trace(0) == 0, "A4 disable clears the mask");

  // A3: multiple bits.
  m = MASK_TWO;
  check(trace(m) == 0, "A3 set multiple bits");
  check(trace(0) == m, "A3 multiple bits readback");

  // A5: invalid masks are rejected and do not change state.
  check(trace(m) == 0, "A5 set known mask");
  check(trace(-1) == -1, "A5 trace(-1) rejected");
  check(trace(1) == -1, "A5 bit 0 rejected");
  check(trace(0) == m, "A5 invalid calls left mask unchanged");

  // A6: an unregistered bit is accepted but inert.
  check(trace(1 << 30) == 0, "A6 unregistered bit accepted");
  check(trace(0) == (1 << 30), "A6 unregistered bit readback");

  // A9: repeated set/clear cycles.
  for (i = 0; i < 1000; i++) {
    if (trace(MASK_GETPID) != 0) {
      check(0, "A9 repeated set");
      return;
    }
    if (trace(0) != MASK_GETPID) {
      check(0, "A9 repeated readback");
      return;
    }
  }
  check(1, "A9 repeated set/clear cycles");
}

// B1-B3, B5, B6: emit known trace lines for console inspection.
static void
test_emit(void)
{
  printf("B1 begin\n");
  check(trace(MASK_GETPID) == 0, "B1 enable getpid");
  getpid();
  getpid();
  trace(0);
  printf("B1 end\n");

  printf("B2 begin\n");
  check(trace(MASK_GETPID) == 0, "B2 enable getpid");
  uptime();
  trace(0);
  printf("B2 end\n");

  printf("B3 begin\n");
  check(trace(MASK_TWO) == 0, "B3 enable two");
  getpid();
  uptime();
  trace(0);
  printf("B3 end\n");

  printf("B5 begin\n");
  check(trace(1 << SYS_write) == 0, "B5 enable write");
  write(1, "B5 payload\n", 11);
  trace(0);
  printf("B5 end\n");

  printf("B6 begin\n");
  check(trace(1 << 30) == 0, "B6 enable unregistered bit");
  getpid();
  uptime();
  trace(0);
  printf("B6 end\n");
}

// B4: exit does not return, so only an entry line can appear.
static void
test_exit(void)
{
  int pid, st;

  printf("B4 begin\n");
  pid = fork();
  if (pid < 0) {
    check(0, "B4 fork");
    return;
  }
  if (pid == 0) {
    trace(1 << SYS_exit);
    exit(0);
  }
  check(wait(&st) == pid, "B4 child reaped");
  printf("B4 end\n");
}

// A7: a forked child inherits the mask; the parent is unaffected.
static void
test_fork(void)
{
  int pid, st;

  check(trace(MASK_TWO) == 0, "A7 parent set mask");
  pid = fork();
  if (pid < 0) {
    check(0, "A7 fork");
    return;
  }
  if (pid == 0) {
    int prev = trace(0);
    exit(prev == MASK_TWO ? 0 : 1);
  }
  check(wait(&st) == pid, "A7 child reaped");
  check(st == 0, "A7 child inherited the mask");
  check(trace(0) == MASK_TWO, "A7 parent mask unaffected");
  trace(0);
}

// A8: the mask survives exec.
static void
test_exec(void)
{
  int pid, st;

  check(trace(MASK_TWO) == 0, "A8 parent set mask");
  pid = fork();
  if (pid < 0) {
    check(0, "A8 fork");
    return;
  }
  if (pid == 0) {
    char *argv[] = {"trace", "-x", 0};
    exec("/trace", argv);
    exit(1);
  }
  check(wait(&st) == pid, "A8 child reaped");
  check(st == 0, "A8 mask preserved across exec");
  check(trace(0) == MASK_TWO, "A8 parent mask unaffected");
  trace(0);
}

// A10: a freed slot must not hand its old mask to the next occupant.
// Child 1 sets a mask and exits; its slot is identified while it is a
// zombie.  After it is reaped, child 2 must land in that same slot
// (allocproc takes the lowest free slot) and must see mask 0.
static void
test_reuse(void)
{
  int pid1, pid2, idx1, idx2, st, i;

  pid1 = fork();
  if (pid1 < 0) {
    check(0, "A10 fork 1");
    return;
  }
  if (pid1 == 0) {
    trace(MASK_GETPID);
    exit(0);
  }
  idx1 = -1;
  for (i = 0; i < 100 && idx1 < 0; i++) {
    idx1 = find_pid(pid1);
    if (idx1 < 0)
      pause(1);
  }
  check(idx1 >= 0, "A10 child 1 slot identified");
  check(wait(&st) == pid1, "A10 child 1 reaped");

  pid2 = fork();
  if (pid2 < 0) {
    check(0, "A10 fork 2");
    return;
  }
  if (pid2 == 0) {
    int prev = trace(0);
    exit(prev == 0 ? 0 : 1);
  }
  idx2 = -1;
  for (i = 0; i < 100 && idx2 < 0; i++) {
    idx2 = find_pid(pid2);
    if (idx2 < 0)
      pause(1);
  }
  check(wait(&st) == pid2, "A10 child 2 reaped");
  check(st == 0, "A10 reused slot has a zero mask");
  check(idx1 >= 0 && idx2 == idx1, "A10 same slot reused");
}

// A11: concurrent processes with different masks never see each other's.
static void
test_concurrent(void)
{
  int masks[4];
  int i, st, ok = 1;

  masks[0] = 1 << SYS_getpid;
  masks[1] = 1 << SYS_uptime;
  masks[2] = 1 << SYS_open;
  masks[3] = 1 << SYS_write;

  for (i = 0; i < 4; i++) {
    int pid = fork();
    if (pid < 0) {
      check(0, "A11 fork");
      while (wait(0) >= 0)
        ;
      return;
    }
    if (pid == 0) {
      int prev;
      trace(masks[i]);
      pause(2);
      prev = trace(0);
      exit(prev == masks[i] ? 0 : 1);
    }
  }
  for (i = 0; i < 4; i++) {
    int w = wait(&st);
    if (w < 0 || st != 0)
      ok = 0;
  }
  check(ok, "A11 concurrent processes keep distinct masks");
}

int
main(int argc, char *argv[])
{
  // Re-exec'd child: the parent's mask must still be in place.
  if (argc > 1 && strcmp(argv[1], "-x") == 0) {
    int prev = trace(0);
    exit(prev == MASK_TWO ? 0 : 1);
  }

  test_mask();
  test_emit();
  test_exit();
  test_fork();
  test_exec();
  test_reuse();
  test_concurrent();

  printf("tracetest: %d passed, %d failed\n", npass, nfail);
  exit(nfail == 0 ? 0 : 1);
}
