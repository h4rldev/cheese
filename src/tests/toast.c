/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>
#include <htils/darray.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/semantics.h>

#include <cheese/style/resolve.h>
#include <cheese/style/value.h>

#include <cheese/patterns/toast.h>

/***********************************/

static cheese_color_t g_last_color;
static i32 g_triangles;
static cheese_color_t g_triangle_color;

static void stub(void *userdata) { (void)userdata; }

//
//
//

static void stub_rect(void *userdata, cheese_corners_t radius, f32 x, f32 y,
                      f32 w, f32 h, cheese_color_t color) {
  (void)userdata;
  (void)radius;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  g_last_color = color;
}

//
//
//

static void stub_line(void *userdata, f32 x1, f32 y1, f32 x2, f32 y2,
                      f32 thickness, cheese_color_t color) {
  (void)userdata;
  (void)x1;
  (void)y1;
  (void)x2;
  (void)y2;
  (void)thickness;
  (void)color;
}

//
//
//

static void stub_clip(void *userdata, f32 x, f32 y, f32 w, f32 h) {
  (void)userdata;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
}

//
//
//

static void stub_triangles(void *userdata, const cheese_vertex_t *vertices,
                           u32 count) {
  (void)userdata;
  if (count) {
    g_triangles++;
    g_triangle_color = vertices[0].color;
  }
}

//
//
//

static void stub_content(cheese_t *cheese, u64 id, const cstr *text, f32 x,
                         f32 y, f32 w, f32 h, const cheese_style_t *style,
                         void *userdata) {
  (void)cheese;
  (void)id;
  (void)text;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)style;
  (void)userdata;
}

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
    .draw_rect = stub_rect,
    .draw_triangles = stub_triangles,
    .draw_line = stub_line,
    .push_clip = stub_clip,
    .pop_clip = stub,
};

