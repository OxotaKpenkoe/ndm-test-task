#include "dict.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "match.h"

/* (unsigned char) перед toupper обязателен на char со знаковым битом */
void str_toupper(char *s) {
  for (size_t i = 0; s[i] != '\0'; i++) {
    s[i] = (char)toupper((unsigned char)s[i]);
  }
}

/* true, если в pattern есть незакрытый '['.
 * Это ДИАГНОСТИКА автору словаря, а не защита матчера: матчер такой паттерн
 * переживает сам (не матчит, за границу строки не читает). Без warning'а
 * правило "ATE[01" молча не матчило бы никогда - ищи потом причину */
static bool has_unclosed_bracket(const char *pattern) {
  bool in_bracket = false;
  for (size_t i = 0; pattern[i] != '\0'; i++) {
    if (pattern[i] == '[') {
      in_bracket = true;
    } else if (pattern[i] == ']') {
      in_bracket = false;
    }
  }
  return in_bracket;
}

/* срезает \r и/или \n с конца строки */
static void chomp(char *s) {
  size_t len = strlen(s);
  while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
    s[--len] = '\0';
  }
}

/* разворачивает \r \n \\ в реальные байты */
static void unescape(char *s) {
  size_t i = 0;
  size_t j = 0;

  while (s[i] != '\0') {
    if (s[i] == '\\' && s[i + 1] != '\0') {
      char next = s[i + 1];
      if (next == 'r') {
        s[j++] = '\r';
        i += 2;
      } else if (next == 'n') {
        s[j++] = '\n';
        i += 2;
      } else if (next == '\\') {
        s[j++] = '\\';
        i += 2;
      } else {
        s[j++] = s[i];
        s[j++] = next;
        i += 2;
      }
    } else {
      s[j++] = s[i];
      i++;
    }
  }

  s[j] = '\0';
}

bool load_dict(const char *path, rule_t *rules, size_t *rule_count) {
  FILE *f = fopen(path, "r");
  if (f == NULL) {
    fprintf(stderr, "cannot open dictionary \"%s\": %s\n", path, strerror(errno));
    return false;
  }

  char line[1024];
  while (fgets(line, sizeof(line), f) != NULL) {
    chomp(line);

    if (line[0] == '\0' || line[0] == '#') {
      continue;
    }

    if (*rule_count >= MAX_RULES) {
      fprintf(stderr, "warning: too many rules, dropping: \"%s\"\n", line);
      continue;
    }

    char *sep = strchr(line, '|');
    if (sep == NULL) {
      fprintf(stderr, "warning: missing '|' delimiter, skipping: \"%s\"\n", line);
      continue;
    }
    *sep = '\0';
    const char *pattern_part = line;
    const char *answer_part = sep + 1;

    if (strlen(pattern_part) >= sizeof(rules[0].pattern)) {
      fprintf(stderr, "warning: pattern too long, skipping: \"%s\"\n", pattern_part);
      continue;
    }
    if (strlen(answer_part) >= sizeof(rules[0].answer)) {
      fprintf(stderr, "warning: answer too long, skipping rule for pattern \"%s\"\n", pattern_part);
      continue;
    }

    if (has_unclosed_bracket(pattern_part)) {
      fprintf(stderr, "warning: unclosed '[' in pattern, skipping: \"%s\"\n", pattern_part);
      continue;
    }

    strcpy(rules[*rule_count].pattern, pattern_part);
    strcpy(rules[*rule_count].answer, answer_part);
    str_toupper(rules[*rule_count].pattern);
    unescape(rules[*rule_count].answer);
    (*rule_count)++;
  }

  fclose(f);
  return true;
}

const char *find_answer(const rule_t *rules, size_t rule_count, const char *input) {
  for (size_t i = 0; i < rule_count; i++) {
    if (wildcard_match(rules[i].pattern, input)) {
      return rules[i].answer;
    }
  }
  return NULL;
}
