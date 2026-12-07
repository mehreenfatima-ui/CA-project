#include "kernel/types.h"
#include "kernel/pipestat.h"
#include "user/user.h"

static struct pipe_hist_rec hist[PIPE_HIST_SIZE];
static char wbuf[200];
static char rbuf[200];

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
snap(struct pipe_stats *s)
{
  if (getpipeinfo(s) < 0)
    fail("snap", "getpipeinfo failed");
}

static int
read_exact(int fd, char *buf, int n)
{
  int tot = 0;
  while (tot < n) {
    int r = read(fd, buf + tot, n - tot);
    if (r <= 0)
      return -1;
    tot += r;
  }
  return tot;
}

static void
test_create(void)
{
  struct pipe_stats s0, s1;
  int a[2];

  snap(&s0);
  if (pipe(a) < 0)
    fail("create", "pipe");
  snap(&s1);

  if (s1.active_pipes - s0.active_pipes != 1 ||
      s1.total_pipes_created - s0.total_pipes_created != 1)
    fail("create", "active/created delta != 1");

  close(a[0]);
  close(a[1]);
  ok("create");
}

static void
test_write_read(void)
{
  struct pipe_stats s0, s1, s2;
  int a[2];

  if (pipe(a) < 0)
    fail("write", "pipe");

  snap(&s0);
  if (write(a[1], wbuf, 100) != 100)
    fail("write", "write 100");
  snap(&s1);

  if (s1.total_bytes_written - s0.total_bytes_written != 100 ||
      s1.total_write_ops - s0.total_write_ops != 1)
    fail("write", "write delta mismatch");
  ok("write");

  if (read_exact(a[0], rbuf, 100) != 100)
    fail("read", "read 100");
  snap(&s2);

  if (s2.total_bytes_read - s1.total_bytes_read != 100 ||
      s2.total_read_ops - s1.total_read_ops != 1)
    fail("read", "read delta mismatch");
  ok("read");

  close(a[0]);
  close(a[1]);
}

static void
test_fiveops(void)
{
  struct pipe_stats s0, s1;
  int a[2];

  if (pipe(a) < 0)
    fail("fiveops", "pipe");

  snap(&s0);
  for (int i = 0; i < 5; i++) {
    if (write(a[1], wbuf, 10) != 10)
      fail("fiveops", "write");
  }
  for (int i = 0; i < 5; i++) {
    if (read_exact(a[0], rbuf, 10) != 10)
      fail("fiveops", "read");
  }
  snap(&s1);

  if (s1.total_write_ops - s0.total_write_ops != 5 ||
      s1.total_bytes_written - s0.total_bytes_written != 50 ||
      s1.total_read_ops - s0.total_read_ops != 5 ||
      s1.total_bytes_read - s0.total_bytes_read != 50)
    fail("fiveops", "deltas mismatch");

  close(a[0]);
  close(a[1]);
  ok("fiveops");
}

static void
test_three(void)
{
  struct pipe_stats s0, s1;
  int p1[2], p2[2], p3[2];

  snap(&s0);
  if (pipe(p1) < 0 || pipe(p2) < 0 || pipe(p3) < 0)
    fail("three", "pipe");
  snap(&s1);

  if (s1.active_pipes - s0.active_pipes != 3 ||
      s1.total_pipes_created - s0.total_pipes_created != 3)
    fail("three", "active/created delta != 3");

  if (write(p1[1], "a", 1) != 1 || write(p2[1], "b", 1) != 1 ||
      write(p3[1], "c", 1) != 1)
    fail("three", "write");

  int n = getpipehist(hist, PIPE_HIST_SIZE);
  if (n < 3)
    fail("three", "hist too short");

  int ids[3] = {0, 0, 0};
  int found = 0;
  int me = getpid();
  for (int i = n - 1; i >= 0 && found < 3; i--) {
    if (hist[i].pid == me && hist[i].op == PIPE_OP_WRITE)
      ids[found++] = hist[i].pipe_id;
  }
  if (found != 3 || ids[0] == ids[1] || ids[0] == ids[2] || ids[1] == ids[2])
    fail("three", "pipe ids not distinct");

  close(p1[0]);
  close(p1[1]);
  close(p2[0]);
  close(p2[1]);
  close(p3[0]);
  close(p3[1]);
  ok("three");
}

