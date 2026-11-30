#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/pstat.h"
#include "user/user.h"

static struct pstat st;

static char *states[] = {
  "unused", "used", "sleep", "runble", "run", "zombie",
};

int
main(int argc, char *argv[])
{
  int n = getpinfo(&st);
  if (n < 0) {
    fprintf(2, "ps: getpinfo failed\n");
    exit(1);
  }

  printf("PID STATE PRIO BASE NAME\n");
  for (int i = 0; i < NPROC; i++) {
    if (!st.proc[i].inuse)
      continue;
    int s = st.proc[i].state;
    char *sname = (s >= 0 && s < 6) ? states[s] : "???";
    printf("%d %s %d %d %s\n", st.proc[i].pid, sname, st.proc[i].priority,
           st.proc[i].base_priority, st.proc[i].name);
  }
  exit(0);
}
