#ifndef DICT_H
#define DICT_H

#include <stddef.h>

#define MAX_RULES 64
#define MAX_PATTERN_LEN 64
#define MAX_ANSWER_LEN 256
#define MAX_COMMAND_LEN 256

typedef struct {
  char pattern[MAX_PATTERN_LEN];
  char answer[MAX_ANSWER_LEN];
} rule_t;

bool load_dict(const char *path, rule_t *rules, size_t *rule_count);

void str_toupper(char *s);

/* первое совпадение по порядку правил; NULL, если ни одно не подошло.
 * input должен быть уже приведён к верхнему регистру */
const char *find_answer(const rule_t *rules, size_t rule_count, const char *input);

#endif