static void
test_halfclose(void)
{
  struct pipe_stats s0, s1, s2;
  int a[2], b[2];

  if (pipe(a) < 0)
    fail("halfclose", "pipe a");
  snap(&s0);
  close(a[0]);
  snap(&s1);
  if (s1.active_pipes != s0.active_pipes)
    fail("halfclose", "closing read end changed active");
  close(a[1]);
  snap(&s2);
  if (s2.active_pipes != s0.active_pipes - 1 || s2.active_pipes < 0)
    fail("halfclose", "closing both ends did not decrement active");

  if (pipe(b) < 0)
    fail("halfclose", "pipe b");
  snap(&s0);
  close(b[1]);
  snap(&s1);
  if (s1.active_pipes != s0.active_pipes)
    fail("halfclose", "closing write end changed active");
  close(b[0]);
  snap(&s2);
  if (s2.active_pipes != s0.active_pipes - 1 || s2.active_pipes < 0)
    fail("halfclose", "closing both ends (b) did not decrement active");

  ok("halfclose");
}

static void
test_eof(void)
{
  struct pipe_stats s0, s1;
  int a[2];
  char buf[10];

  if (pipe(a) < 0)
    fail("eof", "pipe");
  close(a[1]);

  snap(&s0);
  if (read(a[0], buf, sizeof(buf)) != 0)
    fail("eof", "expected 0 on EOF");
  snap(&s1);

  if (s1.total_read_ops != s0.total_read_ops ||
      s1.total_bytes_read != s0.total_bytes_read ||
      s1.failed_ops != s0.failed_ops)
    fail("eof", "EOF modified counters");

  close(a[0]);
  ok("eof");
}

static void
test_history(void)
{
  struct pipe_stats s1;
  int a[2];

  if (pipe(a) < 0)
    fail("history", "pipe");

  for (int i = 0; i < 30; i++) {
    char c = 'x';
    if (write(a[1], &c, 1) != 1 || read(a[0], &c, 1) != 1)
      fail("history", "rw");
  }

  int n = getpipehist(hist, PIPE_HIST_SIZE);
  snap(&s1);
  if (n != PIPE_HIST_SIZE || s1.hist_count != PIPE_HIST_SIZE)
    fail("history", "expected 50 records");

  int me = getpid();
  if (hist[n - 1].pid != me || hist[n - 1].op != PIPE_OP_READ ||
      hist[n - 1].bytes != 1 || hist[n - 1].status != PIPE_ST_OK ||
      hist[n - 2].op != PIPE_OP_WRITE ||
      hist[n - 2].pipe_id != hist[n - 1].pipe_id)
    fail("history", "newest records mismatch");

  for (int i = 0; i < n - 1; i++) {
    if (hist[i].timestamp > hist[i + 1].timestamp)
      fail("history", "timestamps not chronological");
  }

  close(a[0]);
  close(a[1]);
  ok("history");
}

