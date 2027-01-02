#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <moonbit.h>
#include "stub_abi.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int32_t pty_parse_nul_argv(moonbit_bytes_t nul_sep_argv,
                                  int32_t argv_bytes_len, int32_t argc,
                                  char ***out_argv) {
  if (argc <= 0 || argv_bytes_len <= 0 ||
      argv_bytes_len > Moonbit_array_length(nul_sep_argv)) {
    return -EINVAL;
  }
  char **argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
  if (argv == NULL) {
    return -ENOMEM;
  }
  const uint8_t *src = (const uint8_t *)nul_sep_argv;
  int32_t pos = 0;
  for (int32_t i = 0; i < argc; i++) {
    if (pos >= argv_bytes_len) {
      free(argv);
      return -EINVAL;
    }
    int32_t start = pos;
    while (pos < argv_bytes_len && src[pos] != 0) {
      pos++;
    }
    if (pos >= argv_bytes_len) {
      free(argv);
      return -EINVAL;
    }
    argv[i] = (char *)(src + start);
    pos++;
  }
  argv[argc] = NULL;
  *out_argv = argv;
  return 0;
}

static int pty_move_fd_above_stdio(int *fd) {
  if (*fd < 0 || *fd > STDERR_FILENO) {
    return 0;
  }
  int moved = fcntl(*fd, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
  if (moved < 0) {
    return -errno;
  }
  close(*fd);
  *fd = moved;
  return 0;
}

static void pty_child_report_err_and_exit(int err_fd, int err) {
  ssize_t ignored = write(err_fd, &err, sizeof(err));
  (void)ignored;
  close(err_fd);
  _exit(127);
}

/* Minimal POSIX.1-2008 PTY spawn (no -lutil). Read/write/resize/wait/kill/close
 * live in pure MoonBit (`pty.gmbt`) over `graft-contrib/unix/{io,process}`. */
MOONBIT_FFI_EXPORT
int32_t mbt_pty_spawn_raw(moonbit_bytes_t nul_sep_argv, int32_t argv_bytes_len,
                          int32_t argc, moonbit_bytes_t cwd_bytes,
                          int32_t cwd_len, int32_t cols, int32_t rows,
                          int32_t *out_master_fd, int32_t *out_pid) {
  *out_master_fd = -1;
  *out_pid = -1;
  if (cols <= 0 || rows <= 0 || cols > 65535 || rows > 65535) {
    return -EINVAL;
  }
  if (cwd_len < 0 || cwd_len > Moonbit_array_length(cwd_bytes)) {
    return -EINVAL;
  }
  char **argv = NULL;
  int32_t parse_rc =
      pty_parse_nul_argv(nul_sep_argv, argv_bytes_len, argc, &argv);
  if (parse_rc != 0) {
    return parse_rc;
  }

  char *cwd_copy = NULL;
  if (cwd_len > 0) {
    cwd_copy = (char *)malloc((size_t)cwd_len + 1);
    if (cwd_copy == NULL) {
      free(argv);
      return -ENOMEM;
    }
    memcpy(cwd_copy, (const char *)cwd_bytes, (size_t)cwd_len);
    cwd_copy[cwd_len] = '\0';
  }

  int master = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
  if (master < 0) {
    int err = errno;
    free(cwd_copy);
    free(argv);
    return -err;
  }
  if (grantpt(master) != 0 || unlockpt(master) != 0) {
    int err = errno != 0 ? errno : EIO;
    close(master);
    free(cwd_copy);
    free(argv);
    return -err;
  }
  char slave_name[128];
  if (ptsname_r(master, slave_name, sizeof(slave_name)) != 0) {
    int err = errno != 0 ? errno : EIO;
    close(master);
    free(cwd_copy);
    free(argv);
    return -err;
  }

  struct winsize ws;
  memset(&ws, 0, sizeof(ws));
  ws.ws_col = (unsigned short)cols;
  ws.ws_row = (unsigned short)rows;
  (void)ioctl(master, TIOCSWINSZ, &ws);

  int err_pipe[2] = {-1, -1};
  if (pipe2(err_pipe, O_CLOEXEC) != 0) {
    int err = errno;
    close(master);
    free(cwd_copy);
    free(argv);
    return -err;
  }

  pid_t pid = fork();
  if (pid < 0) {
    int err = errno;
    close(err_pipe[0]);
    close(err_pipe[1]);
    close(master);
    free(cwd_copy);
    free(argv);
    return -err;
  }

  if (pid == 0) {
    close(master);
    close(err_pipe[0]);
    int move_rc = pty_move_fd_above_stdio(&err_pipe[1]);
    if (move_rc != 0) {
      pty_child_report_err_and_exit(err_pipe[1], -move_rc);
    }
    if (setsid() < 0) {
      pty_child_report_err_and_exit(err_pipe[1], errno);
    }
    int slave = open(slave_name, O_RDWR);
    if (slave < 0) {
      pty_child_report_err_and_exit(err_pipe[1], errno);
    }
    if (ioctl(slave, TIOCSCTTY, 0) < 0) {
      int err = errno;
      close(slave);
      pty_child_report_err_and_exit(err_pipe[1], err);
    }
    (void)ioctl(slave, TIOCSWINSZ, &ws);
    if (dup2(slave, STDIN_FILENO) < 0 || dup2(slave, STDOUT_FILENO) < 0 ||
        dup2(slave, STDERR_FILENO) < 0) {
      int err = errno;
      close(slave);
      pty_child_report_err_and_exit(err_pipe[1], err);
    }
    if (slave > STDERR_FILENO) {
      close(slave);
    }
    if (cwd_copy != NULL && chdir(cwd_copy) != 0) {
      pty_child_report_err_and_exit(err_pipe[1], errno);
    }
    signal(SIGPIPE, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGINT, SIG_DFL);
    execvp(argv[0], argv);
    pty_child_report_err_and_exit(err_pipe[1], errno);
  }

  close(err_pipe[1]);
  free(cwd_copy);
  free(argv);

  int child_err = 0;
  ssize_t er = 0;
  do {
    er = read(err_pipe[0], &child_err, sizeof(child_err));
  } while (er < 0 && errno == EINTR);
  close(err_pipe[0]);

  if (er == (ssize_t)sizeof(child_err) && child_err != 0) {
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    close(master);
    return -child_err;
  }

  int flags = fcntl(master, F_GETFL, 0);
  if (flags < 0 || fcntl(master, F_SETFL, flags | O_NONBLOCK) < 0) {
    int err = errno;
    close(master);
    (void)kill(-pid, SIGKILL);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return -err;
  }

  *out_master_fd = (int32_t)master;
  *out_pid = (int32_t)pid;
  return 0;
}
