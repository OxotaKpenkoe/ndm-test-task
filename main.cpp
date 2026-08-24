#include <stdio.h>
#include <string.h>

#include "dict.h"
#include "selftest.h"
#include "server.h"

#define DEFAULT_DICT_PATH "expect.txt"

static void print_usage(const char *prog) {
  fprintf(stderr,
          "usage: %s <tty-device> [dict-file]   serve AT commands on a tty\n"
          "       %s --selftest [dict-file]     run self-tests and exit\n"
          "\n"
          "dict-file defaults to \"%s\"\n",
          prog, prog, DEFAULT_DICT_PATH);
}

int main(int argc, char *argv[]) {
  if (argc < 2 || argc > 3) {
    print_usage(argv[0]);
    return 1;
  }

  const bool selftest_mode = (strcmp(argv[1], "--selftest") == 0);
  const char *dict_path = (argc == 3) ? argv[2] : DEFAULT_DICT_PATH;

  rule_t rules[MAX_RULES];
  size_t rule_count = 0;

  /* сообщение об ошибке печатает сам load_dict - там свежий errno и известен путь */
  if (!load_dict(dict_path, rules, &rule_count)) {
    return 1;
  }
  printf("loaded %zu rules from \"%s\"\n", rule_count, dict_path);

  if (selftest_mode) {
    return run_self_tests(rules, rule_count) == 0 ? 0 : 1;
  }

  return run_server(rules, rule_count, argv[1]);
}
