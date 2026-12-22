/***********************************/

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <htils/atomic_types.h>
#include <htils/basictypes.h>

#include <cheese/log.h>
#include <cheese/types.h>

/***********************************/

#define COLOR_RESET "\x1b[0m"
#define COLOR_DARK_RED "\x1b[31m"
#define COLOR_RED "\x1b[91m"
#define COLOR_GREEN "\x1b[32m"
#define COLOR_YELLOW "\x1b[33m"
#define COLOR_BLUE "\x1b[34m"
#define COLOR_CYAN "\x1b[36m"

#define CHEESE_LOG_HISTORY_SIZE 256

typedef struct {
  u64 hash;
  u64 count;
} cheese_log_entry_t;

static thread_local cheese_log_entry_t history[CHEESE_LOG_HISTORY_SIZE] = {0};
static thread_local u32 history_count = 0;
static thread_local u64 last_hash = 0;
static thread_local b32 line_active = false;
static thread_local char format_buf[4096] = {0};
static atomic_b32 log_atexit_once = false;

//
//
//

/**
 * @brief Hash a level and message pair for duplicate suppression.
 *
 * @param level The level string.
 * @param msg The formatted message.
 *
 * @return The hash.
 */

static u64 cheese_log_hash(const cstr *level, const cstr *msg) {
  u64 h = 0xcbf29ce484222325ULL;
  for (const cstr *p = level; *p; p++)
    h = (h ^ (u64)(u8)*p) * 0x100000001b3ULL;
  for (const cstr *p = msg; *p; p++)
    h = (h ^ (u64)(u8)*p) * 0x100000001b3ULL;
  return h;
}

//
//
//

/**
 * @brief Find the most recent history entry with the given hash.
 *
 * @param hash The hash to look for.
 *
 * @return The entry, or null.
 */

static cheese_log_entry_t *cheese_log_find(u64 hash) {
  for (u32 i = 0; i < history_count; i++) {
    if (history[i].hash == hash)
      return &history[i];
  }

  u32 idx = history_count;
  if (idx >= CHEESE_LOG_HISTORY_SIZE)
    idx = 0;

  history[idx].hash = hash;
  history[idx].count = 0;
  if (idx == history_count)
    history_count++;

  return &history[idx];
}

//
//
//

/**
 * @brief Flush the pending log line at process exit.
 */

static void cheese_log_atexit(void) {
  if (line_active) {
    fputc('\n', stderr);
    fflush(stderr);
    line_active = false;
  }
}

//
//
//

/**
 * @brief Register the one-time exit flush.
 */

static void cheese_log_register_atexit(void) { atexit(cheese_log_atexit); }

//
//
//

void cheese_log(cheese_log_level_t level, const cstr *fmt, ...) {
#ifndef CHEESE_DEBUG
  if (level == CHEESE_LOG_DEBUG)
    return;
#endif

  if (!atomic_exchange(&log_atexit_once, true))
    cheese_log_register_atexit();

  const cstr *level_str;
  switch (level) {
  case CHEESE_LOG_DEBUG:
    level_str = COLOR_CYAN "[DEBUG]" COLOR_RESET;
    break;
  case CHEESE_LOG_INFO:
    level_str = COLOR_CYAN "[INFO]" COLOR_RESET;
    break;
  case CHEESE_LOG_WARNING:
    level_str = COLOR_YELLOW "[WARN]" COLOR_RESET;
    break;
  case CHEESE_LOG_ERROR:
    level_str = COLOR_RED "[ERROR]" COLOR_RESET;
    break;
  case CHEESE_LOG_FATAL:
    level_str = COLOR_DARK_RED "[FATAL]" COLOR_RESET;
    break;
  default:
    level_str = "";
    break;
  }

  va_list args;
  va_start(args, fmt);
  vsnprintf(format_buf, sizeof(format_buf), fmt, args);
  va_end(args);

  u64 hash = cheese_log_hash(level_str, format_buf);
  cheese_log_entry_t *entry = cheese_log_find(hash);
  entry->count++;

  if (hash == last_hash && line_active) {
    if (entry->count >= 2) {
      char suffix[32];
      snprintf(suffix, sizeof(suffix), " [x%lu]", entry->count);
      fprintf(stderr, "\r[CHEESE] %s: %s%s", level_str, format_buf, suffix);
      fflush(stderr);
    }
    return;
  }

  char suffix[32] = "";
  if (entry->count > 1)
    snprintf(suffix, sizeof(suffix), " [x%lu]", entry->count);

  fprintf(stderr, "%s\r[CHEESE] %s: %s%s", line_active ? "\n" : "", level_str,
          format_buf, suffix);
  fflush(stderr);

  last_hash = hash;
  line_active = true;
}
