#include "at.h"

#include <stdio.h>
#include <string.h>

/* Оборачивает содержание ответа в AT-фрейминг. Пустое -> "\r\nOK\r\n"
 * напрямую; непустое -> "\r\n<содержание>\r\n\r\nOK\r\n" в state->answer.
 * Буфер живёт в состоянии сессии, а не в static - две сессии не мешали бы
 * друг другу, и время жизни ответа привязано к своему state */
static const char *frame_answer(server_state_t *state, const char *content) {
  if (content[0] == '\0') {
    return "\r\nOK\r\n";
  }

  snprintf(state->answer, sizeof(state->answer), "\r\n%s\r\n\r\nOK\r\n", content);
  return state->answer;
}

const char *process_line(const rule_t *rules, size_t rule_count, server_state_t *state,
                         const char *input) {
  if (strlen(input) >= MAX_COMMAND_LEN) {
    return AT_ERROR_RESPONSE;
  }

  char upper_input[MAX_COMMAND_LEN];
  strcpy(upper_input, input);
  str_toupper(upper_input);

  const char *answer = find_answer(rules, rule_count, upper_input);
  if (answer == NULL) {
    return AT_ERROR_RESPONSE;
  }

  if (strcmp(upper_input, "ATE0") == 0) {
    state->echo_enabled = false;
  } else if (strcmp(upper_input, "ATE1") == 0) {
    state->echo_enabled = true;
  }

  return frame_answer(state, answer);
}

at_feed_result_t at_feed(server_state_t *state, char byte) {
  if (byte == '\r') {
    if (state->overflowed) {
      state->overflowed = false;
      state->len = 0;
      return AT_FEED_OVERFLOW;
    }
    if (state->len == 0) {
      return AT_FEED_PENDING; /* пустая команда: \r\r или одинокий \r */
    }
    state->buf[state->len] = '\0';
    state->len = 0;
    return AT_FEED_COMMAND;
  }

  if (state->overflowed) {
    return AT_FEED_PENDING; /* добираем мусор до \r, он уже не нужен */
  }

  /* backspace стирает последний накопленный символ, 0x7F (DEL) тоже */
  if (byte == '\b' || byte == 0x7F) {
    if (state->len > 0) {
      state->len--;
    }
    return AT_FEED_PENDING;
  }

  if (byte == '\n' && state->len == 0) {
    return AT_FEED_PENDING; /* ведущий \n - хвост чужого \r\n, не часть команды */
  }

  if (state->len >= MAX_COMMAND_LEN - 1) {
    /* не влезло - вся команда мусор, отбрасываем целиком, не усекаем */
    state->overflowed = true;
    state->len = 0;
    return AT_FEED_PENDING;
  }

  state->buf[state->len++] = byte;
  return AT_FEED_PENDING;
}
