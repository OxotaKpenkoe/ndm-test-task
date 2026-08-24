#include "util.h"

#include <stddef.h>
#include <stdio.h>

void print_escaped(const char *s) {
  for (size_t i = 0; s[i] != '\0'; i++) {
    if (s[i] == '\r') {
      fputs("\\r", stdout);
    } else if (s[i] == '\n') {
      fputs("\\n", stdout);
    } else {
      putchar(s[i]);
    }
  }
}
