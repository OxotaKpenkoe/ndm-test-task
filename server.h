#ifndef SERVER_H
#define SERVER_H

#include "dict.h"

/* открывает tty_path, настраивает raw-режим и обработчики SIGINT/SIGTERM, гоняет
 * poll-цикл read -> at_feed -> process_line -> write до сигнала или ошибки I/O/EOF;
 * восстанавливает termios и закрывает fd перед выходом в любом случае.
 * Возвращает 0 при чистом завершении (сигнал или штатный EOF), 1 при ошибке I/O. */
int run_server(const rule_t *rules, size_t rule_count, const char *tty_path);

#endif
