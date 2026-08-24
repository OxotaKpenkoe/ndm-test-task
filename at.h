#ifndef AT_H
#define AT_H

#include "dict.h"

/* Ответ на команду, которую не удалось принять. Не запись словаря, а поведение
 * "не найдена / не разобрана", поэтому зашит в код, а не в expect.txt */
#define AT_ERROR_RESPONSE "\r\nERROR\r\n"

/* фрейминг добавляет к содержанию 10 байт ("\r\n" + "\r\n\r\nOK\r\n") плюс '\0' */
#define AT_ANSWER_BUF_SIZE (MAX_ANSWER_LEN + 16)

/* состояние протокола, живёт между вызовами process_line/at_feed */
typedef struct {
  bool echo_enabled;
  char buf[MAX_COMMAND_LEN];
  size_t len;
  bool overflowed;
  char answer[AT_ANSWER_BUF_SIZE]; /* сюда собирается фрейминг ответа */
} server_state_t;

/* Возвращаемая строка валидна до следующего process_line С ТЕМ ЖЕ state:
 * непустые ответы собираются в state->answer: своё состояние на сессию -
 * свой буфер, общего между сессиями нет. */
const char *process_line(const rule_t *rules, size_t rule_count, server_state_t *state,
                         const char *input);

typedef enum {
  AT_FEED_PENDING, /* байт принят, команда ещё не завершена */
  AT_FEED_COMMAND, /* команда готова: лежит в state->buf, без \r, с '\0' */
  AT_FEED_OVERFLOW, /* команда не влезла в буфер и отброшена целиком */
} at_feed_result_t;

/* Дописывает один байт в буфер накопления; граница команды - символ \r.
 *
 * state->buf при AT_FEED_COMMAND валиден только до следующего вызова at_feed:
 * дальше туда пишется уже новая команда. Читать сразу.
 *
 * Усечённое содержимое наверх не отдаётся никогда: что-то вроде "AT+COPS=AAA…"
 * сматчил бы AT+COPS=* и переполнение молча стало бы валидной командой. */
at_feed_result_t at_feed(server_state_t *state, char byte);

#endif
