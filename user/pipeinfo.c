#include "kernel/types.h"
#include "kernel/pipestat.h"
#include "user/user.h"

static struct pipe_stats st;
static struct pipe_hist_rec hist[PIPE_HIST_SIZE];

static void
print_stats(struct pipe_stats *s)
{
  printf("Active Pipes: %d\n", s->active_pipes);
  printf("Pipes Created: %d\n", s->total_pipes_created);
  printf("Total Read Operations: %d\n", s->total_read_ops);
  printf("Total Write Operations: %d\n", s->total_write_ops);
  printf("Total Bytes Read: %d\n", s->total_bytes_read);
  printf("Total Bytes Written: %d\n", s->total_bytes_written);
  printf("Failed Operations: %d\n", s->failed_ops);
}

static void
print_hist(int n)
{
  for (int i = 0; i < n; i++) {
    printf("Pipe ID: %d | PID: %d | %s | %d bytes | tick %d | %s\n",
           hist[i].pipe_id, hist[i].pid,
           hist[i].op == PIPE_OP_READ ? "READ" : "WRITE", hist[i].bytes,
           hist[i].timestamp, hist[i].status == PIPE_ST_OK ? "OK" : "FAIL");
  }
}

int
main(int argc, char *argv[])
{
  if (getpipeinfo(&st) < 0) {
    fprintf(2, "pipeinfo: getpipeinfo failed\n");
    exit(1);
  }

  if (argc == 1) {
    print_stats(&st);
    exit(0);
  }

  if (argc == 2 && strcmp(argv[1], "history") == 0) {
    int n = getpipehist(hist, PIPE_HIST_SIZE);
    if (n < 0) {
      fprintf(2, "pipeinfo: getpipehist failed\n");
      exit(1);
    }
    print_hist(n);
    exit(0);
  }

  if (argc == 2 && strcmp(argv[1], "report") == 0) {
    int n = getpipehist(hist, PIPE_HIST_SIZE);
    if (n < 0) {
      fprintf(2, "pipeinfo: getpipehist failed\n");
      exit(1);
    }
    printf("=======================================\n");
    printf("       PIPE MONITORING REPORT\n");
    printf("=======================================\n");
    print_stats(&st);
    printf("COMMUNICATION HISTORY (%d records)\n", n);
    print_hist(n);
    printf("=======================================\n");
    exit(0);
  }

  fprintf(2, "usage: pipeinfo [history|report]\n");
  exit(1);
}
