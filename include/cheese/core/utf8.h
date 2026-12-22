#ifndef CHEESE_CORE_UTF8_H
#define CHEESE_CORE_UTF8_H

/***********************************/

#include <htils/basictypes.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Decode one UTF-8 codepoint at a byte offset.
 * @details Validates continuation bytes, overlong forms, surrogate codepoints,
 * and values above U+10FFFF. A malformed or truncated sequence decodes as
 * U+FFFD and consumes one byte, so the walk always advances. If @p i is at or
 * past @p len, returns U+FFFD and consumes zero bytes.
 *
 * @param s The UTF-8 buffer.
 * @param len The buffer length in bytes.
 * @param i The byte offset to decode.
 * @param units Receives the bytes consumed, or null to skip it.
 *
 * @return The decoded codepoint, or U+FFFD for malformed input.
 */
u32 cheese_utf8_decode(const cstr *s, u32 len, u32 i, u32 *units);

//
//
//

/**
 * @brief Step to the next UTF-8 codepoint boundary.
 * @details Advances one codepoint using @ref cheese_utf8_decode, tolerating
 * malformed bytes (an invalid sequence advances a single byte) and clamping to
 * @p len.
 *
 * @param s The UTF-8 buffer.
 * @param len The buffer length in bytes.
 * @param i The current byte offset.
 *
 * @return The byte offset of the next codepoint, or @p len at the end.
 */
u32 cheese_utf8_next(const cstr *s, u32 len, u32 i);

//
//
//

/**
 * @brief Step back to the previous UTF-8 codepoint boundary.
 * @details Walks backward over continuation bytes, never reading before
 * @c s[0]. The buffer up to @p i is expected to be valid UTF-8; malformed
 * continuation bytes are tolerated by stopping at the first non-continuation.
 *
 * @param s The UTF-8 buffer.
 * @param i The current byte offset.
 *
 * @return The byte offset of the previous codepoint start.
 */
u32 cheese_utf8_prev(const cstr *s, u32 i);

//
//
//

/**
 * @brief Count the codepoints in a UTF-8 buffer.
 *
 * @param s The UTF-8 buffer.
 * @param len The buffer length in bytes.
 *
 * @return The number of codepoints.
 */
u32 cheese_utf8_count(const cstr *s, u32 len);

//
//
//

/**
 * @brief Byte offset of the @p cp-th codepoint.
 *
 * @param s The UTF-8 buffer.
 * @param len The buffer length in bytes.
 * @param cp The codepoint index.
 *
 * @return The byte offset, clamped to @p len.
 */
u32 cheese_utf8_offset(const cstr *s, u32 len, u32 cp);

//
//
//

/**
 * @brief Encode a codepoint as UTF-8.
 * @details Surrogate codepoints (U+D800..U+DFFF) and values above U+10FFFF
 * are substituted with U+FFFD, so @p out always receives valid UTF-8.
 *
 * @param cp The codepoint.
 * @param out A buffer of at least 4 bytes.
 *
 * @return The number of bytes written, `1..4`.
 */
u32 cheese_utf8_encode(u32 cp, char out[4]);

#endif // !CHEESE_CORE_UTF8_H
