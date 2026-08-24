#include "selftest.h"

#include <stdio.h>
#include <string.h>

#include "at.h"
#include "match.h"
#include "util.h"

static int g_checks = 0;
static int g_fails = 0;

/* печатает пару got/expected с видимыми \r \n - иначе расхождение в фрейминге
 * не разглядеть */
static void report_strings(const char *got, const char *expected) {
  printf("        got      \"");
  print_escaped(got);
  printf("\"\n        expected \"");
  print_escaped(expected);
  printf("\"\n");
}

/* --- проверки протокола --------------------------------------------------- */

static void check_answer(const rule_t *rules, size_t rule_count, server_state_t *state,
                         const char *input, const char *expected) {
  const char *got = process_line(rules, rule_count, state, input);
  g_checks++;
  if (strcmp(got, expected) == 0) {
    return;
  }
  g_fails++;
  printf("FAIL  process_line(\"%s\")\n", input);
  report_strings(got, expected);
}

static void check_echo_flag(const char *label, bool got, bool expected) {
  g_checks++;
  if (got == expected) {
    return;
  }
  g_fails++;
  printf("FAIL  %s: echo_enabled=%d, expected %d\n", label, got, expected);
}

/* --- проверки матчера ----------------------------------------------------- */

static void check_match(const char *pattern, const char *text, bool expected) {
  bool got = wildcard_match(pattern, text);
  g_checks++;
  if (got == expected) {
    return;
  }
  g_fails++;
  printf("FAIL  wildcard_match(\"%s\", \"%s\") = %s, expected %s\n", pattern, text,
         got ? "true" : "false", expected ? "true" : "false");
}

/* --- проверки накопителя at_feed ------------------------------------------ */

/* извлечённые команды склеиваются через '|': сравнить одну строку проще,
 * чем городить сравнение массива строк */
static void check_feed(const char *label, const char *input, const char *expected) {
  server_state_t state = {};
  char joined[512];
  size_t len = 0;
  joined[0] = '\0';

  for (size_t i = 0; input[i] != '\0'; i++) {
    if (at_feed(&state, input[i]) != AT_FEED_COMMAND) {
      continue;
    }
    if (len > 0 && len + 1 < sizeof(joined)) {
      joined[len++] = '|';
    }
    for (size_t j = 0; state.buf[j] != '\0' && len + 1 < sizeof(joined); j++) {
      joined[len++] = state.buf[j];
    }
    joined[len] = '\0';
  }

  g_checks++;
  if (strcmp(joined, expected) == 0) {
    return;
  }
  g_fails++;
  printf("FAIL  at_feed: %s\n", label);
  report_strings(joined, expected);
}

static const char *feed_result_name(at_feed_result_t r) {
  switch (r) {
    case AT_FEED_PENDING:
      return "PENDING";
    case AT_FEED_COMMAND:
      return "COMMAND";
    case AT_FEED_OVERFLOW:
      return "OVERFLOW";
  }
  return "?";
}

/* результат последнего скормленного байта - им at_feed сообщает о переполнении */
static void check_feed_result(const char *label, const char *input, at_feed_result_t expected) {
  server_state_t state = {};
  at_feed_result_t got = AT_FEED_PENDING;

  for (size_t i = 0; input[i] != '\0'; i++) {
    got = at_feed(&state, input[i]);
  }

  g_checks++;
  if (got == expected) {
    return;
  }
  g_fails++;
  printf("FAIL  at_feed: %s -> %s, expected %s\n", label, feed_result_name(got),
         feed_result_name(expected));
}

/* --- проверки эха --------------------------------------------------------- */

/* прогоняет вход побайтно, зеркаля байты в sink, пока echo_enabled - тот же
 * порядок действий, что и в цикле сервера */
static void check_echo(const rule_t *rules, size_t rule_count, const char *label, bool start_echo,
                       const char *input, const char *expected) {
  server_state_t state = {};
  state.echo_enabled = start_echo;

  char sink[256];
  size_t len = 0;

  for (size_t i = 0; input[i] != '\0'; i++) {
    if (state.echo_enabled && len + 1 < sizeof(sink)) {
      sink[len++] = input[i];
    }
    if (at_feed(&state, input[i]) == AT_FEED_COMMAND) {
      (void)process_line(rules, rule_count, &state, state.buf);
    }
  }
  sink[len] = '\0';

  g_checks++;
  if (strcmp(sink, expected) == 0) {
    return;
  }
  g_fails++;
  printf("FAIL  echo: %s\n", label);
  report_strings(sink, expected);
}

/* -------------------------------------------------------------------------- */

