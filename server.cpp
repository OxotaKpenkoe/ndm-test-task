#include "server.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "at.h"
#include "tty.h"
#include "util.h"

#define READ_CHUNK_SIZE 64

static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig) {
  (void)sig;
  g_stop = 1;
}

static ssize_t write_all(int fd, const char *buf, size_t len) {
  size_t written = 0;
  while (written < len) {
    ssize_t n = write(fd, buf + written, len - written);
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      return -1;
    }
    if (n == 0) {
      errno = EIO;
      return -1;
    }
    written += (size_t)n;
  }
  return (ssize_t)written;
}

/* печатает замену символов в лог; command == NULL - команда отброшена по переполнению */
static void log_exchange(const char *command, const char *answer) {
  printf("command: ");
  if (command != NULL) {
    putchar('"');
    print_escaped(command);
    putchar('"');
  } else {
    printf("<too long, discarded>");
  }
  printf(" -> \"");
  print_escaped(answer);
  printf("\"\n");
  fflush(stdout);
}

int run_server(const rule_t *rules, size_t rule_count, const char *tty_path) {
  /* любой return ниже вызовет ~Tty() - восстановит termios, закроет fd
   * Работает, только если тут нет exit()/_exit() - они обходят деструкторы. */
  Tty tty(tty_path);
  if (!tty.valid()) {
    fprintf(stderr, "failed to open tty %s\n", tty_path);
    return 1;
  }
  if (tty.configure_raw() < 0) {
    fprintf(stderr, "failed to configure raw mode on %s\n", tty_path);
    return 1;
  }
  /* ISIG снят на fd устройства - байт 0x03 для нас просто данные, не
   * сигнал. SIGINT ниже - другой канал: сигнал процессу с ЕГО управляющего
   * терминала */

  const int fd = tty.fd();

  struct sigaction sa = {};
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0; /* без SA_RESTART - нужен EINTR из poll, а не автоматический рестарт */
  if (sigaction(SIGINT, &sa, NULL) < 0 || sigaction(SIGTERM, &sa, NULL) < 0) {
    perror("sigaction");
    return 1;
  }

  /* write() в закрытый канал шлёт SIGPIPE, который по умолчанию убивает
   * процесс мимо ~Tty(). Глушим - write() вернёт EPIPE.
   * sigaction, а не signal(): один API на все три сигнала. sa уже настроен
   * выше, для SIG_IGN пустой sa_mask и sa_flags = 0 - то, что нужно */
  sa.sa_handler = SIG_IGN;
  if (sigaction(SIGPIPE, &sa, NULL) < 0) {
    perror("sigaction(SIGPIPE)");
    return 1;
  }

  server_state_t state = {};
  state.echo_enabled = true;

  struct pollfd pfd = {};
  pfd.fd = fd;
  pfd.events = POLLIN;

  printf("listening on %s (raw mode, original termios saved; Ctrl-C to stop)\n", tty_path);

  int saved_errno = 0; /* причина аварийного выхода, если он случится */
  bool had_error = false;

  while (!g_stop) {
    int pr = poll(&pfd, 1, -1);
    if (pr < 0) {
      if (errno == EINTR) {
        continue; /* SIGINT/SIGTERM прервали poll */
      }
      saved_errno = errno;
      had_error = true;
      break;
    }

    if (pfd.revents & POLLNVAL) {
      /* fd закрыт или невалиден - читать нечего, выходим */
      fprintf(stderr, "poll: invalid fd\n");
      had_error = true;
      break;
    }

    if (!(pfd.revents & (POLLIN | POLLHUP | POLLERR))) {
      continue; /* разбудило чем-то не нашим */
    }

    char chunk[READ_CHUNK_SIZE];
    ssize_t n = read(fd, chunk, sizeof(chunk));

    if (n > 0) {
      bool byte_io_error = false;
      for (size_t i = 0; i < (size_t)n; i++) {
        char byte = chunk[i];
        if (state.echo_enabled && write_all(fd, &byte, 1) < 0) {
          saved_errno = errno;
          byte_io_error = true;
          break;
        }

        const char *command = NULL;
        const char *answer = NULL;

        switch (at_feed(&state, byte)) {
          case AT_FEED_COMMAND:
            command = state.buf;
            answer = process_line(rules, rule_count, &state, command);
            break;
          case AT_FEED_OVERFLOW:
            /* тот же ответ, что и на промах: хост ждёт финальный код, а не тишину */
            answer = AT_ERROR_RESPONSE;
            break;
          case AT_FEED_PENDING:
            break;
        }

        if (answer == NULL) {
          continue; /* команда ещё не собрана */
        }

        log_exchange(command, answer);
        if (write_all(fd, answer, strlen(answer)) < 0) {
          saved_errno = errno;
          byte_io_error = true;
          break;
        }
      }
      if (byte_io_error) {
        had_error = true;
        break;
      }
    } else if (n == 0) {
      printf("peer closed (EOF)\n"); /* штатное закрытие - had_error остаётся false */
      break;
    } else {
      /* n < 0 */
      if (errno == EINTR) {
        continue;
      }
      saved_errno = errno;
      had_error = true;
      break;
    }
  }

  if (g_stop) {
    printf("[signal received, exiting]\n");
  } else if (had_error) {
    /* errno сохраняем сейчас: ~Tty() ниже сам может вызвать tcsetattr/close
     * и перезаписать errno раньше, чем мы его выведем */
    fprintf(stderr, "stopped due to I/O error: %s\n", strerror(saved_errno));
  }

  return had_error ? 1 : 0;
}
