/***********************************/

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/utf8.h>

/***********************************/

int main(void) {
  const cstr *valid = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
  u32 len = (u32)strlen(valid);
  u32 units = 0;

  assert(cheese_utf8_decode(valid, len, 0, &units) == 'A' && units == 1);
  assert(cheese_utf8_decode(valid, len, 1, &units) == 0xE9 && units == 2);
  assert(cheese_utf8_decode(valid, len, 3, &units) == 0x20AC && units == 3);
  assert(cheese_utf8_decode(valid, len, 6, &units) == 0x1F600 && units == 4);
  assert(cheese_utf8_decode(valid, len, len, &units) == 0xFFFD && units == 0);
  assert(cheese_utf8_count(valid, len) == 4);
  assert(cheese_utf8_next(valid, len, 0) == 1);
  assert(cheese_utf8_next(valid, len, 1) == 3);
  assert(cheese_utf8_next(valid, len, 3) == 6);
  assert(cheese_utf8_next(valid, len, 6) == 10);
  assert(cheese_utf8_prev(valid, 10) == 6);
  assert(cheese_utf8_prev(valid, 6) == 3);
  assert(cheese_utf8_prev(valid, 3) == 1);
  assert(cheese_utf8_offset(valid, len, 2) == 3);

  const cstr *cont = "\x80";
  assert(cheese_utf8_decode(cont, 1, 0, &units) == 0xFFFD && units == 1);

  const cstr *trunc = "\xE2\x82";
  assert(cheese_utf8_decode(trunc, 2, 0, &units) == 0xFFFD && units == 1);
  assert(cheese_utf8_next(trunc, 2, 0) == 1);

  const cstr *bad_cont = "\xE2\x28\xA1";
  assert(cheese_utf8_decode(bad_cont, 3, 0, &units) == 0xFFFD && units == 1);

  const cstr *overlong = "\xC0\xAF";
  assert(cheese_utf8_decode(overlong, 2, 0, &units) == 0xFFFD && units == 1);

  const cstr *surrogate = "\xED\xA0\x80";
  assert(cheese_utf8_decode(surrogate, 3, 0, &units) == 0xFFFD && units == 1);

  const cstr *too_big = "\xF4\x90\x80\x80";
  assert(cheese_utf8_decode(too_big, 4, 0, &units) == 0xFFFD && units == 1);

  char out[4] = {0};
  assert(cheese_utf8_encode('A', out) == 1 && out[0] == 'A');
  assert(cheese_utf8_encode(0x20AC, out) == 3 && (u8)out[0] == 0xE2 &&
         (u8)out[1] == 0x82 && (u8)out[2] == 0xAC);
  assert(cheese_utf8_encode(0xD800, out) == 3 && (u8)out[0] == 0xEF &&
         (u8)out[1] == 0xBF && (u8)out[2] == 0xBD);
  assert(cheese_utf8_encode(0x110000, out) == 3 && (u8)out[0] == 0xEF &&
         (u8)out[1] == 0xBF && (u8)out[2] == 0xBD);

  printf("utf8: ok\n");
  return 0;
}
