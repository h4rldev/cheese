/***********************************/

#include <htils/basictypes.h>
#include <htils/math.h>

#include <cheese/core/utf8.h>
#include <cheese/types.h>

/***********************************/

u32 cheese_utf8_decode(const cstr *s, u32 len, u32 i, u32 *units) {
  if (units)
    *units = 0;
  if (!s || i >= len)
    return 0xFFFD;

  const u8 *b = (const u8 *)s + i;
  u32 avail = len - i;
  u32 lead = b[0];
  u32 need;
  u32 cp;
  u32 min;

  if (lead < 0x80) {
    if (units)
      *units = 1;
    return lead;
  }

  if ((lead & 0xE0) == 0xC0) {
    need = 1;
    cp = lead & 0x1F;
    min = 0x80;
  } else if ((lead & 0xF0) == 0xE0) {
    need = 2;
    cp = lead & 0x0F;
    min = 0x800;
  } else if ((lead & 0xF8) == 0xF0) {
    need = 3;
    cp = lead & 0x07;
    min = 0x10000;
  } else {
    if (units)
      *units = 1;
    return 0xFFFD;
  }

  if (1 + need > avail) {
    if (units)
      *units = 1;
    return 0xFFFD;
  }

  for (u32 k = 1; k <= need; k++) {
    if ((b[k] & 0xC0) != 0x80) {
      if (units)
        *units = 1;
      return 0xFFFD;
    }

    cp = (cp << 6) | (b[k] & 0x3F);
  }

  if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
    if (units)
      *units = 1;
    return 0xFFFD;
  }

  if (units)
    *units = need + 1;
  return cp;
}

u32 cheese_utf8_next(const cstr *s, u32 len, u32 i) {
  if (!s || i >= len)
    return len;

  u32 units = 0;
  cheese_utf8_decode(s, len, i, &units);
  if (units == 0)
    units = 1;
  return htils_min(i + units, len);
}

u32 cheese_utf8_prev(const cstr *s, u32 i) {
  if (!s || i == 0)
    return 0;

  i--;
  while (i > 0 && ((u8)s[i] & 0xC0) == 0x80)
    i--;
  return i;
}

u32 cheese_utf8_count(const cstr *s, u32 len) {
  u32 n = 0;
  for (u32 i = 0; i < len; i = cheese_utf8_next(s, len, i))
    n++;
  return n;
}

u32 cheese_utf8_offset(const cstr *s, u32 len, u32 cp) {
  u32 i = 0;
  while (cp > 0 && i < len) {
    i = cheese_utf8_next(s, len, i);
    cp--;
  }
  return i;
}

u32 cheese_utf8_encode(u32 cp, char out[4]) {
  if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
    cp = 0xFFFD;
  if (cp < 0x80) {
    out[0] = (char)cp;
    return 1;
  }
  if (cp < 0x800) {
    out[0] = (char)(0xC0 | (cp >> 6));
    out[1] = (char)(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = (char)(0xE0 | (cp >> 12));
    out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = (char)(0xF0 | (cp >> 18));
  out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
  out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
  out[3] = (char)(0x80 | (cp & 0x3F));
  return 4;
}
