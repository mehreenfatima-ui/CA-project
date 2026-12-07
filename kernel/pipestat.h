#define PIPE_HIST_SIZE 50
#define PIPE_OP_READ   1
#define PIPE_OP_WRITE  2
#define PIPE_ST_OK     0
#define PIPE_ST_FAIL   1

struct pipe_stats {
  int active_pipes;        // pipes currently open (not fully closed)
  int total_pipes_created; // ever created since boot
  int total_read_ops;      // successful reads (bytes > 0)
  int total_write_ops;     // successful writes (bytes > 0)
  int total_bytes_read;
  int total_bytes_written;
  int hist_count; // records currently stored (0..PIPE_HIST_SIZE)
  int failed_ops; // operations that returned -1
};

struct pipe_hist_rec {
  int pipe_id;
  int pid;
  int op; // PIPE_OP_READ / PIPE_OP_WRITE
  int bytes;
  int timestamp; // kernel ticks
  int status;    // PIPE_ST_OK / PIPE_ST_FAIL
};
