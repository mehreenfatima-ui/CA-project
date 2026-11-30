#include "kernel/types.h"
#include "user/user.h"

static int
parseint(const char *s)
{
  if (s[0] == '-')
    return -atoi(s + 1);
  return atoi(s);
}

int
main(int argc, char *argv[])
{
  if (argc != 3) {
    fprintf(2, "usage: setprio <pid> <priority>\n");
    exit(1);
  }

  int pid = parseint(argv[1]);
  int prio = parseint(argv[2]);
  int r = setpriority(pid, prio);

  if (r == 0) {
    printf("setpriority: ok\n");
    exit(0);
  } else if (r == -1) {
    fprintf(2, "setpriority: no such pid (%d)\n", pid);
  } else if (r == -2) {
    fprintf(2, "setpriority: priority %d out of range\n", prio);
  } else if (r == -3) {
    fprintf(2, "setpriority: permission denied\n");
  } else {
    fprintf(2, "setpriority: error %d\n", r);
  }
  exit(1);
}
