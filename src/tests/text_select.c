/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/selection.h>

/***********************************/

#define FAKE_CHAR_W 6.0f
#define FAKE_LINE_H 10.7f

typedef struct {
  const cstr *text;
  u32 len;
  u32 line_start[2];
  u32 line_end[2];
} fake_t;

//
//
//

static void stub(void *userdata) { (void)userdata; }

//
//
//

static u32 g_draws;

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
  g_draws++;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
};

//
//
//

static u32 fake_line(u32 offset) { return offset < 12 ? 0 : 1; }

//
//
//

static b32 fake_word(u8 c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_';
}

//
//
//

static u32 fake_line_of(void *ud, f32 y) {
  (void)ud;
  return y < FAKE_LINE_H ? 0 : 1;
}

//
//
//

static u32 fake_caret_from_x(void *ud, u32 line, f32 x) {
  fake_t *m = ud;

  if (x <= 0.0f)
    return m->line_start[line];

  u32 at = m->line_start[line] + (u32)(x / FAKE_CHAR_W);
  return at > m->line_end[line] ? m->line_end[line] : at;
}

//
//
//

static u32 fake_caret_move(void *ud, u32 offset, i32 direction,
                           cheese_text_unit_t unit) {
  fake_t *m = ud;

  if (offset > m->len)
    offset = m->len;

  if (unit == CHEESE_TEXT_LINE) {
    u32 line = fake_line(offset);
    return direction < 0 ? m->line_start[line] : m->line_end[line];
  }

  if (unit == CHEESE_TEXT_WORD) {
    if (direction < 0) {
      while (offset > 0 && !fake_word((u8)m->text[offset - 1]))
        offset--;
      while (offset > 0 && fake_word((u8)m->text[offset - 1]))
        offset--;
    } else {
      while (offset < m->len && fake_word((u8)m->text[offset]))
        offset++;
      while (offset < m->len && !fake_word((u8)m->text[offset]))
        offset++;
    }
    return offset;
  }

  if (direction < 0)
    return offset > 0 ? offset - 1 : 0;
  return offset < m->len ? offset + 1 : offset;
}

//
//
//

static void fake_caret_rect(void *ud, u32 offset, cheese_rect_t *out) {
  fake_t *m = ud;

  if (offset > m->len)
    offset = m->len;

  u32 line = fake_line(offset);
  out->x = (i32)((f32)(offset - m->line_start[line]) * FAKE_CHAR_W);
  out->y = (i32)((f32)line * FAKE_LINE_H);
  out->w = 3;
  out->h = (u32)FAKE_LINE_H;
}

//
//
//

static void fake_line_range(void *ud, u32 line, u32 *start, u32 *end) {
  fake_t *m = ud;

  if (line > 1) {
    *start = m->len;
    *end = m->len;
    return;
  }

  *start = m->line_start[line];
  *end = m->line_end[line];
}

//
//
//

static void key_event(cheese_t *cheese, cheese_key_t key, u32 codepoint,
                      u32 mods) {
  cheese->key_events[0] = (cheese_key_event_t){key, codepoint, mods, false};
  cheese->key_event_count = 1;
}

//
//
//

static void mouse_frame(cheese_t *cheese, arena_t *frame, f32 x, f32 y,
                        u32 buttons) {
  cheese_begin(cheese, frame, null, &g_renderer,
               (cheese_input_t){.window_w = 100,
                                .window_h = 100,
                                .mouse_x = x,
                                .mouse_y = y,
                                .mouse_buttons = buttons},
               0.016f);
}

