#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/pstat.h"
#include "user/user.h"

static void
fail(const char *name, const char *msg)
{
  printf("test %s: FAILED (%s)\n", name, msg);
  exit(1);
}

static void
ok(const char *name)
{
  printf("test %s: OK\n", name);
}

static void
burn_cpu(uint64 iters)
{
  volatile uint64 sum = 0;
  for (uint64 i = 0; i < iters; i++)
    sum += i;
}

static void
test_default(void)
{
  int p = getpriority(getpid());
  if (p != PRIORITY_DEFAULT)
    fail("default", "expected PRIORITY_DEFAULT");
  ok("default");
}

static void
test_range(void)
{
  int pid = fork();
  if (pid < 0)
    fail("range", "fork");
  if (pid == 0) {
    if (setpriority(getpid(), -1) != -2)
      exit(1);
    if (setpriority(getpid(), PRIORITY_MAX + 1) != -2)
      exit(2);
    if (setpriority(getpid(), PRIORITY_MIN) != 0)
      exit(3);
    if (getpriority(getpid()) != PRIORITY_MIN)
      exit(4);
    exit(0);
  }
  int st = -1;
  wait(&st);
  if (st != 0)
    fail("range", "range check failed in child");
  ok("range");
}

static void
test_nopid(void)
{
  if (setpriority(99999, 5) != -1)
    fail("nopid", "expected -1 for nonexistent pid");
  ok("nopid");
}

static void
test_inherit(void)
{
  int pfd[2];
  if (pipe(pfd) < 0)
    fail("inherit", "pipe");

  int pid = fork();
  if (pid < 0)
    fail("inherit", "fork");
  if (pid == 0) {
    close(pfd[0]);
    if (setpriority(getpid(), 6) != 0)
      exit(1);
    int gpid = fork();
    if (gpid < 0)
      exit(2);
    if (gpid == 0) {
      int gp = getpriority(getpid());
      write(pfd[1], &gp, sizeof(gp));
      close(pfd[1]);
      exit(0);
    }
    close(pfd[1]);
    int gst = -1;
    wait(&gst);
    exit(gst);
  }

  close(pfd[1]);
  int gp = -1;
  if (read(pfd[0], &gp, sizeof(gp)) != sizeof(gp))
    fail("inherit", "read");
  close(pfd[0]);

  int st = -1;
  wait(&st);
  if (st != 0 || gp != 6)
    fail("inherit", "grandchild did not inherit priority 6");
  ok("inherit");
}

static void
test_permission(void)
{
  int parent_pid = getpid();

  // a) child cannot change parent
  int c1 = fork();
  if (c1 < 0)
    fail("permission", "fork a");
  if (c1 == 0) {
    if (setpriority(parent_pid, 5) != -3)
      exit(1);
    exit(0);
  }
  int st = -1;
  wait(&st);
  if (st != 0)
    fail("permission", "child changed parent priority");

  // b) sibling cannot change sibling
  int syncp[2];
  if (pipe(syncp) < 0)
    fail("permission", "pipe b");
  int sib1 = fork();
  if (sib1 < 0)
    fail("permission", "fork sib1");
  if (sib1 == 0) {
    char c;
    close(syncp[1]);
    read(syncp[0], &c, 1);
    close(syncp[0]);
    exit(0);
  }
  int sib2 = fork();
  if (sib2 < 0)
    fail("permission", "fork sib2");
  if (sib2 == 0) {
    close(syncp[0]);
    close(syncp[1]);
    if (setpriority(sib1, 5) != -3)
      exit(1);
    exit(0);
  }
  close(syncp[0]);
  int st2 = -1;
  int w = wait(&st2);
  if (w == sib1) {
    wait(&st2);
    fail("permission", "sib1 exited early");
  }
  write(syncp[1], "x", 1);
  close(syncp[1]);
  wait(0);
  if (st2 != 0)
    fail("permission", "sibling changed sibling priority");

  // c) child cannot raise itself above its own base_priority
  int c3 = fork();
  if (c3 < 0)
    fail("permission", "fork c");
  if (c3 == 0) {
    if (setpriority(getpid(), 15) != -3)
      exit(1);
    if (setpriority(getpid(), 5) != 0)
      exit(2);
    if (setpriority(getpid(), 10) != -3)
      exit(3);
    exit(0);
  }
  st = -1;
  wait(&st);
  if (st != 0)
    fail("permission", "process raised its own priority");

  // d & e) parent can lower child, cannot raise child above parent's base
  int hold[2];
  if (pipe(hold) < 0)
    fail("permission", "pipe d");
  int c4 = fork();
  if (c4 < 0)
    fail("permission", "fork d");
  if (c4 == 0) {
    char c;
    close(hold[1]);
    read(hold[0], &c, 1);
    close(hold[0]);
    exit(0);
  }
  close(hold[0]);
  if (setpriority(c4, 3) != 0)
    fail("permission", "parent could not lower child");
  if (getpriority(c4) != 3)
    fail("permission", "child priority not 3");
  if (setpriority(c4, 15) != -3)
    fail("permission", "parent raised child above own base");
  write(hold[1], "x", 1);
  close(hold[1]);
  wait(0);

  ok("permission");
}