int main(void) {
  arena_t *arena = arena_new(MiB(16), MiB(1));

  cheese_toast_stack_t stack;
  cheese_toast_stack_init(&stack, arena, 2);

  cheese_toast_push(&stack, "one", 1.0f);
  cheese_toast_push(&stack, "two", 1.0f);

  char buffer[16];
  strcpy(buffer, "three");
  cheese_toast_push(&stack, buffer, 1.0f);
  buffer[0] = 'X';

  assert(stack.count == 2 && "live capacity is respected");
  assert(strcmp(stack.items[0].text, "one") == 0 &&
         "the oldest toast stays live");
  assert(strcmp(stack.items[1].text, "two") == 0 && "the live order is stable");
  assert(stack.pending_count == 1 && "the overflow is queued");
  assert(strcmp(stack.pending[0].text, "three") == 0 &&
         "queued text is copied on push");
  assert(stack.pending[0].id == 0 && "queued toasts have no live id yet");

  char long_text[CHEESE_TOAST_TEXT_MAX + 32];
  memset(long_text, 'a', sizeof(long_text) - 1);
  long_text[sizeof(long_text) - 1] = '\0';
  cheese_toast_push(&stack, long_text, 1.0f);

  assert(stack.pending_count == 2 && "the pending queue fills");
  assert(strlen(stack.pending[1].text) == CHEESE_TOAST_TEXT_MAX - 1 &&
         "long messages are truncated");
  assert(stack.pending[0].id == 0 && stack.pending[1].id == 0 &&
         "queued toasts have no live ids");

  cheese_toast_tick(&stack, 0.5f);
  assert(stack.count == 2 && "toasts stay live until their lifetime ends");
  assert(stack.pending_count == 2 && "queued toasts wait for a slot");

  cheese_toast_tick(&stack, 0.6f);
  assert(stack.count == 2 && "queued toasts are promoted");
  assert(stack.pending_count == 0 && "the pending queue drains");
  assert(strcmp(stack.items[0].text, "three") == 0 &&
         "the oldest queued toast is promoted first");
  assert(strlen(stack.items[1].text) == CHEESE_TOAST_TEXT_MAX - 1 &&
         "the second queued toast is promoted next");
  assert(stack.items[0].id != 0 && stack.items[1].id != 0 &&
         "promoted toasts get live ids");
  assert(stack.items[0].id != stack.items[1].id && "promoted ids are distinct");
  assert(stack.items[0].remaining == 1.0f &&
         "a promoted toast gets a full lifetime");

  u64 dismissed_id = stack.items[0].id;
  assert(cheese_toast_dismiss(&stack, dismissed_id) &&
         "dismiss finds the live toast");
  assert(stack.items[0].remaining == stack.fade &&
         "dismiss starts the fade window");

  cheese_toast_tick(&stack, 0.24f);
  assert(stack.count == 2 && "the dismissed toast is still fading");
  cheese_toast_tick(&stack, 0.02f);
  assert(stack.count == 1 && "the dismissed toast is removed after the fade");
  assert(!cheese_toast_dismiss(&stack, dismissed_id) &&
         "dismissing a removed id fails");

  cheese_toast_tick(&stack, 2.0f);
  assert(stack.count == 0 && "expired toasts are dropped");

  cheese_toast_push(&stack, "hello", 2.0f);
  assert(stack.count == 1 && "a toast fits in the freed live slot");
  assert(stack.pending_count == 0 && "nothing is queued");

  cheese_toast_stack_t dedupe;
  cheese_toast_stack_init(&dedupe, arena, 2);
  cheese_toast_push(&dedupe, "same", 1.0f);
  cheese_toast_tick(&dedupe, 0.6f);
  assert(dedupe.items[0].remaining < 0.5f && "the toast is partway through");

  cheese_toast_push(&dedupe, "same", 1.0f);
  assert(dedupe.count == 1 && "a repeated message coalesces");
  assert(dedupe.items[0].remaining == 1.0f &&
         "a coalesced push restores the full lifetime");

  cheese_toast_push(&dedupe, "a", 1.0f);
  cheese_toast_push(&dedupe, "b", 1.0f);
  cheese_toast_push(&dedupe, "b", 1.0f);
  assert(dedupe.count == 2 && "live capacity is still two");
  assert(dedupe.pending_count == 1 &&
         "a repeated pending message is not queued twice");

  cheese_toast_push(&dedupe, "c", 1.0f);
  cheese_toast_push(&dedupe, "d", 1.0f);
  assert(dedupe.pending_count == 2 && "the pending queue is bounded");
  assert(strcmp(dedupe.pending[1].text, "c") == 0 &&
         "the newest push is dropped at the cap");

  cheese_toast_stack_t distinct;
  cheese_toast_stack_init(&distinct, arena, 4);
  int user_a = 0, user_b = 0;
  cheese_toast_push(&distinct, "same", 1.0f);
  cheese_toast_push_ex(&distinct,
                       &(cheese_toast_desc_t){.text = "same",
                                              .duration = 1.0f,
                                              .content = stub_content});
  cheese_toast_push_ex(&distinct,
                       &(cheese_toast_desc_t){.text = "same2",
                                              .duration = 1.0f,
                                              .content = stub_content,
                                              .userdata = &user_a});
  cheese_toast_push_ex(&distinct,
                       &(cheese_toast_desc_t){.text = "same2",
                                              .duration = 1.0f,
                                              .content = stub_content,
                                              .userdata = &user_b});
  assert(distinct.count == 4 &&
         "same text with a different content hook or userdata is distinct");

  cheese_t cheese = cheese_default(arena);
  cheese_input_t input = {.window_w = 800.0f, .window_h = 600.0f};
  cheese_begin(&cheese, arena, null, &g_renderer, input, 0.016f);

  cheese_style_t scope = cheese_style_new();
  cheese_style_set_bg_color(&scope, 0x112233FF);
  cheese_style_set_border_color(&cheese, &scope, 0xFF445566);
  cheese_style_set_border_width(&cheese, &scope, 1.0f);
  cheese_push_scope(&cheese, scope, null);
  cheese_toast_draw(&cheese, null, &stack, null);
  cheese_pop_scope(&cheese);

  assert(da_len(cheese.overlays) == 1 && "one overlay per live toast");
  cheese_end(&cheese);
  assert(g_last_color == 0x112233FF &&
         "the toast captures its style at draw time");
  assert(g_triangles > 0 && g_triangle_color == 0xFF445566 &&
         "the toast draws its resolved border");

  b32 emitted = false;
  for (u64 i = 0; i < cheese_semantics_count(&cheese); i++) {
    cheese_semantics_node_t *n = cheese_semantics_at(&cheese, i);
    if (n->role == CHEESE_ROLE_LABEL && n->name &&
        strcmp(n->name, "hello") == 0)
      emitted = true;
  }
  assert(emitted && "toasts emit a LABEL semantics node");

  arena_free(arena);
  return 0;
}
