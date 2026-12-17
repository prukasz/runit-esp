/**
 * @file host_log.c
 * @brief ESP-IDF's logging on the host (esp_log.h), with every line kept for the test to read (host_log.h).
 *
 * A line passes the build-time filter in the macros (LOG_LOCAL_LEVEL) and the run-time filter here (the tag's level).
 * Then it is kept, and handed whole to the vprintf function ("<letter> (<ms>) <tag>: <text>\n"), as on the board.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "host_internal.h"
#include "host_log.h"
#include "host_test.h"

#define HOST_LOG_TAGS     32  /**< tags with a level of their own */
#define HOST_LOG_HEX_LINE 16  /**< bytes per line of a hex dump */

#ifdef CONFIG_LOG_DEFAULT_LEVEL
#define HOST_LOG_DEFAULT_LEVEL ((esp_log_level_t)CONFIG_LOG_DEFAULT_LEVEL)
#else
#define HOST_LOG_DEFAULT_LEVEL ESP_LOG_INFO
#endif

/** @brief A tag with a level of its own. */
typedef struct {
  char tag[HOST_LOG_TAG_LEN];  /**< the tag */
  esp_log_level_t level;       /**< its level */
} tag_level_t;

static host_log_line_t s_lines[HOST_LOG_LINES];
static size_t s_count;
static size_t s_dropped;
static tag_level_t s_tags[HOST_LOG_TAGS];
static size_t s_tag_count;
static esp_log_level_t s_default_level = HOST_LOG_DEFAULT_LEVEL;
static bool s_echo;
static bool s_echo_read;   /* HOST_LOG_ECHO was read */

/** @brief Whether the default vprintf function prints: host_log_echo, else HOST_LOG_ECHO=1 in the environment. */
static bool echo_on(void) {
  if (!s_echo_read) {
    s_echo_read = true;
    const char* env = getenv("HOST_LOG_ECHO");
    s_echo = env != NULL && strcmp(env, "1") == 0;
  }
  return s_echo;
}

/** @brief The default vprintf function: stderr when echo is on, nothing otherwise. */
static int console_vprintf(const char* format, va_list args) {
  return echo_on() ? vfprintf(stderr, format, args) : 0;
}

static vprintf_like_t s_vprintf = console_vprintf;

/* ---- levels ----------------------------------------------------------------------------------------------------- */

void esp_log_level_set(const char* tag, esp_log_level_t level) {
  if (tag == NULL) {
    return;
  }
  if (strcmp(tag, "*") == 0) {
    s_default_level = level;
    s_tag_count = 0;
    return;
  }
  for (size_t i = 0; i < s_tag_count; i++) {
    if (strcmp(s_tags[i].tag, tag) == 0) {
      s_tags[i].level = level;
      return;
    }
  }
  if (s_tag_count == HOST_LOG_TAGS) {
    host_fail("esp_log_level_set: more than %d tags with a level of their own", HOST_LOG_TAGS);
  }
  snprintf(s_tags[s_tag_count].tag, HOST_LOG_TAG_LEN, "%s", tag);
  s_tags[s_tag_count].level = level;
  s_tag_count++;
}

esp_log_level_t esp_log_level_get(const char* tag) {
  for (size_t i = 0; tag != NULL && i < s_tag_count; i++) {
    if (strcmp(s_tags[i].tag, tag) == 0) {
      return s_tags[i].level;
    }
  }
  return s_default_level;
}

vprintf_like_t esp_log_set_vprintf(vprintf_like_t func) {
  const vprintf_like_t before = s_vprintf;
  s_vprintf = func;
  return before;
}

/* ---- writing ---------------------------------------------------------------------------------------------------- */

uint32_t esp_log_timestamp(void) {
  return (uint32_t)((uint64_t)xTaskGetTickCount() * 1000u / configTICK_RATE_HZ);
}

uint32_t esp_log_early_timestamp(void) {
  return esp_log_timestamp();
}

/** @brief The letter a level prints as. */
static char level_letter(esp_log_level_t level) {
  static const char letters[] = {'N', 'E', 'W', 'I', 'D', 'V'};
  return (level >= 0 && level < ESP_LOG_MAX) ? letters[level] : '?';
}

/** @brief Hands a line to the vprintf function, which takes a va_list. */
static int call_vprintf(vprintf_like_t func, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const int n = func(format, args);
  va_end(args);
  return n;
}

void esp_log_writev(esp_log_level_t level, const char* tag, const char* format, va_list args) {
  if (tag == NULL) {
    tag = "";
  }
  if (level == ESP_LOG_NONE || level > esp_log_level_get(tag)) {
    return;
  }
  char text[HOST_LOG_TEXT_LEN];
  vsnprintf(text, sizeof text, format, args);
  size_t len = strlen(text);
  while (len > 0 && (text[len - 1] == '\n' || text[len - 1] == '\r')) {
    text[--len] = '\0';
  }
  if (s_count < HOST_LOG_LINES) {
    host_log_line_t* line = &s_lines[s_count++];
    line->level = level;
    snprintf(line->tag, sizeof line->tag, "%s", tag);
    memcpy(line->text, text, len + 1);
  } else {
    s_dropped++;
  }
  if (s_vprintf != NULL) {
    (void)call_vprintf(s_vprintf, "%c (%lu) %s: %s\n", level_letter(level), (unsigned long)esp_log_timestamp(), tag,
                       text);
  }
}

void esp_log_write(esp_log_level_t level, const char* tag, const char* format, ...) {
  va_list args;
  va_start(args, format);
  esp_log_writev(level, tag, format, args);
  va_end(args);
}

void esp_log_buffer_hex_internal(const char* tag, const void* buffer, uint16_t buff_len, esp_log_level_t level) {
  const uint8_t* bytes = buffer;
  for (uint16_t at = 0; at < buff_len; at += HOST_LOG_HEX_LINE) {
    char line[HOST_LOG_HEX_LINE * 3 + 1];
    size_t n = 0;
    for (uint16_t i = at; i < buff_len && i < at + HOST_LOG_HEX_LINE; i++) {
      n += (size_t)snprintf(&line[n], sizeof line - n, i == at ? "%02x" : " %02x", bytes[i]);
    }
    esp_log_write(level, tag, "%s", line);
  }
}

/* ---- what the test reads ---------------------------------------------------------------------------------------- */

size_t host_log_count(void) {
  return s_count;
}

size_t host_log_count_level(esp_log_level_t level) {
  size_t n = 0;
  for (size_t i = 0; i < s_count; i++) {
    n += s_lines[i].level == level;
  }
  return n;
}

size_t host_log_dropped(void) {
  return s_dropped;
}

const host_log_line_t* host_log_at(size_t i) {
  return i < s_count ? &s_lines[i] : NULL;
}

const host_log_line_t* host_log_find(const char* tag, const char* needle) {
  for (size_t i = 0; i < s_count; i++) {
    if ((tag == NULL || strcmp(s_lines[i].tag, tag) == 0) && strstr(s_lines[i].text, needle) != NULL) {
      return &s_lines[i];
    }
  }
  return NULL;
}

void host_log_clear(void) {
  s_count = 0;
  s_dropped = 0;
}

void host_log_echo(bool on) {
  s_echo_read = true;
  s_echo = on;
}

void host_log_reset(void) {
  host_log_clear();
  s_tag_count = 0;
  s_default_level = HOST_LOG_DEFAULT_LEVEL;
}