int main(void) {
  arena_t *arena = arena_new(MiB(4), KiB(16));
  cheese_t cheese = cheese_default(arena);

  const cstr *text = "hello world\nsecond line";
  fake_t fake = {
      .text = text,
      .len = (u32)strlen(text),
      .line_start = {0, 12},
      .line_end = {11, 23},
  };
  cheese_text_model_t model = {
      .userdata = &fake,
      .len = fake.len,
      .line_of = fake_line_of,
      .caret_from_x = fake_caret_from_x,
      .caret_move = fake_caret_move,
      .caret_rect = fake_caret_rect,
      .line_range = fake_line_range,
  };
  cheese_text_select_t sel = {0};

  assert(!cheese_text_select_has(&sel) && "no gesture, no selection");
  assert(cheese_text_select_start(&sel) == 0 &&
         cheese_text_select_end(&sel) == 0);

  mouse_frame(&cheese, arena, 0.0f, 0.0f, 0);

  key_event(&cheese, CHEESE_KEY_RIGHT, 0, CHEESE_MOD_SHIFT);
  assert(cheese_text_select_key(&cheese, &model, &sel) &&
         "shift+right is a selection key");
  assert(sel.anchor == 0 && sel.focus == 1 && cheese_text_select_has(&sel) &&
         "shift+right extends one codepoint");

  key_event(&cheese, CHEESE_KEY_RIGHT, 0, CHEESE_MOD_SHIFT | CHEESE_MOD_CTRL);
  assert(cheese_text_select_key_event(&cheese, &model, &sel,
                                      &cheese.key_events[0]));
  assert(sel.focus == 6 && "ctrl+shift+right extends one word");

  key_event(&cheese, CHEESE_KEY_A, 'a', CHEESE_MOD_CTRL);
  assert(cheese_text_select_key(&cheese, &model, &sel));
  assert(cheese_text_select_start(&sel) == 0 &&
         cheese_text_select_end(&sel) == fake.len && "ctrl+a selects all");

  key_event(&cheese, CHEESE_KEY_HOME, 0, CHEESE_MOD_SHIFT);
  assert(cheese_text_select_key(&cheese, &model, &sel));
  assert(sel.focus == 12 && "shift+home goes to the line start");

  key_event(&cheese, CHEESE_KEY_END, 0, CHEESE_MOD_SHIFT);
  assert(cheese_text_select_key(&cheese, &model, &sel));
  assert(sel.focus == 23 && "shift+end goes to the line end");

  key_event(&cheese, CHEESE_KEY_LEFT, 0, 0);
  assert(!cheese_text_select_key(&cheese, &model, &sel) &&
         "a plain arrow is not a selection key");

  cheese_text_select_clear(&sel);
  assert(!sel.active && !cheese_text_select_has(&sel));

  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 12.0f, 2.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(sel.anchor == 2 && sel.focus == 2 && !cheese_text_select_has(&sel) &&
         "a click places a caret");
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 18.0f, 12.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(sel.anchor == 2 && sel.focus == 15 && cheese_text_select_has(&sel) &&
         "a held drag extends across lines");
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 18.0f, 12.0f, 0);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(sel.anchor == 2 && sel.focus == 15 && "a release keeps the span");
  cheese_end(&cheese);

  cheese_text_select_clear(&sel);

  mouse_frame(&cheese, arena, 6.0f, 2.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 6.0f, 2.0f, 0);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 6.0f, 2.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(sel.click_count == 2 && sel.anchor == 0 && sel.focus == 6 &&
         "a double click selects the word");
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 6.0f, 2.0f, 0);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 200.0f, 2.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(!sel.active && "a press outside clears the selection");
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 200.0f, 2.0f, 0);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 18.0f, 12.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 18.0f, 500.0f, CHEESE_MOUSE_LEFT);
  cheese_text_select_pointer(&cheese, &model, &sel,
                             (cheese_rect_t){0, 0, 100, 20});
  assert(sel.focus == fake.len && "a drag below the field selects to the end");
  cheese_end(&cheese);

  mouse_frame(&cheese, arena, 0.0f, 0.0f, 0);
  sel = (cheese_text_select_t){.anchor = 0, .focus = fake.len, .active = true};
  g_draws = 0;
  cheese_text_select_draw(&cheese, &model, &sel, 0x803B82F6);
  assert(g_draws == 2 && "the highlight draws one rect per covered line");
  cheese_end(&cheese);

  arena_free(arena);
  return 0;
}
