#ifndef CHEESE_LOG_H
#define CHEESE_LOG_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Write one log line to stderr.
 * @details Prefixes the line with a coloured level tag and flushes it.
 * @c CHEESE_LOG_DEBUG is dropped in a release build. Repeated identical lines
 * are coalesced by the history ring, so a log inside a draw path cannot flood
 * the terminal.
 *
 * @param level The severity, which selects the tag and colour.
 * @param fmt A printf format string.
 * @param ... The format's arguments.
 */
void cheese_log(cheese_log_level_t level, const cstr *fmt, ...);

//
//
//

#define cheese_log_debug(fmt, ...)                                             \
  cheese_log(CHEESE_LOG_DEBUG, fmt, ##__VA_ARGS__)
#define cheese_log_info(fmt, ...)                                              \
  cheese_log(CHEESE_LOG_INFO, fmt, ##__VA_ARGS__)
#define cheese_log_warning(fmt, ...)                                           \
  cheese_log(CHEESE_LOG_WARNING, fmt, ##__VA_ARGS__)
#define cheese_log_error(fmt, ...)                                             \
  cheese_log(CHEESE_LOG_ERROR, fmt, ##__VA_ARGS__)
#define cheese_log_fatal(fmt, ...)                                             \
  cheese_log(CHEESE_LOG_FATAL, fmt, ##__VA_ARGS__)

/**
 * @brief Log a warning once per call site.
 * @details Each expansion owns a block-scope flag, so the first time a given
 * call site hits it logs, and every later hit is silent - no per-frame spam.
 *
 * @param fmt The printf-style format string.
 * @param ... The format arguments.
 */
#define cheese_log_warn_once(fmt, ...)                                         \
  do {                                                                         \
    static b32 cheese_warned_once = false;                                     \
    if (!cheese_warned_once) {                                                 \
      cheese_warned_once = true;                                               \
      cheese_log(CHEESE_LOG_WARNING, fmt, ##__VA_ARGS__);                      \
    }                                                                          \
  } while (0)

#endif // !CHEESE_LOG_H