int run_self_tests(const rule_t *rules, size_t rule_count) {
  g_checks = 0;
  g_fails = 0;

  printf("--- self-tests ---\n");

  const char *ok = "\r\nOK\r\n";
  const char *error = "\r\nERROR\r\n";
  const char *ati =
      "\r\nManufacturer: ACME Wireless\r\n"
      "Model: AT-SIM-EMU\r\nRevision: 1.0.0\r\n\r\nOK\r\n";
  const char *cops = "\r\n+COPS: 0,0,\"ACME Mobile\"\r\n\r\nOK\r\n";

  server_state_t state = {};
  state.echo_enabled = true;

  /* базовый набор команд из ТЗ: AT, ATE[01], ATI, AT+COPS, AT+CPIN */
  check_answer(rules, rule_count, &state, "AT", ok);
  check_answer(rules, rule_count, &state, "ATE0", ok);
  check_answer(rules, rule_count, &state, "ATE1", ok);
  check_answer(rules, rule_count, &state, "ATI", ati);
  check_answer(rules, rule_count, &state, "AT+COPS", ok);
  check_answer(rules, rule_count, &state, "AT+CPIN", ok);

  /* формы запроса и присвоения */
  check_answer(rules, rule_count, &state, "AT+COPS?", cops);
  check_answer(rules, rule_count, &state, "AT+COPS=?",
               "\r\n+COPS: (2,\"ACME Mobile\",\"ACME\",\"25099\"),,(0-4),(0-2)\r\n\r\nOK\r\n");
  check_answer(rules, rule_count, &state, "AT+COPS=0,0,\"ACME Mobile\"", ok);
  check_answer(rules, rule_count, &state, "AT+CPIN?", "\r\n+CPIN: READY\r\n\r\nOK\r\n");
  check_answer(rules, rule_count, &state, "AT+CPIN=1234", ok);

  /* регистр входа значения не имеет */
  check_answer(rules, rule_count, &state, "ati", ati);
  check_answer(rules, rule_count, &state, "At+Cops?", cops);

  /* неизвестная команда -> ERROR */
  check_answer(rules, rule_count, &state, "HELLO", error);
  check_answer(rules, rule_count, &state, "AT+ZZZ", error);
  check_answer(rules, rule_count, &state, "ATE", error);
  check_answer(rules, rule_count, &state, "ATE2", error);

  /* ATE0/ATE1 переключают echo_enabled; промах состояние не трогает */
  check_answer(rules, rule_count, &state, "ATE0", ok);
  check_echo_flag("after ATE0", state.echo_enabled, false);
  check_answer(rules, rule_count, &state, "ATE1", ok);
  check_echo_flag("after ATE1", state.echo_enabled, true);
  check_answer(rules, rule_count, &state, "ate0", ok);
  check_echo_flag("after lowercase ate0", state.echo_enabled, false);
  check_answer(rules, rule_count, &state, "AT+ZZZ", error);
  check_echo_flag("ERROR leaves echo untouched", state.echo_enabled, false);

  /* вход длиннее MAX_COMMAND_LEN -> ERROR, без переполнения буфера */
  char too_long[MAX_COMMAND_LEN + 50];
  memset(too_long, 'A', sizeof(too_long) - 1);
  too_long[sizeof(too_long) - 1] = '\0';
  check_answer(rules, rule_count, &state, too_long, error);

  char too_long_line[sizeof(too_long) + 1];
  snprintf(too_long_line, sizeof(too_long_line), "%s\r", too_long);

  /* накопитель: граница команды - \r */
  check_feed("single command", "ATI\r", "ATI");
  check_feed("two commands in one stream", "ATI\rATE0\r", "ATI|ATE0");
  check_feed("empty commands are skipped", "\r\r", "");
  check_feed("leading \\n is dropped", "\r\nATI\r", "ATI");
  check_feed("unterminated command is not emitted", "ATI", "");

  /* BS и DEL стирают последний символ, на пустом буфере безвредны */
  check_feed("backspace erases last char", "ATII\b\r", "ATI");
  check_feed("DEL erases last char too", "ATII\x7f\r", "ATI");
  check_feed("backspace on empty buffer is harmless", "\bATI\r", "ATI");
  check_feed("backspace erases repeatedly", "ATIXY\b\b\r", "ATI");
  check_feed("overflowed command is not emitted", too_long_line, "");

  /* переполнение сообщается отдельным результатом - сервер отвечает на него
   * ERROR, а не молчанием (хост ждёт финальный код) */
  check_feed_result("complete command", "ATI\r", AT_FEED_COMMAND);
  check_feed_result("partial command", "AT", AT_FEED_PENDING);
  check_feed_result("overflow reported on \\r", too_long_line, AT_FEED_OVERFLOW);

  /* эхо */
  check_echo(rules, rule_count, "echo on mirrors every byte", true, "ATI\r", "ATI\r");
  check_echo(rules, rule_count, "ATE0 stops echo after the command", true, "ATE0\rATI\r", "ATE0\r");
  check_echo(rules, rule_count, "ATE1 starts echo after the command", false, "ATE1\rATI\r",
             "ATI\r");

  /* матчер: точка - один любой символ */
  check_match("A.C", "ABC", true);
  check_match("A.C", "AC", false);

  /* матчер: звёздочка - ноль или больше любых символов */
  check_match("A*E", "AE", true);
  check_match("A*E", "AbE", true);
  check_match("A*E", "AbcdE", true);
  check_match("A*E", "AbcdEx", false);
  check_match("*", "", true);
  check_match("AT+COPS=*", "AT+COPS=0,0,\"X\"", true);

  /* матчер: скобки - один из перечисленных символов */
  check_match("ATE[01]", "ATE0", true);
  check_match("ATE[01]", "ATE1", true);
  check_match("ATE[01]", "ATE2", false);
  check_match("ATE[01]", "ATE,", false); /* в [1,0] запятая была бы литеральной */
  check_match("A[059]C", "A5C", true);
  check_match("[01]", "", false);
  check_match("A[01", "A0", false); /* незакрытый '[': не матчим и не читаем за границу */

  if (g_fails == 0) {
    printf("%d checks, all passed\n", g_checks);
  } else {
    printf("\n%d checks, %d failed\n", g_checks, g_fails);
  }
  return g_fails;
}
