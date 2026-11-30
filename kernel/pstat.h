#ifndef XV6_KERNEL_PSTAT_H
#define XV6_KERNEL_PSTAT_H

// Process information exposed to user programs.
struct pinfo {
  int inuse;
  int pid;
  int state;
  int priority;
  int base_priority;
  char name[16];
};

struct pstat {
  struct pinfo proc[NPROC];
};

#endif