static void
test_multiproc(void)
{
  struct pipe_stats s0, s1;
  int p1[2], p2[2];

  if (pipe(p1) < 0 || pipe(p2) < 0)
    fail("multiproc", "pipe");

  snap(&s0);

  int pidA = fork();
  if (pidA < 0)
    fail("multiproc", "fork A");
  if (pidA == 0) {
    close(p1[0]);
    close(p2[0]);
    close(p2[1]);
    if (write(p1[1], wbuf, 100) != 100)
      exit(1);
    close(p1[1]);
    exit(0);
  }

  int pidB = fork();
  if (pidB < 0)
    fail("multiproc", "fork B");
  if (pidB == 0) {
    close(p1[0]);
    close(p1[1]);
    close(p2[0]);
    if (write(p2[1], wbuf, 200) != 200)
      exit(1);
    close(p2[1]);
    exit(0);
  }

  close(p1[1]);
  close(p2[1]);

  if (read_exact(p1[0], rbuf, 100) != 100 ||
      read_exact(p2[0], rbuf, 200) != 200)
    fail("multiproc", "read");

  close(p1[0]);
  close(p2[0]);

  int st1 = -1, st2 = -1;
  wait(&st1);
  wait(&st2);
  if (st1 != 0 || st2 != 0)
    fail("multiproc", "child failed");

  snap(&s1);
  if (s1.total_write_ops - s0.total_write_ops != 2 ||
      s1.total_read_ops - s0.total_read_ops != 2 ||
      s1.total_bytes_written - s0.total_bytes_written != 300 ||
      s1.total_bytes_read - s0.total_bytes_read != 300)
    fail("multiproc", "deltas mismatch");

  int n = getpipehist(hist, PIPE_HIST_SIZE);
  int seenA = 0, seenB = 0;
  for (int i = 0; i < n; i++) {
    if (hist[i].pid == pidA)
      seenA = 1;
    if (hist[i].pid == pidB)
      seenB = 1;
  }
  if (!seenA || !seenB)
    fail("multiproc", "child pid missing in history");

  ok("multiproc");
}

static void
test_failure(void)
{
  struct pipe_stats s0, s1;
  int a[2];

  if (pipe(a) < 0)
    fail("failure", "pipe");
  close(a[0]);

  snap(&s0);
  if (write(a[1], "x", 1) != -1)
    fail("failure", "write to closed reader did not fail");
  snap(&s1);

  if (s1.failed_ops - s0.failed_ops != 1 ||
      s1.total_bytes_written != s0.total_bytes_written)
    fail("failure", "failed_ops or bytes_written delta wrong");

  close(a[1]);
  ok("failure");
}

static void
test_stress(void)
{
  struct pipe_stats s0, s1;
  int p[4][2];
  int open[4];

  for (int i = 0; i < 4; i++) {
    if (pipe(p[i]) < 0)
      fail("stress", "pipe");
    open[i] = 1;
  }

  snap(&s0);

  for (int i = 0; i < 4; i++) {
    int pid = fork();
    if (pid < 0)
      fail("stress", "fork");
    if (pid == 0) {
      for (int j = 0; j < 4; j++) {
        close(p[j][0]);
        if (j != i)
          close(p[j][1]);
      }
      for (int c = 0; c < 20; c++) {
        if (write(p[i][1], wbuf, 100) != 100)
          exit(1);
      }
      close(p[i][1]);
      exit(0);
    }
  }

  for (int i = 0; i < 4; i++)
    close(p[i][1]);

  int rem = 4;
  while (rem > 0) {
    for (int i = 0; i < 4; i++) {
      if (!open[i])
        continue;
      int r = read(p[i][0], rbuf, 100);
      if (r < 0)
        fail("stress", "read error");
      if (r == 0) {
        open[i] = 0;
        rem--;
      }
    }
  }

  for (int i = 0; i < 4; i++)
    close(p[i][0]);

  for (int i = 0; i < 4; i++) {
    int st = -1;
    wait(&st);
    if (st != 0)
      fail("stress", "child failed");
  }

  snap(&s1);
  if (s1.total_bytes_written - s0.total_bytes_written != 8000 ||
      s1.total_bytes_read - s0.total_bytes_read != 8000 ||
      s1.failed_ops != s0.failed_ops)
    fail("stress", "stress deltas mismatch");

  ok("stress");
}

int
main(int argc, char *argv[])
{
  memset(wbuf, 'p', sizeof(wbuf));

  test_create();
  test_write_read();
  test_fiveops();
  test_three();
  test_halfclose();
  test_eof();
  test_history();
  test_multiproc();
  test_failure();
  test_stress();

  printf("ALL PIPE TESTS PASSED\n");
  exit(0);
}