static void
test_sched(void)
{
  int b_first = 0;

  for (int trial = 0; trial < 3; trial++) {
    int start[2], done[2];
    if (pipe(start) < 0 || pipe(done) < 0)
      fail("sched", "pipe");

    int pidA = fork();
    if (pidA < 0)
      fail("sched", "fork A");
    if (pidA == 0) {
      char c;
      close(start[1]);
      close(done[0]);
      if (read(start[0], &c, 1) != 1)
        exit(1);
      close(start[0]);
      burn_cpu(20000000);
      if (write(done[1], "A", 1) != 1)
        exit(1);
      close(done[1]);
      exit(0);
    }

    int pidB = fork();
    if (pidB < 0)
      fail("sched", "fork B");
    if (pidB == 0) {
      char c;
      close(start[1]);
      close(done[0]);
      if (read(start[0], &c, 1) != 1)
        exit(1);
      close(start[0]);
      burn_cpu(20000000);
      if (write(done[1], "B", 1) != 1)
        exit(1);
      close(done[1]);
      exit(0);
    }

    close(start[0]);
    close(done[1]);

    if (setpriority(pidA, 2) != 0)
      fail("sched", "setpriority A");
    if (setpriority(pidB, 10) != 0)
      fail("sched", "setpriority B");

    pause(2);
    if (write(start[1], "xx", 2) != 2)
      fail("sched", "write start");
    close(start[1]);

    char buf[2];
    if (read(done[0], &buf[0], 1) != 1 || read(done[0], &buf[1], 1) != 1)
      fail("sched", "read done");
    close(done[0]);

    int st1 = -1, st2 = -1;
    wait(&st1);
    wait(&st2);
    if (st1 != 0 || st2 != 0)
      fail("sched", "child failed");
    if (buf[0] == 'B')
      b_first++;
  }

  if (b_first < 2)
    fail("sched", "higher priority B did not finish first");
  ok("sched");
}

static void
test_aging(void)
{
  int go[2], pfd[2];
  if (pipe(go) < 0 || pipe(pfd) < 0)
    fail("aging", "pipe");

  int low = fork();
  if (low < 0)
    fail("aging", "fork low");
  if (low == 0) {
    char c;
    close(go[1]);
    close(pfd[0]);
    if (read(go[0], &c, 1) != 1)
      exit(1);
    close(go[0]);
    burn_cpu(1000000);
    int t = uptime();
    if (write(pfd[1], &t, sizeof(t)) != sizeof(t))
      exit(1);
    close(pfd[1]);
    exit(0);
  }

  if (setpriority(low, 0) != 0)
    fail("aging", "setpriority low");

  int hog = fork();
  if (hog < 0)
    fail("aging", "fork hog");
  if (hog == 0) {
    char c;
    close(go[1]);
    close(pfd[0]);
    close(pfd[1]);
    if (read(go[0], &c, 1) != 1)
      exit(1);
    close(go[0]);
    for (;;)
      ;
  }

  close(go[0]);
  close(pfd[1]);

  pause(2);
  if (write(go[1], "xx", 2) != 2)
    fail("aging", "write go");
  close(go[1]);

  pause(150);
  int tkill = uptime();
  kill(hog);

  int t = 0;
  if (read(pfd[0], &t, sizeof(t)) != sizeof(t))
    fail("aging", "read low timestamp");
  close(pfd[0]);

  wait(0);
  wait(0);

  if (t >= tkill)
    fail("aging", "low did not run before hog was killed");
  ok("aging");
}

int
main(int argc, char *argv[])
{
  test_default();
  test_range();
  test_nopid();
  test_inherit();
  test_permission();
  test_sched();
  test_aging();
  printf("ALL PRIORITY TESTS PASSED\n");
  exit(0);
}
