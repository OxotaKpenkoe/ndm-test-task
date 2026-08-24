#ifndef TTY_H
#define TTY_H

#include <termios.h>

class Tty {
 public:
  explicit Tty(const char *path);

  Tty(const Tty &) = delete;
  Tty &operator=(const Tty &) = delete;

  ~Tty();

  bool valid() const { return fd_ >= 0; }

  /* оборачивает tty_configure_raw() на fd_. Вызывать только когда valid(). */
  int configure_raw();

  int fd() const { return fd_; }

 private:
  int fd_;
  struct termios orig_;
  const char *path_;
};

#endif
