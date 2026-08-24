#include "match.h"

#include <stddef.h>

/* входит ли символ c в скобку, на которую указывает *p
 * сам *p на входе указывает на символ [ */
static bool match_bracket(const char **p, char c) {
  const char *q = *p + 1;
  bool matched = false;

  while (*q != ']' && *q != '\0') {
    if (c == *q) {
      matched = true;
    }
    q++;
  }

  if (*q != ']') {
    return false;
  }

  *p = q + 1;
  return matched;
}

/* сопоставить один символ текста c с одним элементом паттерна, начинающимся в *p */
static bool match_one(const char **p, char c) {
  if (**p == '[') {
    return match_bracket(p, c);
  }
  if (**p == '.' || **p == c) {
    (*p)++;
    return true;
  }
  return false;
}

bool wildcard_match(const char *pattern, const char *text) {
  const char *p = pattern;
  const char *t = text;
  const char *star_p = NULL;
  const char *star_t = NULL;

  while (*t != '\0') {
    if (*p == '*') {
      star_p = p;
      star_t = t;
      p++;
      continue;
    }

    const char *next_p = p;
    if (match_one(&next_p, *t)) {
      p = next_p;
      t++;
    } else if (star_p != NULL) {
      p = star_p + 1;
      t = ++star_t;
    } else {
      return false;
    }
  }

  while (*p == '*') {
    p++;
  }

  return *p == '\0';
}
