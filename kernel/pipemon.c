#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"
#include "pipestat.h"

static struct {
  struct spinlock lock;
  int nextid; // next pipe id to hand out (starts at 1, never reused)
  struct pipe_stats st;
  struct pipe_hist_rec hist[PIPE_HIST_SIZE];
  int head; // index where the NEXT record is written
} pmon;

void
pipemoninit(void)
{
  initlock(&pmon.lock, "pipemon");
  pmon.nextid = 1;
  memset(&pmon.st, 0, sizeof(pmon.st));
  memset(pmon.hist, 0, sizeof(pmon.hist));
  pmon.head = 0;
  printk("PIPE MONITOR INITIALIZED\n");
}

int
pipemon_created(void)
{
  int id;

  acquire(&pmon.lock);
  id = pmon.nextid++;
  pmon.st.active_pipes++;
  pmon.st.total_pipes_created++;
  release(&pmon.lock);
  return id;
}

void
pipemon_closed(void)
{
  acquire(&pmon.lock);
  if (pmon.st.active_pipes > 0)
    pmon.st.active_pipes--;
  release(&pmon.lock);
}

void
pipemon_record(int id, int op, int nbytes)
{
  struct pipe_hist_rec rec;
  int pid;
  int t;

  if (nbytes == 0)
    return;

  acquire(&tickslock);
  t = ticks;
  release(&tickslock);

  pid = myproc()->pid;

  rec.pipe_id = id;
  rec.pid = pid;
  rec.op = op;
  rec.timestamp = t;

  acquire(&pmon.lock);
  if (nbytes > 0) {
    rec.bytes = nbytes;
    rec.status = PIPE_ST_OK;
    if (op == PIPE_OP_READ) {
      pmon.st.total_bytes_read += nbytes;
      pmon.st.total_read_ops++;
    } else {
      pmon.st.total_bytes_written += nbytes;
      pmon.st.total_write_ops++;
    }
  } else {
    rec.bytes = 0;
    rec.status = PIPE_ST_FAIL;
    pmon.st.failed_ops++;
  }

  pmon.hist[pmon.head] = rec;
  pmon.head = (pmon.head + 1) % PIPE_HIST_SIZE;
  if (pmon.st.hist_count < PIPE_HIST_SIZE)
    pmon.st.hist_count++;
  release(&pmon.lock);
}

int
pipemon_getstats(uint64 uaddr)
{
  struct proc *p = myproc();
  struct pipe_stats s;

  acquire(&pmon.lock);
  s = pmon.st;
  release(&pmon.lock);

  if (copyout(p->pagetable, p->sz, uaddr, (char *)&s, sizeof(s)) < 0)
    return -1;
  return 0;
}

int
pipemon_gethist(uint64 uaddr, int max)
{
  struct proc *p = myproc();
  struct pipe_hist_rec *snap;
  int n, start;

  if (max <= 0)
    return 0;

  snap = (struct pipe_hist_rec *)kalloc();
  if (snap == 0)
    return -1;

  acquire(&pmon.lock);
  n = pmon.st.hist_count;
  if (max < n)
    n = max;
  start = (pmon.head - n + PIPE_HIST_SIZE) % PIPE_HIST_SIZE;
  for (int i = 0; i < n; i++)
    snap[i] = pmon.hist[(start + i) % PIPE_HIST_SIZE];
  release(&pmon.lock);

  if (n > 0 && copyout(p->pagetable, p->sz, uaddr, (char *)snap,
                       n * sizeof(struct pipe_hist_rec)) < 0) {
    kfree((void *)snap);
    return -1;
  }

  kfree((void *)snap);
  return n;
}
