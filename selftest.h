#ifndef SELFTEST_H
#define SELFTEST_H

#include "dict.h"

/* Прогоняет проверки матчера, словаря, протокола, накопителя и эха.
 * Печатает только провалы плюс итоговую строку.
 * Возвращает число провалившихся проверок; 0 - всё прошло. */
int run_self_tests(const rule_t *rules, size_t rule_count);

#endif
