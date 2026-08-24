#include "tty.h"

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

/* прикиндываемся типичным модемом с AT-командами */
#define TTY_BAUDRATE B115200

/* открывает устройство (O_RDWR | O_NOCTTY - не становится управляющим
 * терминалом) и сохраняет текущие termios в *orig для tty_restore.
 * Возвращает fd или -1 (perror вызван). */
static int tty_open(const char *path, struct termios *orig) {
  int fd = open(path, O_RDWR | O_NOCTTY);
  if (fd < 0) {
    perror("open");
    return -1;
  }

  if (tcgetattr(fd, orig) < 0) {
    perror("tcgetattr");
    close(fd);
    return -1;
  }

  return fd;
}

/* применяет raw-режим (TCSAFLUSH) на fd, отталкиваясь от *orig; *orig не
 * трогает, чтобы его можно было передать в tty_restore. 0/-1 (perror). */
static int tty_configure_raw(int fd, const struct termios *orig) {
  struct termios raw = *orig;

  /* IXON - глушит наши байты 0x11/0x13 как XON/XOFF; ICRNL/INLCR - подмена \r<->\n;
   * IGNCR - критично: иначе входящий \r, наш разделитель команд, тихо теряется;
   * ISTRIP/BRKINT/INPCK/PARMRK - паритет/ошибки линии, не нужны */
  raw.c_iflag &= ~(IXON | ICRNL | INLCR | IGNCR | ISTRIP | BRKINT | INPCK | PARMRK);

  /* OPOST - постобработка вывода (в т.ч. \n -> \r\n); фрейминг собираем сами */
  raw.c_oflag &= ~OPOST;

  /* ICANON - построчный режим; ECHO - конфликтует с нашим ATE0/1;
   * ISIG - не даёт байту 0x03 стать сигналом; IEXTEN - спецсимволы */
  raw.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);

  /* 8N1 явно, не по наследству от pty; CREAD - включить приёмник;
   * CLOCAL - не блокироваться на carrier detect и не словить SIGHUP */
  raw.c_cflag &= ~(CSIZE | PARENB | CSTOPB);
  raw.c_cflag |= CS8 | CREAD | CLOCAL;

  /* read() возвращается по первому байту, без таймаута и busy-loop */
  raw.c_cc[VMIN] = 1;
  raw.c_cc[VTIME] = 0;

  /* вместе со снятым PARENB, снятым CSTOPB и CS8 выше это даёт 115200 8N1 */
  if (cfsetispeed(&raw, TTY_BAUDRATE) < 0 || cfsetospeed(&raw, TTY_BAUDRATE) < 0) {
    perror("cfsetspeed");
    return -1;
  }

  if (tcsetattr(fd, TCSAFLUSH, &raw) < 0) {
    perror("tcsetattr(raw)");
    return -1;
  }

  return 0;
}

/* возвращает fd к *orig (TCSAFLUSH). 0/-1 (perror). */
static int tty_restore(int fd, const struct termios *orig) {
  if (tcsetattr(fd, TCSAFLUSH, orig) < 0) {
    perror("tcsetattr(restore)");
    return -1;
  }
  return 0;
}

Tty::Tty(const char *path) : fd_(-1), path_(path) {
  /* при неудаче fd_ остаётся -1, valid() это отразит; tty_open() уже
   * вызвал perror с причиной */
  fd_ = tty_open(path, &orig_);
}

int Tty::configure_raw() { return tty_configure_raw(fd_, &orig_); }

Tty::~Tty() {
  if (fd_ < 0) {
    return;
  }

  if (tty_restore(fd_, &orig_) < 0) {
    fprintf(stderr, "warning: failed to restore termios on %s\n", path_);
  } else {
    printf("original termios restored\n");
  }
  close(fd_);
}
